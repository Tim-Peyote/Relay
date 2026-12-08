/* Programs are kept in panel or MIDI-implementation order. Pitch, envelope
   times and spread are prepared outside the inner oscillator loop. */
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
        v->osc_env[i]=.9f*unit(d[i?22:15])*((d[27]>>5)%2?1:-1);
        v->mix[i]=unit(d[28+i])*.65f;
    }
    v->mod_mode=d[18]>>5;v->flags=(v->mod_mode==1 || v->mod_mode==2);
    v->cutoff=unit(d[34]);v->res=unit(d[35]);v->filter_lfo=unit(d[36]);
    v->filter_env=unit(d[37])*((d[40]>>5)%2?1:-1);
    v->key_track=unit(d[38])*(key-60)/90.f;v->level=unit(d[41])*(1-(1-velocity)*(d[42]>>5)/3.f);
    v->highpass_rate=(d[33]>>5)*.014f;v->drive=1;
    v->chorus=d[43]>>5;v->lfo_shape=d[44]>>5;
    v->delta=(.08f+23.f*unit(d[46])*unit(d[46]))/SR;v->fade=1.f/(1+SR*.00012f*d[45]*d[45]);
    envelope(v->pitch_coeff,d[47],d[48],d[49],d[50]);
    int e=d[40]>=64?47:52;
    envelope(v->filter_adsr,d[e],d[e+1],d[e+2],d[e+3]);
    if(d[58]>=64) envelope(v->amp_adsr,0,0,127,7);
    else envelope(v->amp_adsr,d[52],d[53],d[54],d[55]);
}
static void prepare_jp(NativeVoice *v,const uint8_t *d,float hz,int key,int start,unsigned seed) {
    static const float spacing[7]={0,-.1100f,-.0629f,-.0195f,.0199f,.0622f,.1075f};
    float det=unit(d[31]);
    /* Close spacing over the first half of the travel for playable unison;
       the upper part of the range opens out to the full seven detunes. */
    float curve=det*(.055f+det*(.13f+.815f*det*det));
    for(int j=0;j<7;j++) {
        v->stack_spread[j]=1+spacing[j]*curve;
        if(start) { seed=1664525u*seed+1013904223u;v->stack_phase[j]=(seed>>8)/16777216.f; }
    }
    v->chorus=d[62]?1+(d[61]&1):0;v->chorus_level=unit(d[62]);
    v->bass_gain=exp2f(((int)d[59]-64)/64.f)-1;v->treble_gain=exp2f(((int)d[60]-64)/64.f)-1;
    v->stack_mix=unit(d[32]);v->feedback=unit(d[31]);v->osc_kind[0]=d[30];v->osc_kind[1]=d[33];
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
static float jp_source(NativeVoice *v,float p,float inc,float second,float noise) {
    switch(v->osc_kind[0]) {
    case 0: {
        float spread=0;
        for(int j=0;j<7;j++) {
            float step=clip(inc*v->stack_spread[j],.00001f,.45f);
            float x=osc(v->stack_phase[j],step,.5f,1);
            v->stack_phase[j]=tick(v->stack_phase[j],step);
            spread+=x*(j?v->stack_mix*.31f:1-.23f*v->stack_mix);
        }
        return spread;
    }
    case 1: {float t=p+v->feedback*.22f*sinf(12.56637f*p);return 1-4*fabsf(t-floorf(t)-.5f);}
    case 2: v->memory+=(.014f+.80f*v->feedback)*(noise-v->memory);return v->memory;
    case 3: {float x=sinf(6.2831853f*p+v->memory*v->feedback*4+second*v->stack_mix);v->memory=x;return x;}
    case 4: return osc(p,inc,v->width[0],2);
    case 5: return osc(p,inc,.5f,1);
    default:return osc(p,inc,.5f,4);
    }
}
static void prepare_jupiter(NativeVoice *v,const uint8_t *d,float hz,int key) {
    /* JP-08 panel export, continuous values are eight-bit. */
    float bal=d[21]/255.f;
    v->pitch[0]=hz/SR*exp2f(2-(int)(d[16]%5));
    v->pitch[1]=hz/SR*exp2f((((int)d[18]-128)*24.f/128+((int)d[19]-128)*.5f/128)/12.f)*(d[60]?.015625f:1);
    static const int wave1[]={4,1,2,2},wave2[]={4,1,2,0};
    v->mask[0]=wave1[d[17]&3];v->mask[1]=wave2[d[20]&3];
    v->width[0]=d[17]==3?.03f+.46f*d[14]/255:.5f;v->width[1]=.5f;
    v->mix[0]=.8f*(1-bal);v->mix[1]=.8f*bal;v->noise=v->mask[1]?0:v->mix[1];
    v->poly_b=d[15]/255.f;v->flags=(!!d[46])|(d[15]?2:0);
    v->cutoff=d[23]/255.f;v->res=d[24]/255.f;v->filter_env=d[25]/255.f*(d[51]?-1:1);
    v->filter_lfo=d[26]/255.f;v->key_track=d[27]/255.f*(key-60)/90;v->level=d[28]/255.f;
    v->highpass_rate=.09f*d[22]/255;v->slope=!!d[48];v->filter_select=2;v->drive=1;
    v->delta=(.08f+23.f*d[9]*d[9]/65025.f)/SR;v->vibrato=.10f*d[12]/255.f;
    int e=d[49]?33:29;
    envelope(v->filter_adsr,d[e]/2,d[e+1]/2,d[e+2]/2,d[e+3]/2);
    envelope(v->amp_adsr,d[33]/2,d[34]/2,d[35]/2,d[36]/2);
}
static void partial_envelope(PartialEnvelope *e,const uint8_t *times,const uint8_t *levels) {
    for(int s=0;s<5;s++) {
        float sec=.002f*exp2f(clip(times[s],0,100)*.128f);
        e->slope[s]=1-expf(-5.f/(SR*sec));e->target[s]=clip(levels[s]/100.f,0,1);
    }
}
static float partial_step(PartialEnvelope *e,int gate) {
    if(!gate) e->stage=4;
    int s=e->stage;float diff=e->target[s]-e->level;e->level+=e->slope[s]*diff;
    if(s<3 && fabsf(diff)<.003f) {e->level=e->target[s];e->stage++;}
    return e->level;
}
static void prepare_la(NativeVoice *v,const uint8_t *d,int key,float velocity) {
    static const float tracking[]={-1,-.5f,-.25f,0,.125f,.25f,.375f,.5f,.625f,.75f,.875f,1,1.25f,1.5f,2,1.01f,.99f};
    for(int i=0;i<4;i++) {
        const uint8_t *r=d+(i/2)*192+(i%2)*64,*common=d+(i/2)*192+128;
        v->structure[i/2]=common[10];float k=tracking[r[2]<17?r[2]:11];
        float shift=(int)d[406+i/2]-24+((int)d[408+i/2]-50)*.01f;
        float pitch=60+(key-60)*k+(int)r[0]-24+((int)r[1]-50)*.01f+shift;
        static const int pcm_mask[]={0,0,1,1,2,3,3};
        unsigned structure=common[10];
        v->partial[i].wave=(structure<7 && (pcm_mask[structure]&(1<<(i%2))))?native_pcm_source(BANK_D50,r[7]):NULL;
        const NativePCM *wave=v->partial[i].wave;
        if(wave) v->partial[i].rate=wave->rate/(float)SR*exp2f((pitch-wave->root-wave->fine)/12.f);
        v->partial[i].inc=440.f/SR*exp2f((pitch-69)/12.f);
        v->partial[i].saw=!!r[6];v->partial[i].pulse=.03f+.47f*clip(r[8]/100.f,0,1);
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
        v->partial[i].cut=clip(r[13]*.01f,0,1);
        v->partial[i].depth=clip(r[18]*.01f,0,1);
        v->partial[i].res=1.6f-1.48f*clip(r[14]/30.f,0,1);
        partial_envelope(&v->partial[i].filter_eg,r+22,r+27);
        partial_envelope(&v->partial[i].amp_eg,r+39,r+44);
    }
}
static float la_frame(NativeVoice *v,float bend,int gate) {
    float out=0;
    for(int t=0;t<2;t++) {
        float x[2]={0};
        for(int j=0;j<2;j++) {
            int i=t*2+j;if(!v->partial[i].amp) continue;
            float inc=clip(v->partial[i].inc*bend,.00001f,.45f);
            float wave=v->partial[i].wave?native_pcm_read(v->partial[i].wave,&v->partial[i].cursor,v->partial[i].rate*bend):osc(v->partial[i].phase,inc,v->partial[i].pulse,v->partial[i].saw?1:2);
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
