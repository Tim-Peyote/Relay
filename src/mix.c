#include "time_fx.h"
#include "dynamics.h"
#include <math.h>
#include <string.h>
#define PI 3.14159265358979f
#define RING 262144
#define IRING 131072
/* Half a note at 40 BPM, with room for tape head modulation. */
#define ECHO_RING 144128
typedef struct {
    float boost, a1, a2, z1, z2;
    Band last;
    uint8_t ready, on;
} Filter;
typedef struct {
    float *mem;
    float smooth, hold, env, color_lp, allpass[4];
    uint32_t head, count;
    int prev, lag, tone, character;
    float drive_low,dc, optical_memory;
    float shape, drive_bias, previous_drive, gate_release;
    uint32_t lfo_phase,lfo_inc;
    float attack, release, makeup, reduction_gain;
    PeakCoeffs limiter;
    float trim_l,trim_r,stereo_width;
    const CreativeFx *creative;
    float band_b,band_a1,band_a2,det_z[2],audio_z[2],ess_threshold,min_gain;
    float hp_coeff,key_low,shift_phase,shift_step,shift_window;
    float curve_pos,curve_step,cycles_per_beat,trigger_threshold;
    int curve_running,trigger_armed,curve_right;
    int repeat_page,repeat_start,repeat_length,repeat_pos,repeat_gate,repeat_slice;
    float repeat_mix;
    float *compression;
    int last_threshold;
    int model, length[4],pre_lag,early;
    float tank_lp[4],regen[4],damp_pole;
    int space_key,half_phase;
    float input_even,input_odd,wet_last,wet_next;
} Unit;
typedef struct {
    float buf[8192], lp;
    int pos,filled;
} Reflection;
enum { RIGHT_TRACK=TRACKS+2, UNIT_ROWS=TRACKS*2+2 };
static unsigned stereo_active;
static int stereo_from[TRACKS];
static Unit *sync_units[UNIT_ROWS*RACK_SLOTS+2*SEND_COUNT];
static int sync_count;
static Filter eq[UNIT_ROWS][RACK_SLOTS][4];
static int active_slots[UNIT_ROWS][RACK_SLOTS], num_slots[UNIT_ROWS];
static float pre[SEND_COUNT][2][8192], width[SEND_COUNT], room_pole;
static int predelay[SEND_COUNT], pre_frames[SEND_COUNT], pre_bus[SEND_COUNT], pre_count, room_lengths[4], wide_bus[SEND_COUNT], wide_count;
static Unit units[UNIT_ROWS][RACK_SLOTS], aux_units[SEND_COUNT][2];
static float insert_curves[UNIT_ROWS][RACK_SLOTS][257], return_curves[SEND_COUNT][2][257];
/* Keep the frequently read state compact. Delay storage is touched only by time effects. */
static float insert_mem[UNIT_ROWS][RACK_SLOTS][ECHO_RING], return_mem[SEND_COUNT][2][ECHO_RING];
static int active_returns[SEND_COUNT], num_returns, previous_return[SEND_COUNT];
static Insert return_processor[SEND_COUNT];
static float send_gain[TRACKS][SEND_COUNT];
static unsigned send_routes[TRACKS];
static float key_audio[TRACKS][MIX_FRAMES];
static unsigned key_tracks;
static float delays[2][RING], dark[2], flutter[1024];
static Reflection room[4];
static unsigned writepos, phase;
static int delay_age;
static float duckenv, diffmem[2][1024];
static int delayframes, solo, bus_on;
static float panl[TRACKS], panr[TRACKS], levels[TRACKS], gain[TRACKS], mastergain = 1;
#include "drive_curve.h"
static float pole(int x) {
    return 1 - expf(-2 * PI * (35 * powf(450.f, x * .01f)) / SR);
}
static float cutoff[101], drive[101];
static void coefficients(Filter *f, Band b) {
    if (f->ready && !memcmp(&f->last, &b, sizeof b)) {
        if(b.gain==18 && fabsf(f->z1)+fabsf(f->z2)<1e-8f) {
            f->on=0; f->z1=f->z2=0;
        }
        return;
    }
    f->ready=1;
    f->last = b;
    f->on = b.gain != 18 || f->z1!=0 || f->z2!=0;
    if (!f->on)
        return;
    float a = powf(10, ((int)b.gain - 18) / 40.f), w = 2 * PI * 30 * powf(600.f, b.freq * .01f) / SR;
    float alpha = sinf(w) / (2 * (.35f + 5.65f * b.q * .01f)), d = 1 / (1 + alpha / a);
    f->boost = alpha*(a-1.f/a)*d;
    f->a1 = -2 * cosf(w) * d;
    f->a2 = (1 - alpha / a) * d;
}
void reset_mix(void) {
    stereo_active=0;
    for (int t = 0; t < UNIT_ROWS; t++)
        for (int i = 0; i < RACK_SLOTS; i++) {
            Unit *u = &units[t][i];
            u->mem=insert_mem[t][i];
            memset(&u->smooth, 0, sizeof *u - offsetof(Unit, smooth));
            u->compression=insert_curves[t][i];
        }
    for(int b=0;b<SEND_COUNT;b++) for(int c=0;c<2;c++) {
        aux_units[b][c].prev=-1;
        aux_units[b][c].mem=return_mem[b][c];
        aux_units[b][c].compression=return_curves[b][c];
    }
    memset(eq, 0, sizeof eq);
    memset(pre_frames,0,sizeof pre_frames);
    memset(predelay,0,sizeof predelay);
    memset(room, 0, sizeof room);
    memset(previous_return,0,sizeof previous_return);
    delay_age=0;
    memset(dark, 0, sizeof dark);
    memset(gain, 0, sizeof gain);
    writepos = phase = 0;
    mastergain = 1;
    duckenv = 0;
    memset(diffmem, 0, sizeof diffmem);
    for (int i = 0; i <= 100; i++) {
        cutoff[i] = pole(i);
        drive[i] = drive_gain(i);
    }
    for (int i = 0; i < 1024; i++)
        flutter[i] = sinf(2 * PI * i / 1024);
}
/* Four independent tank lines occupy the first 32768 samples of each unit.
   Diffusers, early reflections and pre-delay use separate ring segments.
   count gates every read on device/model changes, so stale tails cannot leak. */
