#include "studio.h"
#include "curve_fx.h"
#include "factory_cues.h"
#include "user_presets.h"
#include "dynamics.h"
static int meter_extent(float amplitude,int pixels) {
    if(amplitude<=.001f) return 0;
    return bound((int)lroundf(pixels*(1.f+log10f(amplitude)/3.f)),0,pixels);
}
static void peak_readout(int x,int y,float amplitude) {
    if(amplitude<.001f) label(x,y,0,MUTED,"< -60 dBFS");
    else txt(x,y,0,amplitude>=.89125f?CORAL:TEXT,"%.1f dBFS",20.f*log10f(amplitude));
}
static void mixer_console(const Meter *m) {
    label_fit(28,150,2,TEXT,track_name(&song,ui.track),306);
    txt(348,143,1,MUTED,"T%02d   /   %s",ui.track+1,tr(mix_parameter(ui.mix_lane)));
    label(348,174,0,MUTED,"Peak");
    peak_readout(411,174,m->channels[ui.track].held);
    label(645,139,0,TEXT,"Master");
    peak_readout(863,139,fmaxf(m->output[0].held,m->output[1].held));
    for(int ch=0;ch<2;ch++) {
        int y=167+ch*16, x=673, width=323;
        label(645,y-5,0,MUTED,ch?"R":"L");
        rect(x,y,width,5,LINE);
        int fill=meter_extent(m->output[ch].level,width);
        rect(x,y,fill,5,LIME);
        if(fill>width*9/10) rect(x+width*9/10,y,fill-width*9/10,5,CORAL);
        int mark=meter_extent(m->output[ch].held,width);
        if(mark) rect(x+mark-1,y-2,2,9,TEXT);
    }
    int width,height;
    panel_size(primary_window,ren,&width,&height);
    if(width<=720 && !companion_active()) {
        /* Two rows keep all twelve tracks visible on a 3.5-inch display. */
        int pitch=primary_height>768?281:218;
        for(int t=0;t<TRACKS;t++) {
            Track *a=&song.track[t];int x=26+(t%6)*163,y=206+t/6*pitch;
            int selected=t==ui.track;
            Color ink=selected?CORAL:MUTED;
            rect(x,y,156,pitch-8,selected?CELL:PANEL);
            if(selected) rect(x,y,156,4,CORAL);
            txt(x+10,y+12,1,ink,"%02d",t+1);
            label_fit(x+50,y+14,0,TEXT,track_name(&song,t),100);
            int bar=pitch-102;
            rect(x+15,y+55,10,bar,LINE);
            int level=meter_extent(m->channels[t].level,bar);
            rect(x+15,y+55+bar-level,10,level,LIME);
            if(level>bar*9/10) rect(x+15,y+55+bar-level,10,level-bar*9/10,CORAL);
            int mark=meter_extent(m->channels[t].held,bar);
            if(mark) rect(x+12,y+55+bar-mark,16,2,TEXT);
            rect(x+53,y+55,3,bar,LINE);
            rect(x+37,y+55+(bar-8)*(100-a->level)/100,35,8,selected?CORAL:TEXT);
            txt(x+82,y+50,2,TEXT,"%d",a->level);
            rect(x+82,y+99,60,2,LINE);rect(x+111,y+94,2,12,FAINT);
            rect(x+82+a->pan*56/100,y+93,4,14,ink);
            txt(x+82,y+114,0,ink,"%+d",2*(a->pan-50));
            if(ui.mix_lane>=2) txt(x+80,y+143,0,LIME,"%c %d",'A'+ui.mix_lane-2,*send_amount(t,ui.mix_lane-2));
            rect(x+8,y+pitch-42,66,29,a->mute?CORAL:LINE);
            rect(x+81,y+pitch-42,66,29,a->solo?LIME:LINE);
            label(x+34,y+pitch-39,0,a->mute?INK:TEXT,"M");
            label(x+109,y+pitch-39,0,a->solo?INK:TEXT,"S");
        }
    } else for(int t=0;t<TRACKS;t++) {
        Track *a=&song.track[t];int x=25+t*81, selected=t==ui.track;
        Color ink=selected?CORAL:MUTED;
        rect(x,205,76,430,selected?CELL:PANEL);
        if(selected) rect(x,205,76,3,CORAL);
        txt(x+8,222,1,ink,"%02d",t+1);
        if(song.lane_name[t][0]) label_fit(x+5,259,0,TEXT,song.lane_name[t],66);
        else label_fit(x+7,259,0,FAINT,tr("Track"),65);
        rect(x+13,306,4,168,LINE);
        int level=meter_extent(m->channels[t].level,168);
        rect(x+11,474-level,8,level,LIME);
        if(level>151) rect(x+11,474-level,8,level-151,CORAL);
        for(int tick=1;tick<5;tick++) rect(x+21,474-168*tick/5,4,1,FAINT);
        int mark=meter_extent(m->channels[t].held,168);
        if(mark) rect(x+9,474-mark,12,2,TEXT);
        rect(x+41,306,3,168,LINE);
        int y=470-a->level*160/100;
        rect(x+29,y,28,8,selected?CORAL:TEXT);
        txt(x+23,484,1,TEXT,"%d",a->level);
        rect(x+9,540,57,2,LINE);rect(x+37,535,1,12,FAINT);
        rect(x+9+a->pan*53/100,534,4,14,ink);
        rect(x+5,568,30,32,a->mute?CORAL:CELL);rect(x+41,568,30,32,a->solo?LIME:CELL);
        label(x+13,573,0,a->mute?INK:MUTED,"M");label(x+50,573,0,a->solo?INK:MUTED,"S");
        if(ui.mix_lane>=2) txt(x+18,608,0,ink,"%d%%",*send_amount(t,ui.mix_lane-2));
    }
    Track *a=&song.track[ui.track];
    int square=primary_height>768;
    int y=square?780:650;
    if(!square) txt(28,y,1,TEXT,"%s %d   %s %+d",tr("Level"),a->level,tr("Pan"),2*(a->pan-50));
    for(int i=0;i<(square?SEND_COUNT:4);i++) {
        int b=square?i:ui.mix_bank*4+i,x=(square?28:390)+(i%4)*(square?245:153),row=y+50*(i/4);
        int enabled=song.returns[b].type,v=*send_amount(ui.track,b);
        Color color=!enabled?FAINT:b+2==ui.mix_lane?CORAL:LIME;
        txt(x,row,1,color,"%c",'A'+b);
        if(!enabled) continue;
        if(square) label_fit(x+24,row+2,0,TEXT,tr(device_label(enabled,b)),136);
        txt(x+(square?168:32),row,1,TEXT,"%d%%",v);
        int w=square?223:131;
        rect(x,row+32,w,3,LINE);rect(x,row+32,w*v/100,3,color);
    }
}
static void hit_preview(int x,int y,int w,int h,int kit,int note,int decay,Color color) {
    int size=0;const int16_t *pcm=kit_voice(kit,note,105,decay,&size);
    if(!pcm || size<2) return;
    for(int i=0;i<w;i+=3) {
        int peak=0,base=(int)((long)i*size/w),span=size/w;
        for(int j=0;j<6;j++) {
            int n=bound(base+span*j/2,0,size-1);
            int amp=abs(pcm[n]);if(amp>peak) peak=amp;
        }
        int bar_h=1+(h-1)*peak/32768;
        rect(x+i,y+h-bar_h,2,bar_h,color);
    }
}
static void oscillator_strip(const Project *project,int id,int y,int focused) {
    const OscBank *osc=&project->bank[id];
    const Articulation *art=&project->articulation[id];
    int acid=ladder_model(project->patch[id].type) && art->acid_wave;
    float pwm=0;
    if(project->pwm_depth[id]) {
        float t=(SDL_GetTicks()%60000)*.001f;
        float rate=.05f+.0012f*project->pwm_rate[id]*project->pwm_rate[id];
        pwm=.0045f*project->pwm_depth[id]*sinf(6.283185f*t*rate);
    }
    static const char *const wave_names[]={"Tri","Saw","Pulse","Noise"};
    if(acid) {
        rect(601,y,386,100,CELL);
        label(614,y+7,1,TEXT,"Accent amount");
        bar(614,y+68,346,art->acid_accent*.01f,CORAL);
    }
    for(int j=0;j<(acid?1:3);j++) {
        int x=405+j*196, wave=acid?art->acid_wave:osc->wave[j], prev=y+60;
        int pulse=project->patch[id].type==CHIP && art->sid_pulse[j]?art->sid_pulse[j]:osc->pulse;
        float width=acid?.5f:fminf(.98f,fmaxf(.02f,trio_pulse_width(pulse)+pwm));
        Color ink=j==focused?CORAL:MUTED;
        rect(x,y,190,100,CELL);
        txt(x+9,y+3,0,ink,"OSC %d   %s",j+1,wave_names[wave]);rect(x+8,y+60,174,1,LINE);
        for(int i=0;i<84;i++) {
            float ph=fmodf(i/52.f,1),amp=wave==0?1-4*fabsf(ph-.5f):wave==1?2*ph-1:
                      wave==2?(ph<width?1.f:-1.f):((i*61%41)/20.f-1.f);
            int next=y+60-(int)(22*amp*(acid?1.f:osc->level[j]*.01f));
            rect(x+10+2*i,next<prev?next:prev,2,abs(next-prev)+2,ink);prev=next;
        }
    }
}
/* MSFA encodes the signal between operators in two buses. Track their writers
   so the same algorithm shown in the editor drives the factory preview. */
