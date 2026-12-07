#include "dynamics.h"
#include <math.h>
#include <string.h>
#define MASK 131071u
static float history[2][MASK + 1], lp[2], bp[2], echo[2], smoothx, smoothy, lim = 1;
static unsigned head, position;
static int lastmode, frozen_size, last_division, last_active;
unsigned master_trigger_serial;
static unsigned seen_trigger;
static float loop[2][72004], tail[2], last_out[2];
static int fade;
static float brake_lag, brake_speed;
int master_mode, master_x = 50, master_y, master_hold;
const char *const master_modes[] = {"Filter sweep", "Beat repeat", "Tape brake",
                                    "Reverse slip", "Echo throw",  "Grain scatter"};
/* Both ballistics are measured in audio frames, including short blocks at
   a quantized transition. The peak marker holds a transient for 750 ms. */
float peak_fall(int frames) {
    return frames==512 ? .94f : powf(.94f,frames*(1.f/512));
}
void track_peak(PeakMeter *m,float peak,int frames,float fall) {
    m->level=fmaxf(peak,m->level*fall);
    if(peak>0 && peak>=m->held) {
        m->held=peak;
        m->hold_frames=3*SR/4;
    } else {
        m->hold_frames=m->hold_frames>frames ? m->hold_frames-frames : 0;
        if(!m->hold_frames) m->held=m->level;
    }
}
void reset_master_history(void) {
    memset(history, 0, sizeof history);
    memset(lp, 0, sizeof lp); memset(bp, 0, sizeof bp); memset(echo, 0, sizeof echo);
    memset(last_out,0,sizeof last_out);
    smoothx = smoothy = brake_lag = 0; brake_speed=1; head = position = 0; lim = 1; lastmode = -1;
}
static float back(int c, float lag) {
    int k = (int)lag;
    float f = lag - k;
    return history[c][(head - k) & MASK] * (1 - f) + history[c][(head - k - 1) & MASK] * f;
}
float master_fx(float *out,int n,float bpm,PeakCoeffs start,PeakCoeffs end) {
    float minimum_gain=1.f;
    int ramp=start.input!=end.input || start.ceiling!=end.ceiling || start.release!=end.release;
    float increment=1.f/n;
    int division=master_x*7/100;
    int active=master_y!=0;
    if (master_mode != lastmode || seen_trigger!=master_trigger_serial ||
        (master_mode==1 && active && (!last_active || division!=last_division))) {
        seen_trigger=master_trigger_serial;
        frozen_size=0; fade=96; tail[0]=last_out[0]; tail[1]=last_out[1];
        brake_lag=0; brake_speed=1;
        position = 0;
        lastmode = master_mode;
    }
    last_active=active; last_division=division;
    const float beat = SR * 60.f / bpm;
    float focus = fabsf(master_x * .02f - 1),
          fc = master_x < 50 ? 18000 * powf(.004f, focus) : 35 * powf(300, focus);
    float coeff = fminf(.72f, 2 * sinf(3.14159265f * fc / SR));
    static const float repeat_beats[]={1,.75f,.5f,.375f,1.f/3,.25f,1.f/6,.125f};
    int slice=(int)(beat*repeat_beats[division]);
    float brake_frames = SR*(.08f+.0092f*master_x);
    for (int i = 0; i < n; i++, head++, position++) {
        smoothx += .003f * (focus - smoothx);
        smoothy += .003f * (master_y * .01f - smoothy);
        for (int c = 0; c < 2; c++) {
            float x = out[i * 2 + c], y = x, wet = smoothy;
            switch (master_mode) {
            case 0: {
                lp[c] += coeff * bp[c];
                float hp = x - lp[c] - (1.6f - .85f * smoothy) * bp[c];
                bp[c] += coeff * hp;
                y = master_x < 50 ? lp[c] : hp;
                wet = smoothx*smoothy;
                break;
            }
            case 1: {
                if(!frozen_size) frozen_size=bound(slice,64,72000);
                int pos=position%(unsigned)frozen_size;
                if(position<(unsigned)frozen_size) loop[c][pos]=back(c,frozen_size);
                y=loop[c][pos];
                int seam=bound(frozen_size/16,1,96);
                if(pos<seam && position>=(unsigned)frozen_size) {
                    float a=pos/(float)seam;
                    y=loop[c][frozen_size-seam+pos]*(1-a)+y*a;
                }
                break;
            }
            case 2:
                if (!c) {
                    if (active) {
                        brake_speed=fmaxf(0,brake_speed-1.f/brake_frames);
                        brake_lag=fminf(MASK-2,brake_lag+1-brake_speed);
                    } else {brake_speed=1; brake_lag=0;}
                }
                y = brake_speed>0 ? back(c,1+brake_lag)*fminf(1,brake_speed*8) : 0;
                break;
            case 3: {
                int pos = position % slice;
                y = back(c, 2 * pos + 1);
                float envelope = fminf(1, fminf(pos, slice - pos) / 96.f);
                y = y * envelope + x * (1 - envelope);
                break;
            }
            case 4:
                y = back(c, slice * (c ? .75f : 1));
                echo[c] += .32f * (y - echo[c]);
                break;
            case 5: {
                int size = 960 + master_x * 38;
                float u = (position % size) / (float)size, v = fmodf(u + .5f, 1.f),
                      w = 1 - fabsf(2 * u - 1);
                y = w * back(c, 1200 + u * size) + (1 - w) * back(c, 1200 + v * size);
                break;
            }
            }
            history[c][head & MASK] = x + (master_mode == 4 ? echo[c] * wet * .65f : 0);
            float mixed=x+(y-x)*wet;
            if(fade && (master_y || master_x!=50)) mixed+=(tail[c]-mixed)*fade/96.f;
            last_out[c]=out[i*2+c]=mixed;
        }
        if(fade) fade--;
        PeakCoeffs settings=ramp?peak_interpolate(start,end,(i+1)*increment):end;
        float amplitude=fmaxf(fabsf(out[2*i]),fabsf(out[2*i+1]));
        float scale=peak_gain(settings,&lim,amplitude);
        minimum_gain=fminf(minimum_gain,lim);
        out[2*i]*=scale;
        out[2*i+1]*=scale;
    }
    return minimum_gain;
}