static float history(const Unit *u,unsigned base,unsigned mask,int delay) {
    if(u->count<(unsigned)delay) return 0;
    return u->mem[base+((u->head-delay)&mask)];
}
static float scatter(Unit *u,int stage,int delay,float x,float coefficient) {
    unsigned base=32768+stage*1024;
    float z=history(u,base,1023,delay);
    float y=z-coefficient*x;
    u->mem[base+(u->head&1023)]=x+coefficient*y;
    return y;
}
static void prepare_space(Unit *u,int model,int decay,int size,int damping,int right,int pre) {
    static const int lengths[SPACE_MODELS][4]={
        {1013,1423,1669,1999},{2713,3259,3907,4759},{1201,1889,2531,3187},
        {1123,1609,2039,2399},{1499,1847,2221,2879}};
    float scale=.52f+.0096f*size;
    float rt=.18f+.00076f*decay*decay;
    for(int j=0;j<4;j++) {
        int len=((int)(lengths[model][j]*scale)+(right?17+j*18:0))/2;
        u->length[j]=len;
        u->regen[j]=expf(-6.9077553f*len/(.5f*SR*rt));
    }
    float f=15500.f*expf(-.033f*damping);
    u->damp_pole=1.f-expf(-4*PI*f/SR);
    u->pre_lag=pre*(SR/2000);
    u->early=(113+size*9+(right?29:0))/2;
}
static float tank_step(Unit *u,float x) {
    int model=u->model;
    float delayed=u->pre_lag?history(u,49152,8191,u->pre_lag):x;
    u->mem[49152+(u->head&8191)]=x;
    x=delayed;
    float out=0;
    if(model==SPRING_SPACE) {
        /* Two inharmonic resonators. Each round trip crosses a dispersive
           all-pass cascade, which spreads a transient into a metallic chirp. */
        for(int j=0;j<2;j++) {
            float z=history(u,j*8192,8191,u->length[j]);
            float feed=x*.54f+u->regen[j]*z;
            for(int k=0;k<3;k++) feed=scatter(u,j*3+k,(int[]){7,15,27}[k]+j*4,feed,.66f-k*.065f);
            u->tank_lp[j]+=u->damp_pole*(feed-u->tank_lp[j]);
            u->mem[j*8192+(u->head&8191)]=u->tank_lp[j];
            out+=z*(j?.48f:.62f);
        }
    } else {
        float early1=history(u,40960,4095,u->early);
        float early2=history(u,40960,4095,u->early*2+15);
        u->mem[40960+(u->head&4095)]=x;
        float input=x;
        if(model==CHAMBER_SPACE || model==ROOM_SPACE) {
            input+=.41f*early1-.26f*early2;
            out=.24f*early1+.15f*early2;
        }
        int stages=model==PLATE_SPACE?4:model==ROOM_SPACE?1:3;
        float density=model==PLATE_SPACE?.72f:.52f;
        if(model==PLATE_SPACE) input=scatter(u,5,71,input,.61f);
        for(int k=0;k<stages;k++) input=scatter(u,k,(int[]){49,105,187,279}[k],input,density);
        float q[4],sum=0;
        for(int j=0;j<4;j++) {
            q[j]=history(u,j*8192,8191,u->length[j]);
            sum+=q[j];
        }
        for(int j=0;j<4;j++) {
            float reflected=.5f*sum-q[j];
            u->tank_lp[j]+=u->damp_pole*(reflected-u->tank_lp[j]);
            u->mem[j*8192+(u->head&8191)]=(j&1?-.43f:.43f)*input+u->regen[j]*u->tank_lp[j];
        }
        out+=.55f*(q[0]-q[1]+q[2]-q[3]);
    }
    u->head++;if(u->count<IRING) u->count++;
    return out;
}
/* The diffuse tank runs at 24 kHz. A half-band FIR feeds the tank;
   interpolation reconstructs the wet return while the dry path stays at 48 kHz. */