static void dx_panel(int algorithm,int top,int focus) {
    extern int relay_dx_route(int,int);
    int sources[3]={0}, output=0;
    for(int i=0;i<6;i++) {
        int flags=relay_dx_route(algorithm,i), from=(flags>>4)&3, to=flags&3;
        int x=423+92*i,y=top+(to==0?37:0);
        int writers=from?sources[from]:0;
        for(int j=0;j<i;j++) if(writers&(1<<j)) {
            int sx=423+j*92+63,lane=y+10+(j%3)*5;
            rect(sx,top+15,x-sx-9,2,FAINT);
            rect(x-11,lane<top+15?lane:top+15,2,abs(lane-top-15)+2,FAINT);
            rect(x-11,lane,11,2,FAINT);
        }
        if(to) sources[to]=(flags&4?sources[to]:0)|(1<<i);
        else output|=1<<i;
    }
    int first=-1,last=-1;
    for(int i=0;i<6;i++) {
        int carrier=(output>>i)&1, x=423+92*i,y=top+(carrier?37:0);
        Color fill=focus==5-i?CORAL:carrier?LIME:CELL;
        rect(x,y,63,32,fill);
        txt(x+10,y+5,0,focus==5-i || carrier?INK:TEXT,"OP %d",6-i);
        if(carrier) {rect(x+31,y+32,2,12,MUTED);if(first<0) first=x+31;last=x+31;}
    }
    if(first>=0) rect(first,top+80,last-first+2,2,MUTED);
}
static const char *pad_abbreviation(int kit,int pad) {
    static const char *const standard[]={"BD","SD","CP","RS","LT","MT","CH","OH","CR"};
    if(kit==1 && pad==5) return "HT";
    if(kit==1 && pad==8) return "CY";
    return standard[pad];
}
/* Factory previews may refer to a user wavetable which is not loaded into
   either deck. Read its project frames directly, without changing the engine. */
