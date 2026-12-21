/* Programs are kept in panel or MIDI-implementation order. Pitch, envelope
   times and spread are prepared outside the inner oscillator loop. */
static void jx_contour(float *coeff,const uint8_t *d,int mode) {
    const uint8_t *e=d+(mode>=64?47:52);
    envelope(coeff,e[0],e[1],e[2],e[3]);
}
static void prepare_jx(NativeVoice *v,const uint8_t *d,float hz,int key,float velocity) {
    for(int i=0;i<2;i++) {
        int base=i?16:11;
        float semis=(int)(d[base]>>5)*12-12 + ((int)d[i?19:13]-64)*12.f/64;
        if(i) semis+=((int)d[20]-64)/128.f;
        v->pitch[i]=hz/SR*exp2f(semis/12);
        v->osc_kind[i]=d[base+1]>>5;
        v->width[i]=v->osc_kind[i]==2?.25f:.5f;
        v->mask[i]=v->osc_kind[i]==1?1:v->osc_kind[i]?2:0;
        v->osc_lfo[i]=.08f*unit(d[i?21:14]);
        float dynamics=1-(1-velocity)*(d[26]>>5)/3.f;
        v->osc_env[i]=.9f*unit(d[i?22:15])*dynamics*((d[27]&32)?1:-1);
        v->mix[i]=unit(d[28+i])*.65f;
    }
    v->mod_mode=d[18]>>5;v->flags=(v->mod_mode==1 || v->mod_mode==2);
    v->cutoff=unit(d[34]);v->res=unit(d[35]);v->filter_lfo=unit(d[36]);
    v->filter_env=unit(d[37])*(1-(1-velocity)*(d[39]>>5)/3.f)*((d[40]&32)?1:-1);
    v->jx_mix_depth=.65f*unit(d[30])*(1-(1-velocity)*(d[31]>>5)/3.f)*((d[32]&32)?1:-1);
    v->key_track=unit(d[38])*(key-60)/90.f;v->level=unit(d[41])*(1-(1-velocity)*(d[42]>>5)/3.f);
    v->highpass_rate=(d[33]>>5)*.014f;v->drive=1;
    v->chorus=d[43]<32?0:d[43]<64?1:2;
    v->lfo_shape=d[44]<32?3:d[44]<64?2:0;
    v->delta=(.08f+23.f*unit(d[46])*unit(d[46]))/SR;v->fade=1.f/(1+SR*.00012f*d[45]*d[45]);
    jx_contour(v->pitch_coeff,d,d[27]);
    jx_contour(v->filter_adsr,d,d[40]);
    jx_contour(v->jx_mix_coeff,d,d[32]);
    if(d[58]<64) envelope(v->amp_adsr,0,0,127,7);
    else jx_contour(v->amp_adsr,d,0);
}
/* Fit to the 7-bit detune dial measured in Adam Szabó's How to Emulate
   the Super Saw. Evaluate once at voice setup in double precision because
   the high-order terms cancel near the top of the control. */