static float space_sample(Unit *u,float x) {
    u->half_phase^=1;
    if(u->half_phase) {
        u->input_odd=x;
        return .5f*(u->wet_last+u->wet_next);
    }
    float filtered=.25f*(u->input_even+x)+.5f*u->input_odd;
    u->input_even=x;
    u->wet_last=u->wet_next;
    u->wet_next=tank_step(u,filtered);
    return u->wet_last;
}
static float echo_tap(const Unit *u,int delay) {
    if(u->count<(unsigned)delay) return 0;
    int pos=(int)u->head-delay;
    return u->mem[pos<0?pos+ECHO_RING:pos];
}
static float echo_sample(Unit *u,float x) {
    int d=u->lag;
    float repeat=echo_tap(u,d);
    if(u->model==TAPE_ECHO) {
        float motion=flutter[u->lfo_phase>>22]*(1.5f+.0006f*d)+flutter[(u->lfo_phase*13u)>>22]*1.8f;
        float offset=fminf(ECHO_RING-2,fmaxf(1,d+motion));
        int first=(int)offset;
        float a=echo_tap(u,first),b=echo_tap(u,first+1);
        repeat=a+(offset-first)*(b-a);
        u->lfo_phase+=49317;
    }
    float out=repeat;
    if(u->model==HEAD_ECHO) {
        out=.42f*repeat+.34f*echo_tap(u,bound(d/3,1,d))+.24f*echo_tap(u,bound(2*d/3,1,d));
        u->smooth+=(.09f+.005f*u->tone)*(out-u->smooth);
        out=shaper(1.35f*u->smooth)*.88f;
    } else if(u->model!=CLEAN_ECHO) {
        u->smooth+=u->damp_pole*(repeat-u->smooth);
        u->hold+=u->damp_pole*(u->smooth-u->hold);
        out=u->model==BUCKET_ECHO?u->hold:u->smooth;
        out=out/(1.f+.65f*fabsf(out));
    }
    u->mem[u->head]=x+out*(u->character*.0084f);
    if(++u->head==ECHO_RING) u->head=0;
    if(u->count<ECHO_RING) u->count++;
    return out;
}
static int keyed(int type) {return type==COMP || type==DEESS_DEVICE || type==SHAPER_DEVICE;}
static float band_sample(float x,float *z,const Unit *u) {
    float y=u->band_b*x+z[0];
    z[0]=z[1]-u->band_a1*y;z[1]=-u->band_b*x-u->band_a2*y;
    return y;
}
static void prepare_unit(Unit *u, Insert settings, int tone, int character, int release,TimeModel time,Dynamics dyn,Utility utility,const CreativeFx *fx,int right,int circuit) {
    const Insert *v=&settings;
    int model=v->type==ECHO?time.echo:v->type==REVERB_DEVICE?time.space:(v->type==COMP || v->type==DRIVE)?circuit:0;
    if(v->type==SHAPER_DEVICE) model=fx->target;
    int changed=u->prev!=v->type || u->model!=model;
    u->model=model;
    u->tone=tone;
    if(v->type==CHORUS || v->type==FLANGE || v->type==PHASER || v->type==TREMOLO) {
        int shift=v->type==CHORUS?7:v->type==TREMOLO?4:6;
        u->lfo_inc=(uint32_t)(modulation_hz(v->type,release)*(4294967296.f/SR));
        if(u->prev!=v->type) {
            u->lfo_phase=phase*(1u<<(22-shift));
            if(right && (v->type==CHORUS || v->type==FLANGE)) u->lfo_phase+=0x40000000u;
        }
    }
    u->shape=(character-50)*.02f;
    if(v->type==DRIVE) u->drive_bias=drive_curve(u->shape,model);
    if(v->type==GATEFX) u->gate_release=1.f/(1+SR*(.001f+.0000157f*release*release));
    if(v->type==UTILITY_DEVICE) {
        float trim=quarter_db_gain(((int)utility.trim-48)*2);
        u->trim_l=(utility.polarity&1)?-trim:trim;
        u->trim_r=(utility.polarity&2)?-trim:trim;
        u->stereo_width=utility.width*.01f;
    }
    if(v->type==LIMITER_DEVICE) u->limiter=peak_coeffs(dyn.limiter);
    u->creative=fx;
    if(keyed(v->type) && dyn.key) key_tracks|=1u<<(dyn.key-1);
    if(v->type==DEESS_DEVICE) {
        float w=2*PI*(2500.f*exp2f(fx->frequency*.02f))/SR,alpha=sinf(w)/2.4f;
        u->band_b=alpha/(1+alpha);u->band_a1=-2*cosf(w)/(1+alpha);u->band_a2=(1-alpha)/(1+alpha);
        u->ess_threshold=exp2f((-48.f+fx->threshold*.48f)/6.0206f);
        u->min_gain=exp2f(-fx->range*.5f/6.0206f);
        u->release=1.f/(1+SR*(.008f+.00002f*fx->ess_release*fx->ess_release));
    }
    if(v->type==PITCH_DEVICE) {
        u->shift_window=SR*(.02f+.0008f*fx->window);
        float ratio=exp2f(((int)fx->pitch-24+((int)fx->cents-50)*.01f)/12.f);
        u->shift_step=(1-ratio)/u->shift_window;
    }
    if(v->type==SHAPER_DEVICE) {
        const float cycles[]={4,2,1.33333333f,1,.5f,.25f,.125f};
        u->cycles_per_beat=cycles[fx->division];
        u->curve_right=right;
        if(fx->target==CURVE_REPEAT) u->repeat_slice=bound((int)lrintf(SR*15.f/rack_tempo()),64,32768-64);
        u->curve_step=u->cycles_per_beat*rack_tempo()/(SR*60.f);
        u->trigger_threshold=exp2f((-48.f+fx->trigger_level*.48f)/6.0206f);
        if(!fx->trigger) sync_units[sync_count++]=u;
    }
    if(v->type==COMP) {
        u->hp_coeff=fx->key_hp?1-expf(-2*PI*(24*exp2f(fx->key_hp*.07f))/SR):0;
        u->makeup=quarter_db_gain(dyn.makeup);
        u->attack=dyn.attack?1.f/(1.f+SR*.001f*comp_attack_ms(dyn.attack)):.045f;
        u->release=1.f/(1+SR*(.006f+.000037f*release*release));
        if(model==1) u->attack=fminf(.85f,8.f*u->attack);
        if(model==2) u->attack=fminf(.005f,u->attack);
        if (u->prev != COMP || u->last_threshold != v->amount || u->character != character) {
            for (int i = 0; i <= 256; i++)
                u->compression[i] = compression_gain(i / 128.f, v->amount, character);
            u->last_threshold = v->amount;
        }
    }
    u->character=character;
    if (changed) {
        memset(u->det_z,0,sizeof u->det_z);memset(u->audio_z,0,sizeof u->audio_z);
        u->key_low=u->shift_phase=u->curve_pos=0;u->curve_running=0;u->trigger_armed=1;
        u->reduction_gain=1.f;
        u->prev = v->type;
        memset(u->tank_lp,0,sizeof u->tank_lp);u->space_key=-1;
        u->half_phase=0;u->input_even=u->input_odd=u->wet_last=u->wet_next=0;
        if(v->type==ECHO) u->lfo_phase=0;
        u->smooth = u->env = u->hold = u->color_lp = 0;
        u->count = 0;
        u->head = 0;
        u->repeat_page=u->repeat_length=u->repeat_gate=0;u->repeat_mix=0;
        u->previous_drive=u->drive_low=u->dc=u->optical_memory=0;
        memset(u->allpass, 0, sizeof u->allpass);
    }
    if (v->type == ECHO) {
        int frames = time.echo_free ? (int)(SR*.001f*echo_ms(time.free_time)) : (int)(SR * 60.f / rack_tempo() * beats[v->amount * 6 / 100]);
        u->lag = bound(frames, 1, ECHO_RING - 2);
        if(model==BUCKET_ECHO || model==TAPE_ECHO)
            u->damp_pole=model==BUCKET_ECHO?.028f+.0033f*tone:.10f+.0055f*tone;
    }
    if(v->type==REVERB_DEVICE) {
        int key=v->amount | (character<<7) | (tone<<14) | (time.predelay<<21);
        if(key!=u->space_key) {
            prepare_space(u,model,v->amount,character,tone,right,time.predelay);
            u->space_key=key;
        }
    }
}
static void prepare_row(int t,int channel) {
    num_slots[t]=0;
    for(int i=0;i<RACK_SLOTS;i++) {
        const FxSlot *slot=&song.rack[channel][i];
        /* Process removal once to invalidate the outgoing delay history. */
        if(!slot->device.type && !units[t][i].prev) continue;
        if(slot->device.type) active_slots[t][num_slots[t]++]=i;
        if(slot->device.type==EQ_DEVICE && units[t][i].prev!=EQ_DEVICE) memset(eq[t][i],0,sizeof eq[t][i]);
        prepare_unit(&units[t][i],slot->device,slot->tone,slot->character,slot->release,song.rack_time[channel][i],song.rack_dynamics[channel][i],song.rack_utility[channel][i],&song.rack_creative[channel][i],t==TRACKS+1 || t>=RIGHT_TRACK,song.rack_model[channel][i]);
        if(slot->device.type==EQ_DEVICE)
            for(int b=0;b<4;b++) coefficients(&eq[t][i][b],slot->eq[b]);
    }
}
void prepare_mix(void) {
    sync_count=0;key_tracks=0;
    solo = 0;
    unsigned clip_solos=0;
    for (int t = 0; t < TRACKS; t++) {
        solo |= song.track[t].solo;
        if(project_solo_clip(&song,t)>=0) clip_solos|=1u<<t;
    }
    for (int t=0; t<TRACKS+2; t++) {
        int channel=t<TRACKS?t:TRACKS;
        if (t < TRACKS) {
            Track *a = &song.track[t];
            float pan = PI * .005f * a->pan;
            panl[t] = cosf(pan); panr[t] = sinf(pan);
            int audible=solo ? a->solo : clip_solos ? (int)((clip_solos>>t)&1u) : !a->mute;
            levels[t] = audible ? a->level*.008f : 0;
            send_routes[t]=0;
            for(int b=0;b<SEND_COUNT;b++) {
                int amount=song.returns[b].type?project_send_gain(&song,t,b):0;
                send_gain[t][b]=amount*.01f;
                if(amount) send_routes[t]|=1u<<b;
            }
        }
        prepare_row(t,channel);
        if(t<TRACKS) {
            stereo_from[t]=first_stereo_modulation(&song,t);
            if((stereo_active&(1u<<t)) || stereo_from[t]<RACK_SLOTS) prepare_row(RIGHT_TRACK+t,channel);
        }
    }
    bus_on=num_slots[TRACKS];
    pre_count=wide_count=0;
    room_pole=.42f*powf(8.f,(50-(int)song.room_damping)*.02f);
    room_pole=fminf(.99f,room_pole);
    for(int i=0;i<4;i++) {
        room_lengths[i]=(int)((int[]){1559,1867,2237,2593}[i]*(.5f+.01f*song.room_size));
        if(room[i].pos>=room_lengths[i]) room[i].pos=0;
    }
    for(int b=0;b<SEND_COUNT;b++) {
        width[b]=song.return_width[b]*.01f;
        int changed=previous_return[b]!=song.returns[b].type;
        previous_return[b]=song.returns[b].type;
        if(changed || !predelay[b] || !song.returns[b].type) pre_frames[b]=0;
        if(b==0 && changed && song.returns[b].type==FXCOUNT) {
            delay_age=0;
            dark[0]=dark[1]=duckenv=0;
            memset(diffmem,0,sizeof diffmem);
        }
        predelay[b]=song.return_predelay[b]*48;
        if(predelay[b] && song.returns[b].type) pre_bus[pre_count++]=b;
        if(width[b]!=1.f && song.returns[b].type) wide_bus[wide_count++]=b;
    }
    num_returns=0;
    for(int b=0;b<SEND_COUNT;b++) {
        Insert ret=song.returns[b];
        int character=song.return_character[b],tone=song.return_tone[b];
        if(b==1 && ret.type==FXCOUNT && song.bus_time[b].space!=ROOM_SPACE) {
            ret=(Insert){REVERB_DEVICE,song.room,song.return_b};
            character=song.room_size;tone=song.room_damping;
        }
        if(b==1 && ret.type==FXCOUNT && return_processor[b].type!=FXCOUNT)
            for(int j=0;j<4;j++) {room[j].pos=room[j].filled=0;room[j].lp=0;}
        return_processor[b]=ret;
        if(ret.type && ret.type!=FXCOUNT) active_returns[num_returns++]=b;
        if(!ret.type && !aux_units[b][0].prev) continue;
        for(int ch=0;ch<2;ch++) prepare_unit(&aux_units[b][ch],ret,tone,character,song.return_release[b],song.bus_time[b],song.bus_dynamics[b],song.bus_utility[b],&song.bus_creative[b],ch,song.bus_model[b]);
    }
    delayframes = (int)(SR * 60.f / rack_tempo() * beats[song.division]);
}
static float filtered_key(Unit *u,float key) {
    if(!u->hp_coeff) return key;
    u->key_low+=u->hp_coeff*(key-u->key_low);
    return key-u->key_low;
}
static void update_compressor(Unit *u,int amount,float absx) {
    float release=u->release;
    if(u->model==2) {
        float illumination=fminf(1,absx*3.f);
        u->optical_memory+=(illumination>u->optical_memory?.00015f:.000022f)*(illumination-u->optical_memory);
        release/=1.f+7.f*u->optical_memory;
    }
    u->env += (absx > u->env ? u->attack : release) * (absx - u->env);
    float index = u->env * 128.f;
    if (index >= 256.f) u->reduction_gain = compression_gain(u->env, amount, u->character);
    else {
        int i = (int)index;
        u->reduction_gain = u->compression[i] + (index-i) * (u->compression[i+1]-u->compression[i]);
    }
}

