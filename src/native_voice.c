#include "native_voice.h"
#include "native_bank.h"
#include <math.h>
#include <string.h>
extern const int16_t relay_keys_pcm[];
static float clip(float x,float low,float high) {return fminf(high,fmaxf(low,x));}
static float unit(int v) {return clip(v/127.f,0,1);}
static float pole_time(int setting) {
    return 1.f-expf(-1.f/(SR*(.001f*exp2f(setting*.099f))));
}
static void envelope(float *eg,int a,int d,int s,int r) {
    eg[0]=pole_time(a);eg[1]=pole_time(d);eg[2]=unit(s);eg[3]=pole_time(r);
}
static float advance(float *level,int *stage,const float *eg,int gate) {
    if(!gate) *stage=2;
    if(*stage==0) {
        *level+=eg[0]*(1.1f-*level);
        if(*level>=1.f){*level=1;*stage=1;}
    } else *level+=(*stage==1?eg[1]:eg[3])*((*stage==1?eg[2]:0)-*level);
    return *level;
}
static float tick(float p,float d) {p+=d;return p-floorf(p);}
static float edge(float x,float d) {
    if(x<d){x/=d;return 2*x-x*x-1;}
    if(x>1-d){x=(x-1)/d;return x*x+2*x+1;}
    return 0;
}
static float osc(float p,float d,float width,int mask) {
    float x=0;
    if(mask&1) x+=2*p-1-edge(p,d);
    if(mask&2) {
        float e=p-width;if(e<0)e++;
        /* A variable-width pulse has mean 2w-1. Remove it before the
           resonant filter so PWM and note envelopes cannot modulate DC. */
        x+=(p<width?1.f:-1.f)+edge(p,d)-edge(e,d)-(2*width-1);
    }
    if(mask&4) x+=1-4*fabsf(p-.5f);
    return x;
}
/* M1 EG stages are attack, decay to breakpoint, slope to sustain and
   release. The slope can rise again after a descending segment. */
typedef __typeof__(((NativeVoice *)0)->vda[0]) LayerEnvelope;
/* Pitch is sampled at the 16-frame control rate. Stage 2 holds its target
   until key-up. Editing a sounding patch preserves the contour position. */