typedef struct {const void *a,*b; float fraction;} PreviewFrame;
static PreviewFrame preview_frame(const Sound *s,int osc,float position) {
    const WaveBank *w=&s->osc[osc];
    if(w->frames) {
        float z=position*(w->frames-1);int a=(int)z,b=bound(a+1,0,w->frames-1);
        return (PreviewFrame){w->pcm[a],w->pcm[b],z-a};
    }
    const int16_t *a,*b;float f;
    vector_tables(0,0,osc,0,0,position,&a,&b,&f);
    return (PreviewFrame){a,b,f};
}
static float preview_osc(const PreviewFrame *frame,float p,int warp) {
    p+=warp*.00135f*sinf(6.283185f*p);
    float pos=(p-floorf(p))*WTSIZE;
    int i=(int)pos%WTSIZE,j=(i+1)%WTSIZE;
    const uint8_t *a=frame->a,*b=frame->b;
    int16_t a0,a1,b0,b1;
    memcpy(&a0,a+2*i,2);memcpy(&a1,a+2*j,2);memcpy(&b0,b+2*i,2);memcpy(&b1,b+2*j,2);
    float x=a0+(a1-a0)*(pos-floorf(pos)),y=b0+(b1-b0)*(pos-floorf(pos));
    return (x+(y-x)*frame->fraction)/32768.f;
}
static float preview_pair(const PreviewFrame pair[2],const Sound *s,float phase,int detune) {
    float a=preview_osc(pair,phase,s->warp), b=preview_osc(pair+1,phase*(1+.00012f*detune),s->warp);
    return a+(b-a)*s->blend*.01f;
}
static void layer_panel(const Project *model,int id,int top) {
    const Sound *s=&model->sound[id];
    LayerSettings m=s->layers.tag==LAYER_TAG?s->layers:LAYER_DEFAULT;
    int engine=model->patch[id].type;
    for(int j=0;j<2;j++) {
        int x=408+j*290;
        Color ink=j?CORAL:LIME;
        rect(x,top,280,92,CELL);
        txt(x+10,top+5,1,ink,"%c   %s",'A'+j,layer_mode_name(engine,m.mode[j]));
        float position=(j?model->patch[id].shape:model->patch[id].tone)*.01f;
        PreviewFrame source={0};
        if(engine==PRISM) source=preview_frame(s,j,position);
        float at=m.attack[j]*.01f,dec=m.decay[j]*.01f;
        float attack=.0006f+1.6f*at*at*at,decay=.009f+3.4f*dec*dec*dec;
        int previous=top+76;
        for(int i=0;i<122;i++) {
            float t=i/72.f;
            float amplitude=(1-expf(-t/attack))*(.48f+.52f*expf(-t/decay));
            int y=top+76-(int)(45*amplitude);
            if(engine==PRISM) y=top+55-(int)(22*preview_osc(&source,i/121.f,0));
            if(i) rect(x+10+2*i,y<previous?y:previous,2,abs(y-previous)+1,ink);
            previous=y;
        }
        int level=j?s->blend:100-s->blend;
        rect(x+10,top+84,257,2,LINE);
        if(level) rect(x+10,top+84,257*level/100,2,ink);
    }
}
static void studio_trace(int id,const AttackScope *scope) {
    const Patch *p=&song.patch[id]; int y=244;
    rect(406,198,584,98,CELL);
    rect(419,y,555,1,LINE);
    int asset=-1;
    if(modern_engine(p->type)) {layer_panel(&song,id,199);return;}
    if(p->type==CHIP || ladder_model(p->type)) {oscillator_strip(&song,id,199,ui.osc);return;}
    if(p->type==KIT) {
        extern const int drumnotes[];extern const char *const drumlabels[];
        txt(417,200,1,TEXT,"%s   /   %s",kit_names[song.kit[id]],kit_pad_label(song.kit[id],ui.drum));
        for(int i=0;i<9;i++) {
            int x=411+i*64,sel=i==ui.drum,lit=sel && (int32_t)(ui.pad_flash_until-SDL_GetTicks())>0;
            rect(x,239,58,55,sel?(lit?CORAL:LIME):PANEL);
            label(x+10,241,1,sel?INK:MUTED,pad_abbreviation(song.kit[id],i));
            const SampleZone *z=&song.play[id].zone[i];
            int asset=sample_by_name(z->wav[ui.layer]);
            if(asset<0) asset=sample_by_name(z->wav[1-ui.layer]);
            if(asset>=0 && samples[asset].pcm) {
                const Sample *hit=&samples[asset];
                for(int k=0;k<48;k++) {
                    int pos=(int)((int64_t)k*(hit->count-1)/47);
                    float mid=hit->pcm[pos],side=hit->side?hit->side[pos]:0;
                    int h=bound((int)(12*fmaxf(fabsf(mid+side),fabsf(mid-side))),1,10);
                    rect(x+5+k,275-h,1,2*h,sel?INK:FAINT);
                }
            } else hit_preview(x+5,264,48,21,song.kit[id],drumnotes[i],song.pad[id][i].decay,sel?INK:FAINT);
        }
        return;
    }
    if(p->type==SAMPLE || p->type==GRANULAR)
        for(int i=0;i<nsamples;i++) if(samples[i].pcm && !strcmp(samples[i].name,p->sample)) {asset=i;break;}
    if(p->type==DX) {dx_panel(song.sound[id].dx[134],207,ui.op);return;}
    if((p->type==SAMPLE || p->type==GRANULAR) && asset<0) {label(432,224,1,MUTED,"Choose a WAV in Source");return;}
    if(p->type==PLUCK || p->type==KICK || p->type==HAT || p->type==SNARE) {
        rect(406,198,584,98,CELL);
        label(420,201,0,MUTED,"VOICE ATTACK     43 ms");
        if(scope->program!=id || scope->track!=ui.track || !scope->frames) {
            label(420,251,1,TEXT,"X   Play note");return;
        }
        rect(423,258,4*SCOPE_BINS,1,LINE);
        int count=(scope->frames+SCOPE_STRIDE-1)/SCOPE_STRIDE;
        float peak=.015f;
        for(int i=0;i<count;i++) peak=fmaxf(peak,fmaxf(-scope->low[i],scope->high[i]));
        for(int i=0;i<count;i++) {
            int top=258-(int)(31*scope->high[i]/peak);
            int bottom=258-(int)(31*scope->low[i]/peak);
            rect(423+4*i,top,3,bottom-top+1,LIME);
        }
        return;
    }
    PreviewFrame pair[2];
    if(p->type==VECTOR) {
        pair[0]=preview_frame(&song.sound[id],0,p->tone*.01f);
        pair[1]=preview_frame(&song.sound[id],1,1-p->tone*.01f);
    }
    float mod_previous=0;
    int previous=y;
    for(int i=0;i<275;i++) {
        float phase=fmodf(i/89.f,1), amp=0;
        if(asset>=0) amp=samples[asset].pcm[(int)((int64_t)i*(samples[asset].count-1)/274)];
        else if(p->type==VECTOR) {
            amp=preview_pair(pair,&song.sound[id],i/89.f,p->shape);
        } else if(p->type==WAVE) {
            extern float rack0_preview_wave(float,float);
            amp=rack0_preview_wave(phase+song.timbre[id].bend*.00145f*sinf(6.283185f*phase),p->tone*.01f);
        } else if(p->type==FM) {
            float ratio=1+(int)(p->tone*.07f)+song.timbre[id].fine*.01f;
            mod_previous=sinf(6.283185f*(i/89.f*ratio+mod_previous*song.timbre[id].feedback*.0045f));
            amp=sinf(6.283185f*(phase+1.4f*p->shape*.01f*mod_previous));
        } else if(p->type==ANALOG) {
            float blend=p->shape*.01f,sub=song.timbre[id].sub*.008f;
            amp=(2*phase-1)*(1-blend)+(phase<.16f+.0068f*p->tone?1:-1)*blend;
            amp+=(sinf(3.141593f*i/89.f)-amp)*sub;
        }
        else amp=sinf(phase*6.283f)+.22f*p->tone*.01f*sinf(phase*18.85f);
        int next=y-(int)(bound((int)(amp*35),-40,40));
        rect(421+2*i,next<previous?next:previous,2,abs(next-previous)+2,LIME);previous=next;
    }
}
/* The transfer plot uses the static, pre-tone response. Dynamics time constants
   and sample-and-hold remain audible in audition, outside this static view. */