static float wet_tone(Unit *u,float y) {
    u->color_lp+=.13f*(y-u->color_lp);
    float tilt=(u->tone-50)*.02f;
    return y+(tilt<0 ? -tilt*(u->color_lp-y) : tilt*(y-u->color_lp));
}
/* Flip capture pages at the gate edge. The playing sixteenth stays intact
   while the next capture fills, including during long holds. */
static float repeat_slice(Unit *u,float x,float gate) {
    enum { PAGE=32768, MASK=PAGE-1, FADE=48 };
    if(gate<.45f) u->repeat_gate=0;
    if(gate>=.5f && !u->repeat_gate && u->count>=(unsigned)(u->repeat_slice+FADE)) {
        u->repeat_gate=1;u->repeat_length=u->repeat_slice;
        u->repeat_start=((int)u->head-u->repeat_length)&MASK;u->repeat_pos=0;
        u->repeat_page^=1;u->count=0;u->head=0;
    }
    u->mem[u->repeat_page*PAGE+u->head]=x;
    u->head=(u->head+1)&MASK;if(u->count<PAGE) u->count++;
    if(!u->repeat_length) return x;
    const float *frozen=u->mem+(1-u->repeat_page)*PAGE;
    int pos=u->repeat_pos,at=u->repeat_start+pos;
    float wet=frozen[at&MASK];
    if(pos>=u->repeat_length-FADE) {
        float blend=(pos-(u->repeat_length-FADE))/(float)FADE;
        wet+=blend*(frozen[(at-u->repeat_length)&MASK]-wet);
    }
    u->repeat_pos=pos+1==u->repeat_length?0:pos+1;
    float goal=u->repeat_gate?gate:0;
    u->repeat_mix+=fmaxf(-1.f/FADE,fminf(1.f/FADE,goal-u->repeat_mix));
    if(!u->repeat_gate && u->repeat_mix==0) u->repeat_length=0;
    return x+(wet-x)*u->repeat_mix;
}
static float insert(Unit *u, Insert v, float x,float detector) {
    float y = x, a = v.amount * .01f;
    switch (v.type) {
    case REVERB_DEVICE: y=space_sample(u,x);break;
    case FOLD: {
        float z=fabsf(x*(1+9*a)+1);
        float phase=z-4.f*floorf(z*.25f);
        y=1-fabsf(phase-2);
        break;
    }
    case RINGMOD:
        u->head+= (unsigned)(990000+a*a*82000000);
        y=x*flutter[u->head>>22]; break;
    case GATEFX: {
        float level=fabsf(x);
        u->env+=(level>u->env?.12f:u->gate_release)*(level-u->env);
        u->hold+=.008f*((u->env>.006f+.29f*a?1.f:0.f)-u->hold);
        y=x*u->hold; break;
    }
    case DIFFUSER: {
        int d=193+(int)(a*2400);
        float z=u->count>=(unsigned)d?u->mem[(u->head-d)&(IRING-1)]:0;
        float density=.62f+.32f*u->shape;
        y=z-density*x; u->mem[u->head]=x+density*y;
        u->head=(u->head+1)&(IRING-1); if(u->count<IRING) u->count++;
        break;
    }
    case DRIVE: {
        /* Integrate the transfer curve over the input interval. Two Gaussian
           samples suppress folded harmonics without oversampling the rack. */
        u->drive_low+=.014f*(x-u->drive_low);
        float input=(x-(u->model==1?.59f:u->model==2?.27f:0.f)*u->drive_low)*drive[v.amount];
        if(u->model) input*=1.f+a*3.f;
        float mid=.5f*(u->previous_drive+input)+u->shape;
        float offset=.288675135f*(input-u->previous_drive);
        y=(.5f*(drive_curve(mid-offset,u->model)+drive_curve(mid+offset,u->model))-u->drive_bias)*(1+.25f*a);
        if(u->model) {u->dc+=.0016f*(y-u->dc);y-=u->dc;}
        u->previous_drive=input;
        break;
    }
    case CRUSH: {
        int period = 1 + v.amount / 6;
        if (u->count++ % (unsigned)period == 0) {
            int q = 1 << (14 - v.amount / 9);
            u->hold = roundf(x * q) / q;
        }
        y = u->hold;
        break;
    }
    case LOWPASS:
    case HIGHPASS:
        u->smooth += cutoff[v.amount] * (x - u->smooth);
        y = v.type == LOWPASS ? u->smooth : x - u->smooth;
        break;
    case ECHO: y=echo_sample(u,x);break;
    case FLANGE:
    case CHORUS: {
        /* Longest chorus tap is 1128 samples plus interpolation. Keep the
           working set small on handhelds even with many stereo inserts. */
        enum { MOD_RING=2048 };
        unsigned h = u->head;
        unsigned ix=u->lfo_phase>>22;
        float frac=(u->lfo_phase & 0x3fffffu)*(1.f/4194304);
        float motion=flutter[ix]+frac*(flutter[(ix+1)&1023]-flutter[ix]);
        u->lfo_phase+=u->lfo_inc;
        float lag=v.type==FLANGE?105+90*a*motion:620+260*a*motion;
        unsigned delay=(unsigned)lag;
        float first=u->count>=delay?u->mem[(h-delay)&(MOD_RING-1)]:0;
        float second=u->count>delay?u->mem[(h-delay-1)&(MOD_RING-1)]:0;
        y=first+(lag-delay)*(second-first);
        if(v.type==CHORUS) {
            float other=941.f+187.f*a*flutter[(ix+341)&1023];
            int d=(int)other;
            float b=history(u,0,MOD_RING-1,d),c=history(u,0,MOD_RING-1,d+1);
            y=.69f*y+.31f*(b+(other-d)*(c-b));
        }
        u->mem[h] = x + y * (v.type == FLANGE ? .46f+.0044f*u->character : .003f*u->character);
        u->head = (h + 1) & (MOD_RING - 1);
        if (u->count < MOD_RING)
            u->count++;
        break;
    }
    case PHASER: {
        float coefficient = .46f + .39f * flutter[u->lfo_phase>>22] * a;
        u->lfo_phase+=u->lfo_inc;
        y = x;
        for (int i = 0; i < 4; i++) {
            float z = u->allpass[i] - coefficient * y;
            u->allpass[i] = y + coefficient * z;
            y = z;
        }
        break;
    }
    case TREMOLO:
        y = x * (1 - a * (.5f + .5f * flutter[u->lfo_phase>>22]));
        u->lfo_phase+=u->lfo_inc;
        break;
    case DEESS_DEVICE: {
        float band=band_sample(x,u->audio_z,u);
        float sense=band_sample(detector,u->det_z,u);
        float a=fabsf(sense);
        u->env+=(a>u->env?.13f:u->release)*(a-u->env);
        u->reduction_gain=u->env>u->ess_threshold?fmaxf(u->min_gain,u->ess_threshold/u->env):1.f;
        if(u->creative->listen) return sense;
        return x+band*(u->reduction_gain-1)*v.mix*.01f;
    }
    case PITCH_DEVICE: {
        unsigned head=u->head++ & 8191;u->mem[head]=x;
        if(u->count<8192) u->count++;
        if(!u->shift_step) return x;
        float phase=u->shift_phase,other=phase+.5f;
        if(other>=1) other-=1;
        float w=.5f-.5f*flutter[((int)(phase*1024)+256)&1023];
        float phases[2]={phase,other},taps[2];
        for(int h=0;h<2;h++) {
            float lag=2+phases[h]*u->shift_window;
            int n=(int)lag;
            float first=u->count>(unsigned)n?u->mem[(head-n)&8191]:0;
            float next=u->count>(unsigned)(n+1)?u->mem[(head-n-1)&8191]:0;
            taps[h]=first+(lag-n)*(next-first);
        }
        y=w*taps[0]+(1-w)*taps[1];
        u->shift_phase+=u->shift_step;
        if(u->shift_phase<0) u->shift_phase+=1;
        if(u->shift_phase>=1) u->shift_phase-=1;
        return x+(y-x)*v.mix*.01f;
    }
    case SHAPER_DEVICE: {
        const CreativeFx *f=u->creative;
        if(f->trigger) {
            float a=fabsf(detector);
            u->env+=(a>u->env?.22f:.002f)*(a-u->env);
            if(u->env<u->trigger_threshold*.45f) u->trigger_armed=1;
            if(u->trigger_armed && u->env>u->trigger_threshold) {
                u->trigger_armed=0;u->curve_running=1;u->curve_pos=0;
            }
        }
        float pos=u->curve_pos*8;
        int i=bound((int)pos,0,7),next=i==7?(f->trigger?7:0):i+1;
        float point=f->points[i]+(pos-i)*((int)f->points[next]-f->points[i]);
        float strength=f->depth*.01f*v.mix*.01f;
        if(f->trigger && !u->curve_running && u->curve_pos==0) strength=0;
        if(u->curve_running) {
            u->curve_pos+=u->curve_step;
            if(u->curve_pos>=1) {
                if(f->trigger) {u->curve_pos=1;u->curve_running=0;}
                else u->curve_pos-=1;
            }
        }
        float wet=x,phase_amount=point*.01f;
        switch(f->target) {
        case CURVE_VOLUME: return x*(1-strength*(1-phase_amount));
        case CURVE_LOWPASS:
        case CURVE_HIGHPASS:
            u->smooth+=cutoff[bound((int)point,0,100)]*(x-u->smooth);
            wet=f->target==CURVE_LOWPASS?u->smooth:x-u->smooth;
            break;
        case CURVE_PAN: {
            float pan=2*phase_amount-1;
            wet=x*(1-fmaxf(0,u->curve_right?-pan:pan));
            break;
        }
        case CURVE_DRIVE: {
            float gain=12*phase_amount*phase_amount;
            wet=x*(1+gain)/(1+gain*fabsf(x));
            break;
        }
        case CURVE_CRUSH: {
            int bits=15-bound((int)(phase_amount*12+.5f),0,12);
            int steps=1<<bits;
            if(point>0) wet=roundf(x*steps)/steps;
            break;
        }
        case CURVE_REPEAT:
            wet=repeat_slice(u,x,(f->trigger || u->curve_running)?phase_amount:0);
            break;
        }
        return x+strength*(wet-x);
    }
    case COMP: {
        detector=filtered_key(u,detector);
        if(u->creative->key_listen) return detector;
        update_compressor(u,v.amount,fabsf(detector));
        y=x*(u->reduction_gain*u->makeup);
        break;
    }
    default:
        return x;
    }
    if(u->tone!=50 && v.type!=REVERB_DEVICE && !(v.type==ECHO && (u->model==BUCKET_ECHO || u->model==TAPE_ECHO))) {
        y=wet_tone(u,y);
    }
    return x + (y - x) * v.mix * .01f;
}
static float tap(int ch, int lag) {
    return lag<=delay_age?delays[ch][(writepos-(unsigned)lag)&(RING-1)]:0.f;
}
static float reverse_tap(int ch, int n) {
    int pos = writepos % (unsigned)n;
    float w = 1 - fabsf(2.f * pos / n - 1.f);
    int other = (pos + n / 2) % n;
    return tap(ch, 1 + 2 * pos) * w + tap(ch, 1 + 2 * other) * (1 - w);
}
static void utility_stereo(const Unit *u,float *left,float *right) {
    float l=*left*u->trim_l,r=*right*u->trim_r;
    float mid=(l+r)*.5f,side=(l-r)*(.5f*u->stereo_width);
    *left=mid+side;*right=mid-side;
}
/* Run one slot at a time so a stereo-linked device sees both channels at its
   actual position, including the output of the preceding master insert. */