static void set_pitch_curve(NativePitchEnvelope *e,float initial,const float targets[4],
                            const float seconds[4],int onset) {
    e->active=initial!=0;
    for(int s=0;s<4;s++) {
        e->target[s]=targets[s];
        e->active|=targets[s]!=0;
        e->coefficient[s]=-expm1f(-5.f*16.f/(SR*seconds[s]));
    }
    if(onset) {e->level=initial;e->stage=0;}
    e->ratio=e->active?exp2f(e->level):1;
}
static float pitch_ratio(NativePitchEnvelope *e,int gate,int update) {
    if(!e->active || !update) return e->ratio;
    if(!gate) e->stage=3;
    int s=e->stage;
    float diff=e->target[s]-e->level;
    if(diff==0 && s>=2) return e->ratio;
    e->level+=diff*e->coefficient[s];
    if(fabsf(diff)<.00025f) {
        e->level=e->target[s];
        if(s<2) e->stage++;
    }
    e->ratio=exp2f(e->level);
    return e->ratio;
}
static float m1_time(float setting) {return .002f*exp2f(.133f*clip(setting,0,110));}
static float stage_tracking(unsigned flags,int stage,float amount) {
    if(!(flags&(1u<<stage))) return 0;
    return (flags&(16u<<stage))?-amount:amount;
}
static void pcm_envelope(LayerEnvelope *e,const uint8_t *d,int bipolar,float key_scale,
                         float velocity_scale,unsigned key_mask,unsigned velocity_mask) {
    for(int i=0;i<4;i++) {
        float change=stage_tracking(key_mask,i,key_scale)+stage_tracking(velocity_mask,i,velocity_scale);
        float seconds=m1_time(d[i*2])*exp2f(clip(change,-4,4));
        e->slope[i]=-expm1f(-5.f/(SR*seconds));
        e->target[i]=i==3?(bipolar?(int8_t)d[7]/99.f:0):(bipolar?(int8_t)d[1+2*i]:d[1+2*i])/99.f;
    }
}
static float layer_step(LayerEnvelope *e,int gate) {
    if(!gate) e->stage=3;
    int stage=e->stage;
    float diff=e->target[stage]-e->level;e->level+=e->slope[stage]*diff;
    if(stage<2 && fabsf(diff)<.002f) {e->level=e->target[stage];e->stage++;}
    return e->level;
}
static void prepare_pcm(NativeVoice *v,const uint8_t *d,int key,float velocity,int start) {
    v->pcm_hold=!!(d[11]&2);v->drum_pan=0;
    static const int periods[]={367,183,92,46,23}, offsets[]={0,132120,198000,231120,247680};
    for(int i=0;i<2;i++) {
        const uint8_t *env=d+40*i;
        if(start) v->layer_dial[i]=-1;
        int source=d[12+2*i];v->source[i]=source;
        v->layer_level[i]=(i && d[10]!=1)?0:clip(env[86]/99.f,0,1);
        int target=key+12*(int8_t)d[13+2*i]+(i?(int8_t)d[16]:0);
        float cents=i?(int8_t)d[17]:0;
        /* NT multisounds keep a fixed pitch across the keyboard. */
        static const uint8_t fixed[100]={[24]=1,[43]=1,[47]=1,[49]=1,[53]=1,[55]=1,
            [57]=1,[59]=1,[62]=1,[65]=1,[67]=1,[68]=1,[75]=1,[76]=1};
        if(source<100 && fixed[source]) target+=60-key;
        int zone=(int)clip(floorf((target-36+6)/12.f),0,4);
        v->period[i]=periods[zone];v->offset[i]=source==0?255960+96000*zone:offsets[zone];
        if(source==6 && target<=35) {
            /* The two low organ keygroups follow the five piano samples. */
            int bottom=target<=32;
            v->offset[i]=255960 + 5*96000 + (bottom?0:490*360);
            v->period[i]=bottom?490:412;
        }
        v->length[i]=source==0?96000:v->period[i]*360;
        v->pitch[i]=440.f/SR*exp2f((target-69+cents*.01f)/12.f);
        v->external[i]=native_pcm_source(BANK_M1,source);
        const NativePCM *wave=v->external[i];
        v->rate[i]=wave?(float)wave->rate/SR*exp2f((target-(int)wave->root+cents*.01f-wave->fine)/12.f):v->pitch[i]*v->period[i];
        v->layer_base[i]=clip((env[71]+(key-(int)env[72])*(int8_t)env[73]*.01f)/99.f,0,1);
        v->layer_depth[i]=env[74]/99.f*clip(1+(velocity-1)*(int8_t)env[77]/99.f,0,2);
        float dynamics=.5f-velocity;
        pcm_envelope(&v->vdf[i],env+78,1,(env[72]-key)*env[75]/1188.f,
                     4*dynamics*env[76]/99.f,env[99],env[100]);
        pcm_envelope(&v->vda[i],env+92,0,(env[87]-key)*env[90]/1188.f,
                     4*dynamics*env[91]/99.f,env[101],env[102]);
        float depth=clip(1-dynamics*(int8_t)env[70]/50.f,0,2)/99.f;
        float speed=exp2f(4*dynamics*(int8_t)env[69]/99.f);
        float targets[]={clip((int8_t)env[65]*depth,-1,1),0,0,clip((int8_t)env[68]*depth,-1,1)};
        float seconds[]={m1_time(env[64])*speed,m1_time(env[66])*speed,.002f,m1_time(env[67])*speed};
        set_pitch_curve(&v->pitch_curve[i],clip((int8_t)env[63]*depth,-1,1),targets,seconds,start);
        v->layer_level[i]*=exp2f(clip((key-env[87])*(int8_t)env[88]/1188.f,-5,2));
        v->layer_level[i]*=clip(1+(velocity-1)*(int8_t)env[89]*.01f,0,1.8f);
        if(d[10]==2 && !i) {
            const uint8_t *best=NULL;
            for(int j=0;j<30;j++) {
                const uint8_t *r=d+143+7*j;
                if(r[0] && r[1]>=key && (!best || r[1]<best[1])) best=r;
            }
            if(!best || !(v->external[i]=native_pcm_source(PCM_M1_DRUM,best[0]))) v->layer_level[i]=0;
            else {
                float tune=(int8_t)best[3]*.1f+key-best[1];
                v->rate[i]=v->external[i]->rate/(float)SR*exp2f(tune/12);
                v->layer_level[i]*=exp2f((int8_t)best[4]*.035f);
                v->vda[i].slope[2]*=exp2f(-(int8_t)best[5]*.04f);
                v->drum_pan=best[2]<=10?(5-(int)best[2])*.2f:0;
            }
        }
        if(start) v->delay[i]=i?(int)(.0002f*d[18]*d[18]*SR):0;
    }
}
#include "roland_voice.inc"
void native_prepare(NativeVoice *v,const Project *p,int id,int key,float velocity,int start,unsigned seed) {
    int type=p->patch[id].type;
    const uint8_t *d=p->sound[id].osc[0].native.data;
    static const uint8_t initial_pcm[143]={[12]=6,[71]=99,[86]=99,[93]=99,[95]=99,[97]=99,[98]=20};
    static const uint8_t initial_j[19]={[5]=100,[10]=110,[13]=120,[16]=50,[17]=24};
    static const uint8_t initial_ob[128]={[0]=24,[1]=24,[2]=127,[3]=127,[7]=110,[12]=1,[19]=145,[27]=110,[29]=128,[31]=127,[40]=120};
    static const uint8_t initial_p[133]={[0]=48,[1]=48,[3]=1,[12]=1,[14]=110,[17]=110,[48]=120,[51]=1};
    if(memcmp(p->sound[id].osc[0].native.tag,"RBN1",4)) d=type==PCM_KEYS?initial_pcm:(type==JUNO || type==JUNO60)?initial_j:type==OB_SIX?initial_ob:initial_p;
    int juno=type==JUNO || type==JUNO60;
    v->type=type;
    if(start) {
        v->noise_state=seed|1;
        if(juno || type==JX8P || type==JUPITER || type==PROPHET || type==OB_SIX) {
            /* The envelope opens on oscillators already in flight. A divided
               sub must agree with the fundamental at the instant of key-on. */
            v->phase[0]=(seed>>8)/16777216.f;
            v->subphase=.5f*(v->phase[0]+(seed&128u ? 1.f : 0.f));
            v->phase[1]=juno?v->subphase:((seed*1664525u+1013904223u)>>8)/16777216.f;
        }
    }
    if(type==PCM_KEYS) {prepare_pcm(v,d,key,velocity,start);return;}
    float hz=440.f*exp2f((key-69)/12.f);
    static const uint8_t init_jx[59]={[11]=32,[12]=32,[13]=64,[16]=32,[17]=32,[19]=64,[20]=64,[28]=113,[34]=105,[41]=120,[54]=117};
    static const uint8_t init_jp[239]={[25]=64,[27]=64,[31]=57,[32]=86,[35]=25,[36]=50,[39]=2,[40]=1,[41]=107,[44]=64,[46]=64,[51]=119,[52]=64,[56]=119,[59]=64,[60]=64,[73]=2};
    static const uint8_t init_jup[61]={[16]=2,[17]=1,[18]=128,[19]=128,[20]=1,[23]=225,[28]=220,[31]=220,[35]=220,[48]=1};
    static const uint8_t init_la[448]={[0]=24,[1]=50,[2]=11,[6]=1,[8]=22,[9]=7,[15]=3,[13]=92,[35]=98,[36]=50,[44]=100,[45]=100,[46]=100,[47]=100,[174]=1,[406]=24,[407]=24,[408]=50,[409]=50,[416]=100,[417]=50};
    if(type>=JX8P && memcmp(p->sound[id].osc[0].native.tag,"RBN1",4))
        d=type==JP8000?init_jp:type==JX8P?init_jx:type==JUPITER?init_jup:init_la;
    if(type==JP8000) {prepare_jp(v,d,hz,key,start,seed);return;}
    if(type==JX8P) {prepare_jx(v,d,hz,key,velocity);return;}
    if(type==JUPITER) {prepare_jupiter(v,d,hz,key);return;}
    if(type==D50) {prepare_la(v,d,key,velocity,start);return;}
    if(juno) {
        unsigned sw=d[16],mode=d[17];
        v->pitch[0]=hz/SR*(sw&1?.5f:sw&4?2.f:1.f);
        v->mask[0]=((sw>>4)&1)|(((sw>>3)&1)<<1);
        v->mix[0]=.56f;v->sub=.65f*unit(d[15]);v->noise=.42f*unit(d[4]);
        v->width[0]=.5f-(mode&1?.47f*unit(d[3]):0);v->pwm=mode&1?0:.46f*unit(d[3]);
        v->flags=mode|((type==JUNO60 && d[18])?64:0);v->delta=(.08f+23.f*unit(d[0])*unit(d[0]))/SR;
        v->fade=1.f/(1+SR*.00012f*d[1]*d[1]);
        v->vibrato=.12f*unit(d[2]);v->filter_lfo=.75f*unit(d[8]);
        v->cutoff=unit(d[5]);v->res=unit(d[6]);v->filter_env=(mode&2?-1:1)*unit(d[7]);
        v->key_track=unit(d[9])*(key-60)/90.f;
        /* On the 106, VCA LEVEL is a bipolar patch balance control (-5..+5
           on the panel). Its bottom position still passes the envelope. */
        v->level=type==JUNO?.70f*exp2f(((int)d[10]-64)/80.f):unit(d[10]);
        int hp=3-((mode>>3)&3);
        v->highpass_rate=hp<2?0:hp==2?.019f:.051f;
        v->bass_gain=(type==JUNO && hp==0);
        v->chorus=sw&32?0:sw&64?1:2;
        if(type==JUNO60)
            panel_envelope(v->filter_adsr,d[11],d[12],d[13],d[14],1.f/127,11.55075f,13.28771f,1);
        else envelope(v->filter_adsr,d[11],d[12],d[13],d[14]);
        if(mode&4) envelope(v->amp_adsr,0,0,127,7);else memcpy(v->amp_adsr,v->filter_adsr,sizeof v->amp_adsr);
    } else if(type==OB_SIX) {
        v->pitch[0]=hz/SR*exp2f(((int)d[0]-24)/12.f);
        v->pitch[1]=(d[12]?hz:261.6256f)/SR*exp2f(((int)d[1]-24+((int)d[2]-127)/254.f)/12.f)*(d[13]?.03125f:1);
        for(int i=0;i<2;i++) {v->blend[i]=d[3+i]/255.f;v->width[i]=.04f+.92f*d[5+i]/255.f;v->mix[i]=.65f*unit(d[7+i]);}
        v->sub=.5f*unit(d[9]);v->noise=.4f*unit(d[10]);v->cutoff=clip(d[19]/164.f,0,1);
        v->res=unit(d[20]);v->key_track=clip(d[21]*.5f,0,1)*(key-60)/90.f;
        v->filter_mode=d[26]?-1:unit(d[23]);v->filter_env=(d[29]/127.f-1)*(d[22]?velocity:1);
        v->level=unit(d[27])*unit(d[31])*(d[43]?velocity:1);
        v->flags=(!!d[11])|((!!d[79])<<1)|((!!d[81])<<2)|((!!d[82])<<3);
        v->poly=(d[77]/127.f-1);v->poly_b=(d[78]/127.f-1);
        v->delta=(.08f+23.f*unit(d[59])*unit(d[59]))/SR;v->vibrato=d[64]?unit(d[63])*.1f:0;
        envelope(v->amp_adsr,d[36],d[38],d[40],d[42]);envelope(v->filter_adsr,d[35],d[37],d[39],d[41]);
    } else {
        /* In the Rev4 bank, adjacent coarse values share a chromatic key.
           Brass (25) and Harpsichord (48) are one octave apart. Osc B's
           fine control ranges upward from unison. */
        v->pitch[0]=hz/SR*exp2f(((int)(d[0]/2)-24)/12.f);
        float bhz=d[12]?hz:261.6256f;
        v->pitch[1]=bhz/SR*exp2f(((int)(d[1]/2)-24+unit(d[2]))/12.f)*(d[11]?.03125f:1);
        v->mask[0]=(!!d[3])|((!!d[4])<<1);v->mask[1]=(!!d[5])|((!!d[7])<<1)|((!!d[6])<<2);
        v->width[0]=.04f+.92f*unit(d[8]);v->width[1]=.04f+.92f*unit(d[9]);
        v->mix[0]=.62f*unit(d[14]);v->mix[1]=.62f*unit(d[15]);v->noise=.5f*unit(d[16]);
        v->cutoff=unit(d[17]);v->res=unit(d[18]);v->key_track=clip(d[19]*.5f,0,1)*(key-60)/90.f;
        v->filter_env=unit(d[40])*(d[41]?velocity:1);v->level=d[42]?velocity:1;
        v->poly=unit(d[32]);v->poly_b=unit(d[33]);v->drive=d[20]?.85f:1.32f;
        v->flags=(!!d[10])|((!!d[34])<<1)|((!!d[35])<<2)|((!!d[36])<<3);
        v->delta=(.1f+18.f*unit(d[21])*unit(d[21]))/SR;v->vibrato=d[27]?unit(d[22])*.09f:0;
        envelope(v->amp_adsr,d[44],d[46],d[48],d[51]?d[50]:3);
        envelope(v->filter_adsr,d[43],d[45],d[47],d[51]?d[49]:3);
    }
}
static float pcm_frame(NativeVoice *v,float bend,int gate) {
    float mix=0;
    for(int i=0;i<2;i++) {
        if(!v->layer_level[i]) continue;
        if(v->delay[i]>0) {v->delay[i]--;continue;}
        float x=0;
        float tuning=bend*pitch_ratio(&v->pitch_curve[i],gate,!(v->ring_pos&15));
        int source=v->source[i];double pos=v->read[i];
        if(v->external[i]) {x=native_pcm_read(v->external[i],&v->read[i],v->rate[i]*tuning);}
        else if(source==6 || source==0) {
            int k=(int)pos, len=v->length[i];
            if(k>=len-1) {
                if(source==0) continue;
                int loop=v->period[i]*180;pos=len-1-loop+fmod(pos-(len-1),loop);k=(int)pos;
            }
            const int16_t *pcm=relay_keys_pcm+v->offset[i];
            x=(pcm[k]+(pcm[k+1]-pcm[k])*(float)(pos-k))/32768.f;
            v->read[i]=pos+v->rate[i]*tuning;
        } else {
            float inc=clip(v->pitch[i]*tuning,.00001f,.45f);
            float ph=v->phase[i];v->phase[i]=tick(ph,inc);
            x=source==99?sinf(6.2831853f*ph):osc(ph,inc,source==93?.25f:source==94?.1f:.5f,source==91?1:source==98?4:2);
        }
        float filter=layer_step(&v->vdf[i],gate);
        if(!(v->ring_pos&15)) {
            float dial=clip(v->layer_base[i]+v->layer_depth[i]*filter,0,1);
            if(dial!=v->layer_dial[i]) {
                v->layer_cut[i]=1-expf(-6.2831853f*clip(90*exp2f(dial*7.7f),30,19000)/SR);
                v->layer_dial[i]=dial;
            }
        }
        v->layer_state[i]+=v->layer_cut[i]*(x-v->layer_state[i]);
        mix+=v->layer_state[i]*v->layer_level[i]*layer_step(&v->vda[i],gate);
    }
    v->ring_pos=(v->ring_pos+1)&511;return mix;
}
static float ob_wave(float phase,float increment,float width,float shape,int second) {
    /* The pulse comparator shares the rising saw core. Align the polarity
       at the reset edge so the fundamental survives a continuous shape sweep. */
    float saw=osc(phase,increment,width,1),pulse=-osc(phase,increment,width,2);
    if(!second) return saw+(pulse-saw)*shape;
    if(shape>.5f) return saw+(pulse-saw)*(2*shape-1);
    float tri=osc(phase,increment,width,4);
    return tri+(saw-tri)*2*shape;
}
static float delay_tap(const float *line,int write,float lag) {
    int n=(int)lag,a=(write-n)&511;
    return line[a]+(line[(a-1)&511]-line[a])*(lag-n);
}
float native_sample(NativeVoice *v,float bend,int gate,float *side,float *line) {
    if(v->type==PCM_KEYS) {
        float mid=pcm_frame(v,bend,gate || v->pcm_hold);
        *side=v->drum_pan*mid;return mid;
    }
    if(v->type==D50) return la_frame(v,bend,gate);
    float env=advance(&v->amp_env,&v->amp_stage,v->amp_adsr,gate);
    float fe=v->type==JUPITER?0:advance(&v->fenv,&v->filter_stage,v->filter_adsr,gate);
    v->lfo=tick(v->lfo,v->delta);
    float lfo=1-4*fabsf(v->lfo-.5f);
    v->age=fminf(1,v->age+v->fade);
    /* Free-running VCO pairs wander slightly relative to one another.
       DCO, digital and sampled voices keep their programmed tuning. */
    if(v->type==OB_SIX || v->type==PROPHET || v->type==JUPITER) {
        if(!v->ring_pos) v->drift_target=((int)(v->noise_state>>16)-32768)*(0.0015f/32768.f);
        v->drift+=.00036f*(v->drift_target-v->drift);
        bend*=1+v->drift;
    }
    float d=clip(v->pitch[0]*bend*(1+v->vibrato*lfo*((v->type==JUNO || v->type==JUNO60)?v->age:1)),.00001f,.45f);
    float x,p=v->phase[0],pole_mod=0,synced_phase=-1;
    if(v->type==JUNO || v->type==JUNO60) {
        float width=clip(v->width[0]+v->pwm*((v->flags&64)?-fe:lfo),.025f,.975f);
        /* The two DCO outputs share a reset. Opposite reset polarity used
           to cancel much of the fundamental with both switches enabled. */
        x=v->mix[0]*(osc(p,d,width,v->mask[0]&1)-osc(p,d,width,v->mask[0]&2));
        x+=v->sub*osc(v->phase[1],d*.5f,.5f,2);
        v->phase[1]=tick(v->phase[1],d*.5f);
    } else if(v->type==JUPITER) {
        float contour=v->blend[0]*advance(&v->pitch_env,&v->pitch_stage,v->pitch_coeff,gate);
        if(v->lfo_shape==0) lfo=sinf(6.2831853f*v->lfo);
        else if(v->lfo_shape==1) lfo=2*v->lfo-1;
        else if(v->lfo_shape==2) lfo=v->lfo<.5f?1:-1;
        else {
            if(v->lfo<v->delta || v->age<=v->fade) v->sub=(v->noise_state>>8)*(2.f/16777216)-1;
            lfo=v->sub;
        }
        lfo*=v->age;
        x=jupiter_oscillators(v,bend,lfo,contour,&d);
        fe=v->filter_select?env:contour;
        env*=1-v->amp_lfo*(.5f-.5f*lfo);
    } else if(v->type==JX8P || v->type==JP8000) {
        float pe=advance(&v->pitch_env,&v->pitch_stage,v->pitch_coeff,gate);
        if(v->lfo_shape==1) lfo=2*v->lfo-1;
        if(v->lfo_shape==2) lfo=v->lfo<.5f?1:-1;
        if(v->lfo_shape==3) {
            if(v->lfo<v->delta || v->age<=v->fade) v->sub=(v->noise_state>>8)*(2.f/16777216)-1;
            lfo=v->sub;
        }
        float mod=lfo*v->age;
        d=clip(d*(1+v->osc_lfo[0]*mod+v->osc_env[0]*pe),.00001f,.45f);
        float bstep=clip(v->pitch[1]*bend*(1+v->osc_lfo[1]*mod+v->osc_env[1]*pe),.00001f,.45f);
        float noise=(v->noise_state>>8)*(2.f/16777216)-1;
        int jp=v->type==JP8000,bmask=jp?(v->osc_kind[1]==0?2:v->osc_kind[1]==1?4:1):v->mask[1];
        float b=bmask?osc(v->phase[1],bstep,v->width[1],bmask):noise;
        if(jp) d=clip(d*(1+v->poly_b*b),.00001f,.45f);
        float a=jp?jp_source(v,p,d,b,noise,mod):v->mask[0]?osc(p,d,v->width[0],v->mask[0]):noise;
        if(!jp && v->mod_mode>=2) b*=a;
        if(jp && v->ring) b*=a;
        v->phase[1]=tick(v->phase[1],bstep);
        if(v->flags && p+d>=1) v->phase[1]=bstep*clip((p+d-1)/d,0,1);
        float gain_b=v->mix[1];
        if(!jp) {
            float mix_env=advance(&v->jx_mix_env,&v->jx_mix_stage,v->jx_mix_coeff,gate);
            gain_b=clip(gain_b+v->jx_mix_depth*mix_env,0,.65f);
        }
        x=v->mix[0]*a+gain_b*b;
        env*=1+.5f*v->amp_lfo*mod;
    } else {
        float bstep=clip(v->pitch[1]*bend*(1-1.6f*v->drift),.00001f,.45f);
        float b=v->type==OB_SIX?ob_wave(v->phase[1],bstep,v->width[1],v->blend[1],1):osc(v->phase[1],bstep,v->width[1],v->mask[1]);
        float mod=v->poly*fe+v->poly_b*b;
        if(v->flags&2) d=clip(d*(1+3.0f*mod),.00001f,.45f);
        float pw=clip(v->width[0]+(v->flags&4?.45f*mod:0),.02f,.98f);
        float a=v->type==OB_SIX?ob_wave(p,d,pw,v->blend[0],0):osc(p,d,pw,v->mask[0]);
        x=v->mix[0]*a+v->mix[1]*b;
        if(v->type==OB_SIX) {v->subphase=tick(v->subphase,d*.5f);x+=v->sub*osc(v->subphase,d*.5f,.5f,2);}
        pole_mod=v->flags&8?.4f*mod:0;
        v->phase[1]=tick(v->phase[1],bstep);
        if((v->flags&1) && v->phase[1]<bstep) synced_phase=d*(v->phase[1]/bstep);
    }
    v->phase[0]=synced_phase>=0?synced_phase:tick(p,d);v->noise_state=v->noise_state*1664525u+1013904223u;
    x+=v->noise*((v->noise_state>>8)*(2.f/16777216)-1);
    v->highpass+=v->highpass_rate*(x-v->highpass);x-=v->highpass;
    if(v->type==JUNO && v->bass_gain) {
        /* The 106's HPF position zero boosts the bottom; position one is flat. */
        v->bass_state+=.01236f*(x-v->bass_state);
        x+=v->bass_state;
    }
    if(v->type==PROPHET && v->drive>1) fe*=.64f+.36f*fe;
    float dial=clip(v->cutoff+.65f*v->filter_env*fe+v->key_track+.28f*v->filter_lfo*lfo+pole_mod,0,1);
    /* Smooth control changes. Recompute the exponential only at control rate. */
    if((v->ring_pos&15)==0) {
        v->filter_increment=32*exp2f(dial*8.9f)/SR;
        if(v->type==JUNO || v->type==JX8P) {
            float t=tanf(3.14159265f*v->filter_increment);
            v->filter_target=t/(1+t);
            if(!v->smooth_pole) v->smooth_pole=v->filter_target;
            v->filter_step=(v->filter_target-v->smooth_pole)/16;
        }
    }
    if(v->type==OB_SIX) {
        if(!(v->ring_pos&15)) {
            v->filter_g=tanf(3.14159265f*v->filter_increment);v->filter_q=1.5f-1.42f*v->res;
            v->jp_norm[0]=1/(1+v->filter_g*(v->filter_g+v->filter_q));
        }
        float g=v->filter_g,k=v->filter_q;
        float bp=(v->state[0]+g*(x-v->state[1]))*v->jp_norm[0];
        float lp=v->state[1]+g*bp,hp=x-k*bp-lp;
        v->state[0]=2*bp-v->state[0];v->state[1]=2*lp-v->state[1];
        float f=v->filter_mode,output=f<0?bp:f<.5f?lp+2*f*hp:hp+2*(1-f)*lp;
        v->ring_pos=(v->ring_pos+1)&511;
        return output*env*v->level;
    }
    float input;
    if(v->type==JP8000) {
        /* Use the actual low, band or high output at both stages. Subtracting
           a four-pole lowpass from dry produces only a first-order low cut. */
        if(!(v->ring_pos&15)) {
            v->filter_g=tanf(3.14159265f*v->filter_increment);
            v->filter_q=1.414214f-1.25f*v->res;
            v->jp_norm[0]=1/(1+v->filter_g*(v->filter_g+v->filter_q));
            v->jp_norm[1]=1/(1+v->filter_g*(v->filter_g+1.414214f));
        }
        input=x;
        for(int stage=0;stage<=v->slope;stage++) {
            float *state=v->state+2*stage;
            float k=stage?1.414214f:v->filter_q,g=v->filter_g;
            float bp=(state[0]+g*(input-state[1]))*v->jp_norm[stage];
            float lp=state[1]+g*bp,hp=input-k*bp-lp;
            state[0]=2*bp-state[0];state[1]=2*lp-state[1];
            input=v->filter_select==0?hp:v->filter_select==1?1.414214f*bp:lp;
        }
    } else if(v->type==JUPITER || v->type==JUNO60 || v->type==PROPHET) {
        /* Solve feedback through all four trapezoidal stages at this sample.
           The 12 dB switch takes the output after stage two. */
        if(!(v->ring_pos&15)) {
            float t=tanf(3.14159265f*v->filter_increment);
            v->filter_g=t/(1+t);
        }
        float g=v->filter_g,g2=g*g,k=3.82f*v->res;
        float mem=(1-g)*(v->state[3]+g*v->state[2]+g2*v->state[1]+g2*g*v->state[0]);
        if(v->type==PROPHET) {
            float color=v->drive;
            x=x*(1+.18f*color)/(1+.42f*color*fabsf(x));
            k=(color>1?3.92f:3.74f)*v->res;
            mem/=1+.26f*color*fabsf(mem);
        }
        float z=(x-k*mem)/(1+k*g2*g2),low2=0;
        for(int j=0;j<4;j++) {
            float dv=g*(z-v->state[j]);z=v->state[j]+dv;v->state[j]=z+dv;
            if(j==1) low2=z;
        }
        input=v->type==JUPITER && !v->slope?low2:z;
    } else {
        /* Account for feedback within the current sample. The previous
           one-sample delay could ring at Nyquist with open DCO filters. */
        float g=(v->smooth_pole+=v->filter_step),g2=g*g;
        float k=(v->type==JUNO?3.78f:3.58f)*v->res;
        float mem=(1-g)*(v->state[3]+g*v->state[2]+g2*v->state[1]+g2*g*v->state[0]);
        float drive=v->type==JUNO?.17f:.24f;
        input=(x-k*mem)/(1+k*g2*g2);
        input/=1+drive*fabsf(input);
        for(int j=0;j<4;j++) {
            float dv=g*(input-v->state[j]);input=v->state[j]+dv;v->state[j]=input+dv;
        }
    }
    if((v->type==PROPHET || v->type==JUNO || v->type==JUNO60) && v->res>.90f) {
        /* Self-oscillation is playable even with the oscillator mixer closed. */
        v->res_phase=tick(v->res_phase,v->filter_increment);
        input+=.22f*(v->res-.90f)*10*sinf(6.2831853f*v->res_phase);
    }
    float y=(1+1.6f*v->res)*input*env*v->level;
    if(v->type==JP8000) {
        v->bass_state+=.024f*(y-v->bass_state);v->treble_state+=.39f*(y-v->treble_state);
        y+=v->bass_gain*v->bass_state+v->treble_gain*(y-v->treble_state);
    }
    if((v->type==JUNO || v->type==JUNO60 || v->type==JX8P || v->type==JP8000) && v->chorus) {
        /* Band-limit the bucket-brigade path only. The dry attack reaches
           both outputs immediately while the delayed image keeps moving. */
        float wet_input=y;
        if(v->type!=JP8000) {
            v->chorus_lp+=.52f*(y-v->chorus_lp);
            wet_input=v->chorus_lp;
        }
        line[v->ring_pos]=wet_input;
        float m=1-4*fabsf(v->chorus_phase-.5f);
        v->chorus_phase=tick(v->chorus_phase,(v->chorus==1?.47f:.81f)/SR);
        float left=delay_tap(line,v->ring_pos,177+(v->chorus==1?59:82)*m),right=delay_tap(line,v->ring_pos,177-(v->chorus==1?59:82)*m);
        float wet=v->type==JP8000?.32f*v->chorus_level:.29f;
        y=(1-1.19f*wet)*y+wet*(left+right);*side=wet*(left-right);
    }
    v->ring_pos=(v->ring_pos+1)&511;
    return y;
}

int native_released(const NativeVoice *v) {
    if(v->type==D50) {
        for(int i=0;i<4;i++) if(v->partial[i].amp && v->partial[i].amp_eg.level>.0001f) return 0;
        return 1;
    }
    if(v->type==PCM_KEYS) {
        for(int i=0;i<2;i++) {
            const NativePCM *wave=v->external[i];
            if(wave && !wave->loop_end && v->read[i]>=wave->frames) continue;
            if(!wave && !v->source[i] && v->read[i]>=v->length[i]-1) continue;
            if(v->layer_level[i] && v->vda[i].level>.0001f) return 0;
        }
        return 1;
    }
    return v->amp_env<.0001f;
}