static float jp_detune(int setting) {
    static const double coeff[]={10028.7312891634,-50818.8652045924,
        111363.4808729368,-138150.6761080548,106649.6679158292,
        -53046.9642751875,17019.9518580080,-3425.0836591318,
        404.2703938388,-24.1878824391,.6717417634,.0030115596};
    double x=unit(setting),value=coeff[0];
    for(unsigned i=1;i<sizeof coeff/sizeof *coeff;i++) value=value*x+coeff[i];
    return clip(value,0,1);
}
static void prepare_jp(NativeVoice *v,const uint8_t *d,float hz,int key,int start,unsigned seed) {
    static const float spacing[7]={0,-.1100f,-.0629f,-.0195f,.0199f,.0622f,.1075f};
    float curve=jp_detune(d[31]);
    for(int j=0;j<7;j++) {
        v->stack_spread[j]=1+spacing[j]*curve;
        if(start) { seed=1664525u*seed+1013904223u;v->stack_phase[j]=(seed>>8)/16777216.f; }
    }
    v->chorus=d[62]?1+(d[61]&1):0;v->chorus_level=unit(d[62]);
    v->bass_gain=exp2f(((int)d[59]-64)/64.f)-1;v->treble_gain=exp2f(((int)d[60]-64)/64.f)-1;
    /* OSC1 noise has its own resonant filter before the common VCF. */
    v->noise_g=tanf(3.14159265f*55.f*exp2f(8.f*unit(d[31]))/SR);
    v->noise_k=1.6f-1.42f*unit(d[32]);
    v->noise_norm=1.f/(1.f+v->noise_g*(v->noise_g+v->noise_k));
    v->stack_mix=unit(d[32]);v->feedback=unit(d[31]);v->osc_kind[0]=d[30];v->osc_kind[1]=d[33];
    /* Center level falls linearly; the six outside voices rise faster in the
       first half of the JP mix control (Szabo, Super Saw measurements). */
    v->stack_center=.99785f-.55366f*v->stack_mix;
    v->stack_sides=.044372f+v->stack_mix*(1.2841f-.73764f*v->stack_mix);
    v->pitch[0]=hz/SR*exp2f(((int)d[73]-2));
    v->pitch[1]=v->pitch[0]*exp2f((((int)d[35]-25)+((int)d[36]-50)*.01f)/12.f);
    v->width[0]=clip(.03f+.94f*unit(d[31]),.03f,.97f);v->width[1]=.03f+.94f*unit(d[37]);
    v->mix[0]=1-unit(d[23]);v->mix[1]=unit(d[23]);v->ring=!!d[21];v->poly_b=unit(d[22]);v->flags=!!d[34];
    v->filter_select=d[39];v->slope=!!d[40];v->cutoff=unit(d[41]);v->res=unit(d[42]);
    v->key_track=unit(d[43])*(key-60)/90.f;v->filter_lfo=((int)d[44]-64)/64.f;
    v->filter_env=((int)d[46]-64)/64.f;v->level=unit(d[51]);v->drive=1;
    v->lfo_shape=d[16];v->delta=(.08f+23.f*unit(d[17])*unit(d[17]))/SR;
    v->fade=1.f/(1+SR*.00012f*d[18]*d[18]);v->amp_lfo=((int)d[52]-64)/64.f;
    for(int i=0;i<2;i++) {
        int dest=d[24]==0 || (i==1 && d[24]==1);
        v->osc_lfo[i]=dest*((int)d[25]-64)/640.f;v->osc_env[i]=dest*((int)d[27]-64)/64.f;
    }
    envelope(v->pitch_coeff,d[28],d[29],0,5);
    envelope(v->filter_adsr,d[47],d[48],d[49],d[50]);envelope(v->amp_adsr,d[54],d[55],d[56],d[57]);
}
static float jp_source(NativeVoice *v,float p,float inc,float second,float noise,float lfo) {
    switch(v->osc_kind[0]) {
    case 0: {
        float spread=0;
        for(int j=0;j<7;j++) {
            float step=clip(inc*v->stack_spread[j],.00001f,.45f);
            float x=osc(v->stack_phase[j],step,.5f,1);
            v->stack_phase[j]=tick(v->stack_phase[j],step);
            spread+=x*(j?v->stack_sides:v->stack_center);
        }
        /* Only OSC1 Super Saw has this key-tracked high-pass. Pitch bends
           and the oscillator envelope move the corner with the stack. */
        if(!(v->ring_pos&15)) {
            float t=tanf(3.14159265f*clip(inc,.00001f,.45f));
            v->stack_hp=t/(1+t);
        }
        float dv=v->stack_hp*(spread-v->stack_low);
        float high=spread-(v->stack_low+dv);
        v->stack_low+=2*dv;
        return high;
    }
    case 1: {
        float depth=clip(v->feedback+.5f*v->stack_mix*lfo,0,1);
        float t=p+depth*.22f*sinf(12.56637f*p);return 1-4*fabsf(t-floorf(t)-.5f);
    }
    case 2: {
        float bp=(v->noise_bp+v->noise_g*(noise-v->noise_lp))*v->noise_norm;
        float lp=v->noise_lp+v->noise_g*bp;
        v->noise_bp=2*bp-v->noise_bp;v->noise_lp=2*lp-v->noise_lp;
        return lp;
    }
    case 3: {float x=sinf(6.2831853f*p+v->memory*v->feedback*4+second*v->stack_mix);v->memory=x;return x;}
    case 4: return osc(p,inc,clip(v->width[0]+.46f*v->stack_mix*lfo,.025f,.975f),2);
    case 5: return osc(p,inc,.5f,1);
    default:return osc(p,inc,.5f,4);
    }
}
/* Each Jupiter contour has its own time range. The attack aims above
   unity as in advance(), so convert the panel time to that crossing. */