static void slot_block(int track,int slot,float *audio,int frames,int stride) {
    int channel=track>=RIGHT_TRACK?track-RIGHT_TRACK:track<TRACKS?track:TRACKS;
    Insert device=song.rack[channel][slot].device;
    Unit *unit=&units[track][slot];
    if(device.type==UTILITY_DEVICE) {
        if(stride==2) for(int i=0;i<frames;i++) utility_stereo(unit,audio+2*i,audio+2*i+1);
        else for(int i=0;i<frames;i++) audio[i]*=unit->trim_l;
        return;
    }
    if(device.type==LIMITER_DEVICE) {
        for(int i=0;i<frames;i++) {
            float *frame=audio+i*stride;
            float peak=stride==2?fmaxf(fabsf(frame[0]),fabsf(frame[1])):fabsf(frame[0]);
            float scale=peak_gain(unit->limiter,&unit->reduction_gain,peak);
            frame[0]*=scale;
            if(stride==2) frame[1]*=scale;
        }
        return;
    }
    if(device.type!=EQ_DEVICE) {
        int key=keyed(device.type)?song.rack_dynamics[channel][slot].key:0;
        const float *detector=key?key_audio[key-1]:audio;
        int step=key?1:stride;
        for(int i=0;i<frames;i++) audio[i*stride]=insert(unit,device,audio[i*stride],detector[i*step]);
        return;
    }
    for(int b=0;b<4;b++) {
        Filter *f=&eq[track][slot][b];
        if(!f->on) continue;
        float z1=f->z1,z2=f->z2;
        for(int i=0;i<frames;i++) {
            float x=audio[i*stride];
            /* In a peaking band b1=a1 and b2-a2=1-b0. */
            float excitation=f->boost*x;
            float correction=excitation+z1;
            z1=z2-f->a1*correction;
            z2=-excitation-f->a2*correction;
            audio[i*stride]=x+correction;
        }
        f->z1=z1; f->z2=z2;
    }
}