static void reduction_readout(float gain) {
    float db=gain>0.f?fmaxf(0.f,-20.f*log10f(gain)):0.f;
    txt(675,201,0,db>.1f?CORAL:MUTED,"GR  %.1f dB",db);
    bar(849,214,116,fminf(db/24.f,1.f),CORAL);
}
static int transfer_panel(const Meter *meter) {
    int aux = ui.page == SENDS;
    if(ui.page==MASTER && ui.rack==RACK_SLOTS+2) {
        rect(406,196,584,134,CELL);
        txt(419,203,0,MUTED,"MIC   %s",mic_on()?"LIVE":"OFF");
        if(mic_on()) peak_readout(589,203,mic_peak());
        bar(762,216,204,meter_extent(mic_peak(),204)/204.f,CORAL);
        txt(419,248,0,TEXT,"MIDI IN     %.32s",midi_connection(0));
        txt(419,284,0,TEXT,"MIDI OUT    %.32s",midi_connection(1));
        return 1;
    }
    if(ui.page==MASTER && ui.rack==RACK_SLOTS) {
        rect(406,196,584,134,CELL);
        label(420,201,0,TEXT,"Output limiter");
        reduction_readout(meter->output_reduction);
        label(420,250,0,MUTED,"After crossfade and live FX");
        label(420,285,0,MUTED,"Stereo linked   /   Sample peak");
        return 1;
    }
    if (!aux && ui.rack >= RACK_SLOTS) return 0;
    const Insert *slot = aux ? &song.returns[ui.rack] :
        &edit_slot()->device;
    int type = slot->type;
    if(type==SHAPER_DEVICE) {
        const CreativeFx *f=aux?&song.bus_creative[ui.rack]:&song.rack_creative[ui.page==MASTER?TRACKS:ui.track][ui.rack];
        rect(406,196,584,134,CELL);
        label(420,201,0,MUTED,curve_target_name(f->target));
        for(int i=0;i<8;i++) {
            int x=427+i*68,y=309-f->points[i]*.72f;
            int end=309-f->points[i==7?(f->trigger?7:0):i+1]*.72f;
            rect(x,238,1,72,LINE);
            for(int j=0;j<68;j+=2) {
                int a=y+(end-y)*j/68,b=y+(end-y)*(j+2)/68;
                rect(x+j,a<b?a:b,2,abs(b-a)+2,LIME);
            }
            rect(x-3,y-3,7,7,i==ui.curve_point?CORAL:TEXT);
        }
        return 1;
    }
    if(type==DEESS_DEVICE) {
        rect(406,196,584,134,CELL);
        label(420,201,0,TEXT,"Sibilance band");
        reduction_readout(aux?meter->return_reduction[ui.rack]:meter->rack_reduction[ui.page==MASTER?TRACKS:ui.track][ui.rack]);
        const CreativeFx *f=aux?&song.bus_creative[ui.rack]:&song.rack_creative[ui.page==MASTER?TRACKS:ui.track][ui.rack];
        txt(420,267,1,MUTED,"%.2f kHz     Range %.1f dB",2.5*exp2(f->frequency*.02),f->range*.5);
        return 1;
    }
    if (type != DRIVE && type != COMP && type != GATEFX && type != FOLD && type != CRUSH && type != LIMITER_DEVICE) return 0;
    int character = aux ? song.return_character[ui.rack] : edit_slot()->character;
    float amount=slot->amount*.01f, wet=aux?1.f:slot->mix*.01f;
    rect(406,196,584,134,CELL);
    const Dynamics *dyn=aux?&song.bus_dynamics[ui.rack]:&song.rack_dynamics[ui.page==MASTER?TRACKS:ui.track][ui.rack];
    float makeup=type==COMP?quarter_db_gain(dyn->makeup):1.f;
    PeakCoeffs limit={0};
    if(type==LIMITER_DEVICE) {limit=peak_coeffs(dyn->limiter);wet=1.f;}
    label(420,202,0,MUTED,"Input / output");
    if(type==COMP || type==LIMITER_DEVICE)
        reduction_readout(aux?meter->return_reduction[ui.rack]:meter->rack_reduction[ui.page==MASTER?TRACKS:ui.track][ui.rack]);
    for (int k=0;k<5;k++) rect(422+137*k,237,1,78,LINE);
    rect(422,276,550,1,LINE);
    int previous=276;
    for (int i=0;i<=274;i++) {
        float x=i/137.f-1.f, y=x;
        if (type==COMP) y=x*makeup*compression_gain(fabsf(x),slot->amount,character);
        else if(type==LIMITER_DEVICE) y=copysignf(fminf(limit.ceiling,fabsf(x)*limit.input),x);
        else if(type==DRIVE) {
            y=drive_transfer(x,slot->amount,character,*surface_fx().model);
        }
        else if(type==GATEFX) y=fabsf(x)>.006f+.29f*amount?x:0;
        else if(type==FOLD) y=1-fabsf(fmodf(fabsf(x*(1+9*amount)+1),4)-2);
        else {int q=1<<(14-slot->amount/9);y=roundf(x*q)/q;}
        int next=276-bound((int)(37*(x+wet*(y-x))),-40,40);
        if (i) rect(422+2*i,next<previous?next:previous,2,abs(next-previous)+2,LIME);
        previous=next;
    }
    return 1;
}
static void table_preview(int engine,const Project *model) {
    const Patch *p=&model->patch[0];
    label(419,276,0,MUTED,"WAVETABLE POSITION");
    txt(866,274,1,TEXT,"%d%%",p->tone);
    float focus=p->tone*.01f;
    for(int row=0;row<5;row++) {
        float m=row==4?focus:row/3.f;
        int base=row==4?365:349+row*8, start=435+(row==4?14:(3-row)*10);
        const Sound *s=&model->sound[0];
        PreviewFrame pair[2];
        if(engine==VECTOR) {pair[0]=preview_frame(s,0,m);pair[1]=preview_frame(s,1,1-m);}
        int prev=base;
        for(int i=0;i<150;i++) {
            extern float rack0_preview_wave(float,float);
            float phase=i/150.f,amp;
            if(engine==VECTOR) amp=preview_pair(pair,s,phase,p->shape);
            else amp=rack0_preview_wave(phase+model->timbre[0].bend*.00145f*sinf(6.283185f*phase),m);
            int next=base-(int)(amp*36);
            rect(start+i*3,next<prev?next:prev,3,abs(next-prev)+1,row==4?LIME:LINE);prev=next;
        }
    }
}
static void source_preview(int engine,const Project *model,const CueTrace *trace) {
    int grain=engine==GRANULAR;
    const Patch *p=&model->patch[0];
    label(419,275,0,MUTED,grain?"GRAIN WINDOWS":"WAV REGION");
    int from=430+5*p->sample_start,to=430+5*model->sample_opts[0].end;
    rect(from,320,to-from,73,CELL);
    const Sample *src=NULL;
    for(int i=0;i<nsamples;i++) if(samples[i].pcm && !strcmp(samples[i].name,p->sample)) {src=&samples[i];break;}
    for(int i=0;i<160;i++) {
        int x=430+i*500/160,h=1;
        if(src) {
            float peak=0;int j=(int)((int64_t)i*src->count/160);
            for(int k=0;k<12;k++) peak=fmaxf(peak,fabsf(src->pcm[bound(j+k*7,0,src->count-1)]));
            h+=peak*34;
        } else if(trace) h+=trace->peak[i]*28/255;
        rect(x,356-h,2,2*h,x>=from && x<to?MUTED:FAINT);
    }
    if(grain) {
        int w=24+p->tone,spread=18+p->shape;
        for(int i=0;i<2;i++) {int x=from+53+i*spread;rect(x,314+i*3,w,2,CORAL);rect(x,314+i*3,2,81-3*i,CORAL);}
    } else {rect(from,316,2,80,CORAL);rect(to,316,2,80,CORAL);}
}
/* The example is separate from both live decks. Only its first patch is touched. */
static void instrument_preview(int engine,int preset,int row,int count,int bank) {
    static Project factory_example;
    int personal=bank && ui.user_bank;
    static int cached=-1;
    if(!personal && cached!=preset) {
        memset(&factory_example.patch[0],0,sizeof(Patch));
        load_preset(&factory_example,0,preset);cached=preset;
    }
    const Project *preview=personal?user_model():&factory_example;
    const CueTrace *trace=personal?user_trace():factory_trace(preset);
    static const char *const families[ENGINES]={
        "Saw / pulse + sub oscillator","Two-operator phase modulation","Single-cycle wavetable morph",
        "Excited string resonator","Pitch envelope / sine body","Drum body + filtered noise",
        "Metal oscillators + noise","Pitched PCM playback","Six operators / 32 algorithms",
        "Dual wavetable / unison","Drum machines","Overlapping sample grains",
        "C64-style pulse / triangle / sync","Three oscillators / ladder filter","Key-zoned PCM / two layers","DCO / sub / stereo chorus","Dual VCO / poly modulation","Dual VCO / state-variable filter","DCO / envelope PWM / chorus","Dual DCO / cross modulation","Seven-saw stack / virtual analog","Dual VCO / switchable filter","Four LA partials / structure","Monophonic acid / accent / slide","Three VCOs / ladder contour","Dual tables / harmonic warp","Parallel synth layers"
    };
    label(405,147,3,TEXT,engines[engine]);label(408,209,1,MUTED,families[engine]);
    if(!preview) {
        label(406,296,2,TEXT,count?"Unreadable preset":"Your sounds");
        label(409,362,1,MUTED,count?"Choose another sound.":"Saved presets appear here.");
        if(!count && engine==song.patch[selected_patch()].type) label(409,443,1,CORAL,"Y   Save current sound");
        return;
    }
    rect(405,266,586,151,PANEL);
    if(engine==CHIP || ladder_model(engine)) {
        oscillator_strip(preview,0,287,-1);
    } else if(engine==KIT) {
        extern const int drumnotes[];
        int model=preview->kit[0];
        if(model==1) label(419,277,1,TEXT,"606  /  7 voices + 808 clap & rim");
        else txt(419,277,1,TEXT,"%s  /  %d %s",kit_names[model],kit_rows(model),
                 model?"sampled voices":"synth voices");
        for(int i=0;i<9;i++) {
            int x=417+63*i;rect(x,321,56,73,CELL);label(x+9,327,1,i==0?CORAL:TEXT,pad_abbreviation(preview->kit[0],i));
            hit_preview(x+4,358,47,26,preview->kit[0],drumnotes[i],preview->pad[0][i].decay,FAINT);
        }
    } else if(modern_engine(engine)) {
        layer_panel(preview,0,290);
    } else if(engine==VECTOR || engine==WAVE) {
        table_preview(engine,preview);
    } else if(engine==SAMPLE || engine==GRANULAR) {
        source_preview(engine,preview,trace);
    } else if(engine==DX) {
        txt(420,276,1,MUTED,"Algorithm %02d",preview->sound[0].dx[134]+1);
        dx_panel(preview->sound[0].dx[134],316,-1);
    } else if(engine==FM) {
        txt(420,276,1,MUTED,"Ratio %.2f     Feedback %d%%",
            1+(int)(preview->patch[0].tone*.07f)+preview->timbre[0].fine*.01f,preview->timbre[0].feedback);
        rect(430,316,122,43,CELL);label(444,324,1,TEXT,"Modulator");
        rect(552,337,111,2,MUTED);rect(662,337,2,37,MUTED);rect(662,372,76,2,MUTED);
        rect(738,350,125,44,LIME);label(752,359,1,INK,"Carrier");
        if(preview->timbre[0].feedback) {
            rect(457,359,2,26,CORAL);rect(457,383,66,2,CORAL);rect(521,359,2,26,CORAL);
        }
    } else {
        /* Actual output of the selected factory patch, taken near the first attack. */
        label(419,275,0,MUTED,"OUTPUT DETAIL");
        int previous=350;
        rect(420,350,554,1,LINE);
        for(int i=0;trace && i<CUE_BINS;i++) {
            int next=350-44*trace->cycle[i]/127;
            int x=420+i*554/CUE_BINS;
            rect(x,next<previous?next:previous,4,abs(next-previous)+2,LIME);previous=next;
        }
    }
    txt(409,453,0,MUTED,personal?"USER PRESET     %02d / %02d":bank?"FACTORY PRESET     %02d / %02d":"AUDITION     %02d / %02d",row+1,count);
    if(bank && !personal) txt(838,453,0,MUTED,"%s",role_names[preset_role(preset)]);
    label_raw(405,483,personal?2:3,TEXT,personal?user_name(row):preset_name(preset));
    int elapsed=(int32_t)(SDL_GetTicks()-ui.cue_started);
    int playing=ui.cue_started && elapsed>=0 && elapsed<1536;
    rect(405,557,586,83,CELL);
    for(int i=0;trace && i<CUE_BINS;i++) {
        int h=1+trace->peak[i]*32/255,x=416+i*564/CUE_BINS;
        rect(x,598-h,2,2*h,playing && i*1536/CUE_BINS<=elapsed?CORAL:MUTED);
    }
    if(playing) rect(416+elapsed*564/1536,562,2,72,CORAL);
}
static void engine_picker(void) {
    int id=selected_patch(),pos=engine_selection(),engine=engine_order[pos];
    int ids[128],n=shown_presets(engine,ids),row=bank_cursor(ids,n);
    int bank=ui.instrument_open==PICK_PRESET;
    int personal=bank && ui.user_bank;
    if(personal) {row=ui.user_row;n=user_count();}
    int size=bank?n:ENGINES, selected=bank?row:pos;
    int first=visible(selected,size,8);
    if(bank) {
        rect(26,152,121,38,personal?PANEL:CELL);rect(153,152,100,38,personal?CELL:PANEL);
        label(36,156,1,personal?MUTED:TEXT,"Relay");label(164,156,1,personal?TEXT:MUTED,"User");
        rect(personal?153:26,188,personal?100:121,2,CORAL);
    } else txt(26,156,1,MUTED,"%s  /  P%02d",track_name(&song,ui.track),id+1);
    txt(292,161,0,FAINT,"%02d/%02d",size?selected+1:0,size);
    for(int i=first;i<first+8 && i<size;i++) {
        int y=206+(i-first)*55,focus=i==selected;
        int loaded=personal?!strcmp(user_name(i),song.user_sound[id]):bank?patch_preset(&song,id)==ids[i]:song.patch[id].type==engine_order[i];
        rect(26,y,342,50,focus?CELL:PANEL);
        if(focus) rect(26,y,5,50,CORAL);
        label_fit(43,y+8,personal && strlen(user_name(i))>16?1:2,focus?TEXT:MUTED,personal?user_name(i):bank?preset_name(ids[i]):engines[engine_order[i]],310);
        if(bank && !personal && preset_pinned(ids[i])) {
            rect(325,y+18,9,11,CORAL);rect(328,y+29,3,7,CORAL);
        }
        if(loaded) rect(343,y+22,8,8,LIME);
    }
    if(size>8) {
        rect(376,206,2,435,LINE);rect(375,206+first*435/size,4,8*435/size,MUTED);
    }
    if(bank && !personal) txt(28,646,0,MUTED,"SELECT   Type / %s",tr(role_names[ui.role]));

    if(bank && has_native_library(engine)) label(407,646,0,MUTED,engine==JP8000 && !personal?"R   Roland sound library":engine==MINID && !personal?"R   Moog sound charts":"R   Instrument banks");
    if(personal && n) label(28,646,0,MUTED,"MENU  Delete preset");
    instrument_preview(engine,personal?-1:ids[row],row,n,bank);
}
static void amplitude_envelope(const Patch *p) {
    int x[]={420,441+p->attack,485+p->attack+p->decay,833-p->release,968};
    int y[]={282,214,282-68*p->sustain/100,282-68*p->sustain/100,282};
    rect(406,198,584,98,CELL);
    for(int j=0;j<4;j++) {
        rect(x[j],207,1,79,LINE);
        for(int k=x[j];k<x[j+1];k+=2) {
            int pos=y[j]+(y[j+1]-y[j])*(k-x[j])/(x[j+1]-x[j]);
            int end=y[j]+(y[j+1]-y[j])*(k+2-x[j])/(x[j+1]-x[j]);
            rect(k,end<pos?end:pos,2,abs(end-pos)+2,LIME);
        }
    }
}
static void dx_envelope(const uint8_t *op,int number) {
    rect(406,198,584,98,CELL);
    if(number<0) label(418,202,0,MUTED,"PITCH ENVELOPE");
    else txt(418,202,0,MUTED,"OP %d   /   LEVEL ENVELOPE",number+1);
    int length[4],sum=0;
    for(int i=0;i<4;i++) {length[i]=20+99-op[i];sum+=length[i];}
    int x=421,y=282-op[7]/2;
    for(int i=0;i<4;i++) {
        int stop=x+length[i]*548/sum,end=282-op[4+i]/2;
        rect(x,232,1,55,LINE);
        for(int j=x;j<stop;j+=2) {
            int a=y+(end-y)*(j-x)/(stop-x),b=y+(end-y)*(j+2-x)/(stop-x);
            rect(j,a<b?a:b,2,abs(b-a)+2,i==3?CORAL:LIME);
        }
        x=stop;y=end;
    }
}
/* Shared by the small single-screen editor and the full-width DS surface.
   Read only the active region, bounded work even for a minute-long file. */