static void panel_envelope(float *eg,int a,int d,int s,int r,float scale,
                           float attack_range,float release_range,float key_time) {
    float ta=.001f*exp2f(attack_range*a*scale)*key_time;
    float td=.001f*exp2f(release_range*d*scale)*key_time;
    float tr=.001f*exp2f(release_range*r*scale)*key_time;
    eg[0]=1-expf(-2.397895f/(SR*ta));eg[1]=1-expf(-4.60517f/(SR*td));
    eg[2]=s*scale;eg[3]=1-expf(-4.60517f/(SR*tr));
}
static void jupiter_envelope(float *eg,const uint8_t *d,float key_time) {
    panel_envelope(eg,d[0],d[1],d[2],d[3],1.f/255,12.28771f,13.28771f,key_time);
}
static void prepare_jupiter(NativeVoice *v,const uint8_t *d,float hz,int key) {
    float bal=d[21]/255.f;
    v->pitch[0]=hz/SR*exp2f(2-(int)(d[16]%5));
    /* VCO-2 range is a continuous panel pot with a chromatic quantizer. */
    float semitones=roundf(36.f*d[18]/255.f)-12;
    v->pitch[1]=hz/SR*exp2f((semitones+((int)d[19]-128)/254.f)/12.f)*(d[60]?.015625f:1);
    v->osc_kind[0]=d[17]&3;v->osc_kind[1]=d[20]&3;
    v->mix[0]=.8f*(1-bal);v->mix[1]=.8f*bal;
    v->poly_b=d[15]/255.f;v->flags=!!d[46];v->mod_mode=d[44]&3;
    v->pwm=d[14]/255.f;v->filter_mode=d[45]&3;
    /* The cassette converter stores the physical minimum of the two pots
       (0D/0E). Panel CSV files already use zero for that position. */
    int cassette=!!(d[64+25] || d[64+26] || d[64+27]);
    int lfo_min=cassette?13:0,env_min=cassette?14:0;
    v->osc_lfo[0]=1.75f*clip((d[12]-lfo_min)/(float)(255-lfo_min),0,1);
    v->osc_env[0]=3.f*clip((d[13]-env_min)/(float)(255-env_min),0,1);
    v->cutoff=d[23]/255.f;v->res=d[24]/255.f;v->filter_env=d[25]/255.f;
    v->filter_lfo=d[26]/255.f;v->key_track=1.2f*d[27]/255.f*(key-60)/(12*8.9f);
    v->level=d[28]/255.f;v->amp_lfo=.15f*(d[50]&3);v->slope=!!d[48];
    v->highpass_rate=d[22]?1-expf(-6.2831853f*22.f*exp2f(8.f*d[22]/255.f)/SR):0;
    v->lfo_shape=d[11]&3;v->delta=.05f*exp2f(9.64386f*d[9]/255.f)/SR;
    v->fade=1.f/(1+4.f*SR*d[10]*d[10]/65025.f);
    v->blend[0]=d[51]?-1:1;v->filter_select=!!d[49];
    float key_time=exp2f((60-key)/36.f);
    jupiter_envelope(v->pitch_coeff,d+29,d[53]?key_time:1);
    jupiter_envelope(v->amp_adsr,d+33,d[52]?key_time:1);
}
static float jupiter_oscillators(NativeVoice *v,float bend,float lfo,float contour,float *step) {
    if(!(v->ring_pos&15)) {
        float mod=v->osc_lfo[0]*lfo+v->osc_env[0]*contour;
        v->jupiter_mod=exp2f(clip(mod,-6,6));
    }
    float d1=clip(v->pitch[0]*bend*((v->mod_mode&2)?v->jupiter_mod:1),.00001f,.45f);
    float d2=clip(v->pitch[1]*bend*(1-1.6f*v->drift)*((v->mod_mode&1)?v->jupiter_mod:1),.00001f,.45f);
    float width=clip(.5f-.47f*v->pwm*(v->filter_mode==1?contour:v->filter_mode==3?lfo:1),.025f,.975f);
    float p1=v->phase[0],p2=v->phase[1];
    float b=v->osc_kind[1]==0?sinf(6.2831853f*p2):v->osc_kind[1]==3?
        (v->noise_state>>8)*(2.f/16777216)-1:osc(p2,d2,width,v->osc_kind[1]==1?1:2);
    d1=clip(d1*(1+4*v->poly_b*b),.00001f,.45f);
    float a=osc(p1,d1,v->osc_kind[0]==2?width:.5f,v->osc_kind[0]==0?4:v->osc_kind[0]==1?1:2);
    v->phase[1]=tick(p2,d2);
    if(v->flags && p1+d1>=1) v->phase[1]=d2*clip((p1+d1-1)/d1,0,1);
    *step=d1;
    return v->mix[0]*a+v->mix[1]*b;
}
static void partial_envelope(PartialEnvelope *e,const uint8_t *times,const uint8_t *levels,float time_scale) {
    for(int s=0;s<5;s++) {
        float sec=.002f*time_scale*exp2f(clip(times[s],0,100)*.128f);
        e->slope[s]=1-expf(-5.f/(SR*sec));e->target[s]=s==4?(levels[s]!=0):clip(levels[s]/100.f,0,1);
    }
}
static float partial_step(PartialEnvelope *e,int gate) {
    if(!gate) e->stage=4;
    int s=e->stage;float diff=e->target[s]-e->level;e->level+=e->slope[s]*diff;
    if(s<3 && fabsf(diff)<.003f) {e->level=e->target[s];e->stage++;}
    return e->level;
}
static void prepare_la(NativeVoice *v,const uint8_t *d,int key,float velocity,int onset) {
    static const float tracking[]={-1,-.5f,-.25f,0,.125f,.25f,.375f,.5f,.625f,.75f,.875f,1,1.25f,1.5f,2,1+1.f/1200,1+5.f/1200};
    for(int i=0;i<4;i++) {
        const uint8_t *r=d+(i/2)*192+(i%2)*64,*common=d+(i/2)*192+128;
        if(!(i&1)) {
            float range=1+clip(common[11],0,2)*.5f*velocity;
            float time_scale=exp2f((60-key)*clip(common[12],0,4)/96.f);
            float seconds[4],levels[4];
            for(int j=0;j<4;j++) {
                seconds[j]=.002f*exp2f(.256f*clip(common[13+j],0,50))*time_scale;
                levels[j]=((int)common[18+j]-50)*range/50.f;
            }
            set_pitch_curve(&v->pitch_curve[i/2],((int)common[17]-50)*range/50.f,levels,seconds,onset);
        }
        v->partial[i].pitch_mode=r[4];
        v->structure[i/2]=common[10];float k=tracking[r[2]<17?r[2]:11];
        float shift=(int)d[406+i/2]-24+((int)d[408+i/2]-50)*.01f;
        float pitch=60+(key-60)*k+(int)r[0]-24+((int)r[1]-50)*.01f+shift;
        static const int pcm_mask[]={0,0,1,1,2,3,3};
        unsigned structure=common[10];
        v->partial[i].wave=(structure<7 && (pcm_mask[structure]&(1<<(i%2))))?native_pcm_source(BANK_D50,r[7]):NULL;
        const NativePCM *wave=v->partial[i].wave;
        if(wave) v->partial[i].rate=wave->rate/(float)SR*exp2f((pitch-wave->root-wave->fine)/12.f);
        v->partial[i].inc=440.f/SR*exp2f((pitch-69)/12.f);
        v->partial[i].saw=!!r[6];float width=r[8]*.01f+((int)r[9]-7)*(.055f*(velocity-.5f));
        v->partial[i].pulse=clip(width,.02f,.98f);
        float balance=common[47]/100.f;
        float amp=.65f*(common[46]&(1<<(i&1))?1:0)*clip(r[35]/100.f,0,1);
        int mode=d[402];
        if((mode==0 || mode==4) && i>=2) amp=0;
        if((mode==2 || mode==6 || mode==7) && (key<36+d[403])!=(i>=2)) amp=0;
        if(mode==1 || mode==5) {
            float upper=clip(d[417]*.01f,0,1);
            amp*=i<2?fminf(1,2*upper):fminf(1,2*(1-upper));
        }
        amp*=clip(d[416]*.01f,0,1);
        v->partial[i].amp=amp*(i%2?balance:1-balance)*clip(1+(velocity-1)*((int)r[36]-50)/50.f,0,2);
        float octaves=(key-60)/12.f;
        float follow=tracking[r[15]<=14?r[15]:3];
        v->partial[i].cut=r[13]*.01f+follow*octaves/8.7f;
        v->partial[i].depth=clip(r[18]*.01f,0,1)*(1-(1-velocity)*clip(r[19]*.01f,0,1));
        v->partial[i].res=1.6f-1.48f*clip(r[14]/30.f,0,1);
        partial_envelope(&v->partial[i].filter_eg,r+22,r+27,exp2f(-octaves*clip(r[21],0,4)*.125f));
        float amp_time=exp2f(-octaves*clip(r[50],0,4)*.125f);
        partial_envelope(&v->partial[i].amp_eg,r+39,r+44,amp_time);
        if(r[49]) {
            float attack=.002f*amp_time*exp2f(.128f*clip(r[39],0,100)+(.5f-velocity)*clip(r[49],0,4));
            v->partial[i].amp_eg.slope[0]=-expm1f(-5.f/(SR*attack));
        }
    }
}
static float la_frame(NativeVoice *v,float bend,int gate) {
    float out=0;
    for(int t=0;t<2;t++) {
        float x[2]={0};
        float tuning=pitch_ratio(&v->pitch_curve[t],gate,!(v->ring_pos&15));
        for(int j=0;j<2;j++) {
            int i=t*2+j;if(!v->partial[i].amp) continue;
            float mod=bend;
            if(v->partial[i].pitch_mode==1) mod*=tuning;
            else if(v->partial[i].pitch_mode==2) mod/=tuning;
            float inc=clip(v->partial[i].inc*mod,.00001f,.45f);
            float wave;
            if(v->partial[i].wave) wave=native_pcm_read(v->partial[i].wave,&v->partial[i].cursor,v->partial[i].rate*mod);
            else {
                float phase=v->partial[i].phase,width=v->partial[i].pulse;
                if(v->partial[i].saw) {
                    /* Two ramp resets one pulse-width apart. At 50 percent
                       the fundamental cancels and the partial sounds an octave up. */
                    float shifted=phase-width;if(shifted<0) shifted+=1;
                    wave=.72f*(osc(phase,inc,.5f,1)+osc(shifted,inc,.5f,1));
                } else wave=osc(phase,inc,width,2);
            }
            v->partial[i].phase=tick(v->partial[i].phase,inc);
            if(!v->partial[i].wave) {
                float fe=partial_step(&v->partial[i].filter_eg,gate);
                if(!(v->ring_pos&15)) {
                    float dial=clip(v->partial[i].cut+.74f*v->partial[i].depth*fe,0,1);
                    v->partial[i].filter_g=tanf(3.14159265f*36.f/SR*exp2f(8.7f*dial));
                }
                float g=v->partial[i].filter_g,q=v->partial[i].res;
                float b=(v->partial[i].band+g*(wave-v->partial[i].filter))/(1+g*(g+q));
                wave=v->partial[i].filter+g*b;
                v->partial[i].filter=2*wave-v->partial[i].filter;v->partial[i].band=2*b-v->partial[i].band;
            }
            float amp=partial_step(&v->partial[i].amp_eg,gate);
            x[j]=wave*v->partial[i].amp*amp;
        }
        int s=v->structure[t];
        out+=x[0]+((s==1 || s==3 || s==4 || s==6)?3*x[0]*x[1]:x[1]);
    }
    v->ring_pos=(v->ring_pos+1)&511;return out;
}