typedef struct {
    float left, right, verb, aux_l[SEND_COUNT], aux_r[SEND_COUNT];
} BusFrame;

static void stereo_delay(float sl,float sr,float *left,float *right) {
    int d = delayframes, type = song.delaytype;
    float dl, dr;
    if (type == REVERSE) {
        int n = bound(d, 32, (RING - 2) / 2);
        dl = reverse_tap(0, n);
        dr = reverse_tap(1, n);
    } else {
        dl=tap(0,d);
        dr=tap(1,type==STEREO?d*3/4:type==DUAL?d*2/3:d);
        if(type==TAPE) {
            unsigned phase_index=(phase>>5)&1023;
            float sin_now=flutter[phase_index],sin_next=flutter[(phase_index+1)&1023];
            float wow=15*(sin_now+(sin_next-sin_now)*(phase&31)/32.f);
            int base=(int)floorf(wow);
            float frac=wow-base;
            dl=tap(0,d+base);dr=tap(1,d-base);
            dl+=frac*(tap(0,d+base+1)-dl);
            dr+=frac*(tap(1,d-base-1)-dr);
        }
        if (type == MULTI) {
            dl = .55f * dl + .45f * tap(1, d / 2);
            dr = .55f * dr + .45f * tap(0, d / 3);
        }
        if (type == GRAINS || type == SHIMMER) {
            int window = type == GRAINS ? 4800 : 2448;
            float u = (writepos % (unsigned)window) / (float)window;
            float v = u + .5f;
            if (v >= 1)
                v -= 1;
            float weight = .5f - .5f * flutter[((int)(u * 1024) + 256) & 1023];
            int start = type == GRAINS ? (int)(d * .45f) : d;
            for (int ch = 0; ch < 2; ch++) {
                float speed = type == SHIMMER ? -1.f : (ch ? -.5f : .5f);
                float x = start + window + u * window * speed, y = start + window + v * window * speed;
                int a = (int)x, b = (int)y;
                float first = tap(ch, a) + (tap(ch, a + 1) - tap(ch, a)) * (x - a),
                      second = tap(ch, b) + (tap(ch, b + 1) - tap(ch, b)) * (y - b);
                if (ch)
                    dr = first * weight + second * (1 - weight);
                else
                    dl = first * weight + second * (1 - weight);
            }
        }
        if (type == MONO)
            dl = dr = (dl + dr) * .5f;
        if (type == DIFFUSE) {
            float taps[2] = {dl, dr};
            for (int ch = 0; ch < 2; ch++) {
                int k = writepos & 1023;
                float z = diffmem[ch][k] - .57f * taps[ch];
                diffmem[ch][k] = taps[ch] + .57f * z;
                taps[ch] = z;
            }
            dl = taps[0];
            dr = taps[1];
        }
        if (type == DUAL) {
            dl = .7f * dl + .3f * tap(0, d / 2);
            dr = .7f * dr + .3f * tap(1, d / 3);
        }
    }
    float damp = .04f + .91f * (100 - song.damping) * .01f, fb = song.feedback * .01f;
    for (int ch = 0; ch < 2; ch++) {
        float delayed = (ch == 0) ? dl : dr;
        if (type == PING || type == DUB)
            delayed = (ch == 0) ? dr : dl;
        dark[ch] += damp * (delayed - dark[ch]);
        float repeat = dark[ch] * fb;
        if (type == TAPE || type == DUB)
            repeat /= 1.f + (type==DUB ? 1.7f : 1.3f)*fabsf(repeat);
        float input = ch ? sr : sl;
        if (type == PING)
            input = ch ? 0 : (sl + sr) * .71f;
        delays[ch][writepos & (RING - 1)] = input + repeat;
    }
    if (type == DUCK) {
        float x = fmaxf(fabsf(sl), fabsf(sr));
        duckenv += (x > duckenv ? .03f : .00035f) * (x - duckenv);
        float duck = 1.f / (1 + 16 * duckenv);
        dl *= duck;
        dr *= duck;
    }
    *left=dl*song.return_a*.01f;*right=dr*song.return_a*.01f;
    if(delay_age<RING) delay_age++;
}