static void grain_waveform(const Meter *m,int id,SDL_Rect r) {
    Patch *p=&song.patch[id];
    int asset=sample_by_name(p->sample);
    rect(r.x,r.y,r.w,r.h,CELL);
    if(asset<0 || !samples[asset].pcm || samples[asset].count<2) {
        label_fit(r.x+14,r.y+r.h/2-14,1,MUTED,tr("Choose a WAV in Source"),r.w-28);return;
    }
    const Sample *s=&samples[asset];
    int lo=(int)((int64_t)s->count*p->sample_start/100);
    int end=(int)((int64_t)s->count*song.sample_opts[id].end/100);
    int n=bound(end-lo,1,s->count-lo);
    int mid=r.y+r.h/2;
    for(int j=1;j<8;j++)rect(r.x+j*r.w/8,r.y,1,r.h,LINE);
    for(int x=0;x<r.w;x+=3) {
        float peak=0;
        for(int k=0;k<6;k++) {
            int i=lo+(int)((int64_t)(2*x+k)*(n-1)/(2*r.w+4));
            float a=fabsf(s->pcm[i])+(s->side && song.sample_edit[id].stereo?fabsf(s->side[i]):0);
            peak=fmaxf(peak,a);
        }
        int h=bound((int)(peak*(r.h/2-2)),1,r.h/2-2);
        rect(r.x+x,mid-h,2,h*2,MUTED);
    }
    const int t=ui.track;
    int running=m->cloud[t].count && m->cloud[t].program==id;
    float pos=song.articulation[id].grain_position*.01f;
    if(song.sample_opts[id].reverse) pos=1-pos;
    if(running) {
        pos=m->cloud[t].head;
        for(int j=0;j<m->cloud[t].count;j++) {
            int x=r.x+bound((int)(m->cloud[t].read[j]*(r.w-4)),0,r.w-4);
            int h=3+(int)(m->cloud[t].window[j]*(r.h/2-4));
            rect(x,mid-h,4,h*2,LIME);
        }
    }
    int x=r.x+bound((int)(pos*(r.w-3)),0,r.w-3);
    rect(x,r.y,3,r.h,CORAL);
}
static void instrument_console(const Meter *meter) {
    const AttackScope *scope=&meter->scope;
    if(ui.instrument_open==PICK_BANK) {
        int id=selected_patch(),engine=song.patch[id].type;
        label_raw(28,155,2,TEXT,engines[engine]);
        const char *names[]={"Instrument banks","Relay","User"};
        int first=has_native_library(engine)?BANK_HARDWARE:BANK_RELAY;
        for(int i=first;i<=BANK_USER;i++) {
            int y=224+(i-first)*92;
            rect(28,y,968,79,i==ui.bank_source?CELL:PANEL);
            if(i==ui.bank_source) rect(28,y,5,79,CORAL);
            label(51,y+19,2,i==ui.bank_source?TEXT:MUTED,names[i]);
        }
        return;
    }
    if(ui.instrument_open!=EDIT_ENGINE) {engine_picker();return;}
    int id=selected_patch(), engine=song.patch[id].type;
    int ref=patch_preset(&song,id), rows=studio_rows();
    ui.rack=bound(ui.rack,0,rows-1);
    const char *sound=song.user_sound[id][0]?song.user_sound[id]:ref>=0?preset_name(ref):native_patch_name(&song,id);
    char name[72];
    txt(27,150,0,MUTED,"%s   /   Patch %02d",track_name(&song,ui.track),id+1);
    rect(26,192,343,83,ui.rack==0?CELL:PANEL);
    if(!ui.rack) rect(26,192,5,83,CORAL);
    label(44,198,0,LIME,"Y  Banks");
    label(166,199,0,MUTED,"MENU  Save as");
    txt(44,225,strlen(sound)>16?1:2,TEXT,"%s%s",sound,(song.preset_ref[id]&128)?" *":"");
    for(int i=1;i<rows;i++) {
        int y=289+(i-1)*54,sel=ui.rack==i;
        rect(26,y,343,49,sel?CELL:PANEL);
        if(sel) rect(26,y,5,49,ui.panel?FAINT:CORAL);
        label_fit(45,y+7,2,sel?TEXT:MUTED,tr(studio_row(i,name,sizeof name)),313);
    }
    rect(385,150,1,507,LINE);
    const char *section=studio_row(ui.rack,name,sizeof name);
    label(407,146,2,TEXT,!ui.rack?"Choose preset":section);
    if(!ui.rack) {
        rect(407,205,583,88,PANEL);
        label(426,214,0,MUTED,"A   BROWSE");
        label(425,241,2,TEXT,"Instrument presets");
        rect(407,309,583,88,PANEL);
        label(426,318,0,MUTED,"MENU   SAVE AS");
        label(425,345,2,TEXT,"Save current sound");
        return;
    }
    Knob knobs[64]; int n=studio_knobs(knobs);
    if(!n) return;
    const char *param_label=knobs[ui.panel?bound(ui.param,0,n-1):0].label;
    int lower_env=companion_active() && (surface_page()==SURFACE_ENVELOPE || surface_page()==SURFACE_DX_ENV || surface_page()==SURFACE_GRAIN);
    if(!lower_env) {
        if(!strcmp(section,"Envelope") && engine==DX && strncmp(param_label,"Pitch ",6) &&
           strcmp(param_label,"Attack") && strcmp(param_label,"Decay") && strcmp(param_label,"Sustain") && strcmp(param_label,"Release"))
            dx_envelope(song.sound[id].dx+(5-ui.op)*21,ui.op);
        else if(engine==DX && !strcmp(section,"Envelope") && !strncmp(param_label,"Pitch ",6)) dx_envelope(song.sound[id].dx+126,-1);
        else if(!strcmp(section,"Envelope")) amplitude_envelope(&song.patch[id]);
        else if(!strcmp(section,"Modulation") && n && (!strncmp(param_label,"Voice LFO",9) ||
            !strncmp(param_label,"LFO to",6) || !strcmp(param_label,"Velocity to cutoff"))) {
            const VoiceMod *m=&song.modulation[id];
            rect(406,198,584,98,CELL);
            txt(417,205,0,MUTED,"VOICE LFO     %.2f Hz",.05f+.001995f*m->rate*m->rate);
            int prev=261;
            for(int j=0;j<272;j++) {
                float p=fmodf(j/118.f,1.f);
                float u=m->shape==0?sinf(p*6.283185f):m->shape==1?1.f-2.f*fabsf(2.f*p-1.f):m->shape==2?2.f*p-1.f:p<.5f?1.f:-1.f;
                int y=262-(int)(20*u);
                rect(420+j*2,y<prev?y:prev,2,abs(y-prev)+2,LIME);prev=y;
            }
        } else if(engine==GRANULAR && (instrument_section()==6 || instrument_section()==2)) {
            label_fit(413,196,0,TEXT,sample_title(song.patch[id].sample),410);
            txt(843,196,0,LIME,"%s  %d%%",song.articulation[id].grain_freeze?"HOLD":"SCAN",song.articulation[id].grain_position);
            grain_waveform(meter,id,(SDL_Rect){407,225,583,78});
        } else if(engine==SAMPLE && !strcmp(section,"Source")) {
            const Patch *p=&song.patch[id];const SampleEdit *e=&song.sample_edit[id];
            const Sample *sample=NULL;
            const char *source=p->sample;
            if(song.play[id].keymap) {
                const SampleZone *zone=&song.play[id].zone[ui.zone];
                if(zone->wav[ui.layer][0]) source=zone->wav[ui.layer];
                else if(zone->wav[1-ui.layer][0]) source=zone->wav[1-ui.layer];
            }
            int sample_id=sample_by_name(source);
            if(sample_id>=0 && samples[sample_id].pcm) sample=&samples[sample_id];
            rect(406,196,584,104,CELL);
            if(sample) {
                txt(417,201,0,MUTED,"%s   %.2f s   %s",sample->side && e->stereo?"STEREO":"MONO",sample->count/(float)SR,
                    song.play[id].keymap?"KEY MAP":(const char *[]){"GATE","ONE-SHOT","SLICES","BEAT WARP"}[e->mode]);
                label_fit(610,201,0,TEXT,sample_title(source),358);
                int begin=420+p->sample_start*5.5f,end=420+song.sample_opts[id].end*5.5f;
                for(int j=0;j<275;j++) {
                    float peak=0;
                    for(int k=0;k<8;k++) {
                        int index=(int)((int64_t)(8*j+k)*(sample->count-1)/2199);
                        float mid=sample->pcm[index],side=e->stereo && sample->side?sample->side[index]:0;
                        peak=fmaxf(peak,fabsf(mid)+fabsf(side));
                    }
                    int h=bound((int)(25*peak),1,27),x=420+j*2;
                    rect(x,267-h,2,h*2,x>=begin && x<=end?MUTED:LINE);
                }
                rect(begin,235,2,58,CORAL);rect(end,235,2,58,CORAL);
                if(!song.play[id].keymap && (e->mode==SAMPLE_SLICES || e->mode==SAMPLE_BEATS)) {
                    int count=2<<e->slices;
                    for(int j=1;j<count;j++) {
                        int selected=j==1+bound(ui.slice_marker,0,count-2);
                        rect(begin+slice_boundary(e,end-begin,j),239,selected?3:1,53,selected?CORAL:LIME);
                    }
                } else if(e->mode==SAMPLE_GATE && song.sample_opts[id].loop) {
                    int left=begin+(end-begin)*e->loop_in/100,right=begin+(end-begin)*e->loop_out/100;
                    rect(left,235,right-left,3,LIME);
                }
            } else label(420,229,1,MUTED,"Browse WAV to choose a sample");
        } else studio_trace(id,scope);
    }
    ui.param=bound(ui.param,0,n-1);
    int shown=lower_env?6:4,first=visible(ui.param,n,shown);
    for(int i=first;i<first+shown && i<n;i++) {
        int y=(lower_env?196:321)+(i-first)*77, sel=ui.panel && i==ui.param;
        rect(407,y,583,69,sel?CELL:PANEL);
        if(sel) rect(407,y,4,69,CORAL);
        Knob k=knobs[i];char val[160];knob_text(k,val,sizeof val);
        label_fit(423,y+12,1,sel?TEXT:MUTED,tr(k.label),298);
        label_fit(730,y+11,strlen(val)>12?1:2,TEXT,val,248);
        if(k.value && k.max>0) bar(730,y+49,235,*k.value/(float)k.max,sel?CORAL:FAINT);
    }
    if(n>shown) txt(411,659,0,MUTED,"%d-%d / %d",first+1,first+shown,n);
}
static void curve_thumbnail(const CurvePreset *preset,int x,int y,Color color) {
    for(int segment=0;segment<8;segment++) {
        int start=preset->points[segment],end=preset->points[(segment+1)%8];
        for(int i=0;i<12;i+=2) {
            int from=(12*start+(end-start)*i)/60;
            int to=(12*start+(end-start)*(i+2))/60;
            rect(x+12*segment+i,y-(from>to?from:to),2,abs(from-to)+2,color);
        }
    }
}
static void rack_console(const Meter *meter) {
    int rows=studio_rows(), selected=studio_selected_row();
    ui.rack=studio_row_slot(selected);
    char name[70];
    txt(28,153,1,MUTED,"%s",ui.page==MASTER?tr("Master bus"):ui.page==SENDS?tr("Return tracks"):track_name(&song,ui.track));
    int spacing=rows>7?52:65;
    int top=visible(selected,rows,8);
    for(int i=top;i<rows && i<top+8;i++) {
        int y=198+(i-top)*spacing,sel=i==selected;
        rect(26,y,344,spacing-6,sel?CELL:PANEL);
        if(sel) rect(26,y,4,spacing-6,ui.panel?FAINT:CORAL);
        label_fit(43,y+11,1,sel?TEXT:MUTED,tr(studio_row(studio_row_slot(i),name,sizeof name)),315);
    }
    rect(385,150,1,503,LINE);
    label(406,148,2,TEXT,studio_row(ui.rack,name,sizeof name));
    Knob knobs[64];int n=studio_knobs(knobs);
    if(ui.panel==2 && n) {
        int first_choice=knobs[0].value && !*knobs[0].value;
        int first=first_choice+visible(ui.device_choice-first_choice,knobs[0].max+1-first_choice,8);
        for(int j=first;j<first+8 && j<=knobs[0].max;j++) {
            int y=203+(j-first)*54;
            rect(407,y,583,47,j==ui.device_choice?CELL:PANEL);
            label(425,y+8,1,j==ui.device_choice?CORAL:TEXT,j?device_label(picker_device(j,ui.page==SENDS?ui.rack:-1),ui.page==SENDS?ui.rack:-1):"Remove effect");
        }
        return;
    }
    if(ui.panel==3 || ui.panel==4) {
        int models=ui.panel==4;
        FxChoices menu=fx_choices(models);
        int count=menu.count,loaded=menu.selected,first=visible(ui.device_choice,count,7);
        int shaper=!models && n && knobs[0].value && *knobs[0].value==SHAPER_DEVICE;
        if(shaper) {
            const CurvePreset *preset=curve_preset(ui.device_choice);
            txt(412,202,1,MUTED,"%s   /   %s",curve_target_name(preset->target),curve_cycle_name(preset->division));
        } else txt(412,202,1,MUTED,"%s",menu.title);
        for(int j=first;j<first+7 && j<count;j++) {
            int y=251+(j-first)*56,selected=j==ui.device_choice;
            rect(407,y,583,49,selected?CELL:PANEL);
            if(selected) rect(407,y,4,49,CORAL);
            label(425,y+7,2,selected?TEXT:MUTED,fx_choice_name(models,j));
            if(shaper) curve_thumbnail(curve_preset(j),832,y+33,selected?CORAL:FAINT);
            if(j==loaded) rect(953,y+20,8,8,LIME);
        }
        return;
    }
    if(!n) {
        label(411,230,1,MUTED,ui.page==MASTER && ui.rack==RACK_SLOTS+1?"A  Open performance pads":"Effect rack is full");
        return;
    }
    ui.param=bound(ui.param,0,n-1);
    int surface=companion_active()?surface_page():SURFACE_IDLE;
    int plot=0;
    if(surface!=SURFACE_EQ && surface!=SURFACE_DRIVE && surface!=SURFACE_CURVE) {
        plot=(ui.page==PROCESS || ui.page==MASTER) && ui.rack<RACK_SLOTS && edit_slot()->device.type==EQ_DEVICE;
        if(plot) eqplot(485,192,edit_slot()->eq);
        else plot=transfer_panel(meter);
    }
    int slots=plot?5:7, first=visible(ui.param,n,slots);
    for(int j=first;j<first+slots && j<n;j++) {
        Knob q=knobs[j];char val[160];
        int y=(plot?348:203)+(j-first)*60,sel=ui.panel && j==ui.param;
        rect(407,y,583,54,sel?CELL:PANEL); if(sel)rect(407,y,4,54,CORAL);
        if(q.format==K_SEND && q.index>=0) txt(421,y+8,1,sel?TEXT:MUTED,"%c   %s",'A'+q.index,q.label);
        else label(421,y+8,1,sel?TEXT:MUTED,q.label);
        knob_text(q,val,sizeof val);txt(757,y+10,0,TEXT,"%.21s",val);
        if(q.value && q.max>0 && q.format!=K_EFFECT && q.format!=K_TIME_MODEL && q.format!=K_ECHO_DIV && q.format!=K_ECHO_CLOCK && q.format!=K_DIV && q.format!=K_BOOL) bar(757,y+37,201,*q.value/(float)q.max,sel?CORAL:FAINT);
    }
    if(ui.page==SENDS) txt(410,650,0,MUTED,"FROM  T%02d  %.10s   /   POST-FADER",ui.track+1,track_name(&song,ui.track));
}