static void sum_returns(BusFrame *bus, float *stereo,int frame,int tap,float *take) {
    float *aux_l=bus->aux_l,*aux_r=bus->aux_r;
    float left=bus->left,right=bus->right,verb=bus->verb;
    if(return_processor[1].type==FXCOUNT) aux_l[1]=aux_r[1]=verb;
    for(int i=0;i<pre_count;i++) {
        int b=pre_bus[i];
        int pos=writepos&8191, read=(writepos-predelay[b])&8191;
        pre[b][0][pos]=aux_l[b];pre[b][1][pos]=aux_r[b];
        if(pre_frames[b]<predelay[b]) aux_l[b]=aux_r[b]=0;
        else {aux_l[b]=pre[b][0][read];aux_r[b]=pre[b][1][read];}
        if(pre_frames[b]<8192) pre_frames[b]++;
    }
    verb=aux_l[1];

    float ret_l[SEND_COUNT]={0},ret_r[SEND_COUNT]={0};
    if(return_processor[1].type==FXCOUNT) {
        float q[4], sum = 0;
        for (int i = 0; i < 4; i++) {
            q[i] = room[i].filled>=room_lengths[i] ? room[i].buf[room[i].pos] : 0;
            sum += q[i];
        }
        float decay = .50f + song.room * .0046f;
        for (int i = 0; i < 4; i++) {
            Reflection *c = &room[i];
            float v = .5f * sum - q[i];
            c->lp += room_pole * (v - c->lp);
            c->buf[c->pos] = (i & 1 ? -verb : verb) * .42f + c->lp * decay;
            if(c->filled<room_lengths[i]) c->filled++;
            if (++c->pos == room_lengths[i])
                c->pos = 0;
        }

        ret_l[1]=(q[0]-q[2])*song.return_b*.01f;ret_r[1]=(q[1]-q[3])*song.return_b*.01f;
    }
    if(song.returns[0].type==FXCOUNT) stereo_delay(aux_l[0],aux_r[0],ret_l,ret_r);
    for(int i=0;i<num_returns;i++) {
        int b=active_returns[i];Insert ret=return_processor[b];
        if(ret.type==REVERB_DEVICE) {
            float mid=.35f*(aux_l[b]+aux_r[b]);
            aux_l[b]=mid+.30f*aux_l[b];aux_r[b]=mid+.30f*aux_r[b];
        }
        float level=ret.mix*.01f;ret.mix=100;
        if(ret.type==UTILITY_DEVICE) {
            ret_l[b]=aux_l[b]*level;ret_r[b]=aux_r[b]*level;
            utility_stereo(&aux_units[b][0],&ret_l[b],&ret_r[b]);
        } else if(ret.type==LIMITER_DEVICE) {
            Unit *u=&aux_units[b][0];
            float scale=level*peak_gain(u->limiter,&u->reduction_gain,fmaxf(fabsf(aux_l[b]),fabsf(aux_r[b])));
            ret_l[b]=aux_l[b]*scale;ret_r[b]=aux_r[b]*scale;
        } else {
            int key=keyed(ret.type)?song.bus_dynamics[b].key:0;
            ret_l[b]=level*insert(&aux_units[b][0],ret,aux_l[b],key?key_audio[key-1][frame]:aux_l[b]);
            ret_r[b]=level*insert(&aux_units[b][1],ret,aux_r[b],key?key_audio[key-1][frame]:aux_r[b]);
        }
    }
    for(int i=0;i<wide_count;i++) {
        int b=wide_bus[i];
        float mid=.5f*(ret_l[b]+ret_r[b]),side=.5f*(ret_l[b]-ret_r[b])*width[b];
        ret_l[b]=mid+side;ret_r[b]=mid-side;
    }
    if(tap>=0) {take[2*frame]=ret_l[tap];take[2*frame+1]=ret_r[tap];}
    for(int b=0;b<2;b++) {left+=ret_l[b];right+=ret_r[b];}
    for(int i=0;i<num_returns;i++) {
        int b=active_returns[i];
        if(b>=2) {left+=ret_l[b];right+=ret_r[b];}
    }
    stereo[0]=left;
    stereo[1]=right;
    writepos++;
    phase++;
}

void mix_sources(float *lanes,float *sides,unsigned active,int stride,float *stereo,int frames,float *peaks,double beat,int clock_on) {
    for(unsigned fresh=active&~stereo_active;fresh;fresh&=fresh-1) {
        int t=__builtin_ctz(fresh);
        if(stereo_from[t]==RACK_SLOTS) prepare_row(RIGHT_TRACK+t,t);
    }
    stereo_active|=active;
    for(int i=0;i<sync_count;i++) {
        Unit *u=sync_units[i];double cycles=beat*u->cycles_per_beat;
        u->curve_pos=(float)(cycles-floor(cycles));u->curve_running=clock_on;
    }
    int tap=resample_source(DECK);
    float take[2*MIX_FRAMES];
    BusFrame bus[MIX_FRAMES];
    memset(bus,0,(size_t)frames*sizeof *bus);
    /* Take every requested key before any source goes through its rack or fader. */
    for(unsigned keys=key_tracks;keys;keys&=keys-1) {
        int key=__builtin_ctz(keys);
        const float *mid=lanes+key*stride;
        if(sides && (active&(1u<<key))) {
            const float *side=sides+key*stride;
            for(int i=0;i<frames;i++) key_audio[key][i]=fabsf(mid[i]+side[i])>=fabsf(mid[i]-side[i])?mid[i]+side[i]:mid[i]-side[i];
        } else memcpy(key_audio[key],mid,(size_t)frames*sizeof(float));
    }
    for(int t=0;t<TRACKS;t++) {
        float *audio=lanes+t*stride;
        if(!num_slots[t] && levels[t]==0.f && gain[t]==0.f) {
            if(tap==1+t) memset(take,0,2*frames*sizeof(float));
            continue;
        }
        float lr[2*MIX_FRAMES];
        /* Preserve the mono history of preceding inserts. Expand at the
           first stereo effect, or at the source for a real stereo voice. */
        int split=(stereo_active&(1u<<t))?0:stereo_from[t], j=0;
        while(j<num_slots[t] && active_slots[t][j]<split)
            slot_block(t,active_slots[t][j++],audio,frames,1);
        int wide=split<RACK_SLOTS;
        if(wide) {
            for(int i=0;i<frames;i++) {
                float side=(active&(1u<<t))?sides[t*stride+i]:0;
                lr[2*i]=audio[i]+side;lr[2*i+1]=audio[i]-side;
            }
            for(;j<num_slots[t];j++) {
                int slot=active_slots[t][j],type=song.rack[t][slot].device.type;
                slot_block(t,slot,lr,frames,2);
                if(type!=LIMITER_DEVICE && type!=UTILITY_DEVICE) slot_block(RIGHT_TRACK+t,slot,lr+1,frames,2);
            }
        }
        float level=gain[t],peak=0;
        for(int i=0;i<frames;i++) {
            level+=.01f*(levels[t]-level);
            float x=(wide?.5f*(lr[i*2]+lr[i*2+1]):audio[i])*level;
            audio[i]=x;
            peak=fmaxf(peak,fabsf(x));
            float xl=x*panl[t],xr=x*panr[t];
            if(wide) {
                float l=lr[2*i]*level,r=lr[2*i+1]*level;
                peak=fmaxf(peak,fmaxf(fabsf(l),fabsf(r)));xl=l*panl[t];xr=r*panr[t];
            }
            if(tap==1+t) {take[2*i]=xl;take[2*i+1]=xr;}
            bus[i].left+=xl;
            bus[i].right+=xr;
            for(unsigned routes=send_routes[t];routes;routes&=routes-1) {
                int b=__builtin_ctz(routes);
                bus[i].aux_l[b]+=xl*send_gain[t][b];
                bus[i].aux_r[b]+=xr*send_gain[t][b];
            }
            bus[i].verb+=x*send_gain[t][1];
        }
        gain[t]=level;
        if(peaks) peaks[t]=fmaxf(peaks[t],peak);
    }
    for(int i=0;i<frames;i++) sum_returns(&bus[i],stereo+2*i,i,tap-TRACKS-1,take);
    if(tap>0) resample_block(take,frames);
    for(int j=0;j<bus_on;j++) {
        int slot=active_slots[TRACKS][j];
        Insert device=song.rack[TRACKS][slot].device;
        int type=device.type;
        if(type==COMP) {
            /* Detect both channels after the previous insert, then apply one
               gain to the pair so a panned hit cannot pull the stereo image. */
            Unit *left=&units[TRACKS][slot],*right=&units[TRACKS+1][slot];
            int key=song.rack_dynamics[TRACKS][slot].key;
            for(int i=0;i<frames;i++) {
                float *pair=stereo+2*i;
                float l=filtered_key(left,key?key_audio[key-1][i]:pair[0]);
                float r=filtered_key(right,key?key_audio[key-1][i]:pair[1]);
                if(left->creative->key_listen) {pair[0]=l;pair[1]=r;continue;}
                update_compressor(left,device.amount,fmaxf(fabsf(l),fabsf(r)));
                float gain=left->reduction_gain*left->makeup;
                float wet_l=pair[0]*gain,wet_r=pair[1]*gain;
                if(left->tone!=50) {wet_l=wet_tone(left,wet_l);wet_r=wet_tone(right,wet_r);}
                pair[0]+=(wet_l-pair[0])*device.mix*.01f;
                pair[1]+=(wet_r-pair[1])*device.mix*.01f;
            }
            right->reduction_gain=left->reduction_gain;
            continue;
        }
        slot_block(TRACKS,slot,stereo,frames,2);
        if(type!=LIMITER_DEVICE && type!=UTILITY_DEVICE) slot_block(TRACKS+1,slot,stereo+1,frames,2);
    }
    float peak=0;
    for(int i=0;i<frames;i++) {
        float left=stereo[2*i]*(song.master*.011f), right=stereo[2*i+1]*(song.master*.011f);
        float maximum=fmaxf(fabsf(left),fabsf(right));
        float target=maximum>.95f ? .95f/maximum : 1;
        if(target<mastergain) mastergain=target;
        else mastergain+=(target-mastergain)*.0004f;
        stereo[2*i]=left*mastergain;
        stereo[2*i+1]=right*mastergain;
        peak=fmaxf(peak,fmaxf(fabsf(stereo[2*i]),fabsf(stereo[2*i+1])));
    }
    if(peaks) peaks[TRACKS]=fmaxf(peaks[TRACKS],peak);
}

void mix_block(float *lanes,int stride,float *stereo,int frames,float *peaks) {
    mix_sources(lanes,NULL,0,stride,stereo,frames,peaks,0,0);
}
void mix_reduction(Meter *m) {
    for(int t=0;t<=TRACKS;t++) for(int s=0;s<RACK_SLOTS;s++) {
        float g=units[t][s].reduction_gain;
        int type=song.rack[t][s].device.type;
        if((type==COMP || type==DEESS_DEVICE) && (t==TRACKS || (stereo_active & (1u<<t)) || s>=stereo_from[t])) {
            int right=t==TRACKS?t+1:RIGHT_TRACK+t;
            g=fminf(g,units[right][s].reduction_gain);
        }
        m->rack_reduction[t][s]=g;
    }
    for(int b=0;b<SEND_COUNT;b++) {
        float g=aux_units[b][0].reduction_gain;
        if(song.returns[b].type==COMP || song.returns[b].type==DEESS_DEVICE) g=fminf(g,aux_units[b][1].reduction_gain);
        m->return_reduction[b]=g;
    }
}

/* The impulse-response diagnostics also exercise single-frame edits. */
void mix_tracks(float *lanes,float *left,float *right) {
    float stereo[2];
    mix_block(lanes,1,stereo,1,NULL);
    *left=stereo[0]; *right=stereo[1];
}
