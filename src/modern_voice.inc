/* Both engines share the importer's pitch-banded tables. Expensive transforms
   stay in vector_prepare; the audio thread interpolates frames and phases. */
static float modern_table(const Voice *v,int layer,float phase) {
    phase-=floorf(phase);
    float pos=phase*WTSIZE;
    int index=(int)pos;
    float f=pos-index;
    int i=index&(WTSIZE-1);
    const int16_t *a=v->wa[layer],*b=v->wb[layer];
    float left=a[i]+f*(a[i+1]-a[i]);
    float right=b[i]+f*(b[i+1]-b[i]);
    return (left+v->wtfrac[layer]*(right-left))*(1.f/32768);
}
static float prism_osc(const Voice *v,int layer,float phase,float inc,float mod) {
    int mode=v->layers.mode[layer];
    float depth=v->layer_detail[layer];
    if(mode==3) {
        /* Half-cycle translation flips the odd harmonics only. Blend the
           even and odd projections around a spectrally neutral centre. */
        float balance=2*depth-1;
        return modern_table(v,layer,phase)+balance*modern_table(v,layer,phase+.5f);
    }
    if(mode==1) phase+=.151f*depth*sine(phase);
    if(mode==2) phase+=.31f*depth*mod*fmaxf(0,1-7*inc);
    return modern_table(v,layer,phase);
}
static float alloy_osc(const Voice *v,int layer,float phase,float inc,float other) {
    float color=v->layer_color[layer],detail=v->layer_detail[layer];
    switch(v->layers.mode[layer]) {
    case 0:
        return analog_wave(phase,inc,.08f+.76f*detail,color);
    case 1: {
        /* Odd and even upper partials move independently. Attenuate each
           partial over its last octave before Nyquist. */
        float sum=sine(phase),norm=1;
        for(int h=2;h<=6;h++) {
            float reach=fminf(1,fmaxf(0,2-4.1f*inc*h));
            float weight=color*(h&1?1.12f-.94f*detail:.18f+1.38f*detail)*reach/h;
            sum+=weight*sine(phase*h);norm+=.44f*weight;
        }
        return sum/norm;
    }
    case 2: {
        int ratio=1+(int)(detail*6.99f);
        float room=fminf(1,fmaxf(0,1-inc*(ratio+1)*2.1f));
        return sine(phase+room*color*(.40f*sine(phase*ratio)+.12f*v->layer_cross*other));
    }
    default:
        return modern_table(v,layer,phase+.115f*detail*sine(phase));
    }
}
static float layer_unit(float value) {return fminf(1,fmaxf(0,value));}
static void layer_routes(const Voice *v,const Sound *s,float *out) {
    if(s->layers.tag!=LAYER_TAG) return;
    const MidiExpression *m=&expression[(v->uid/POLY)%TRACKS];
    for(int i=0;i<2;i++) {
        LayerRoute r=s->routes[i];float signal;
        switch(r.source) {
        case ROUTE_LFO:signal=sine(v->lfo);break;
        case ROUTE_ENV_A:signal=v->layer_rise[0]*v->layer_fall[0];break;
        case ROUTE_ENV_B:signal=v->layer_rise[1]*v->layer_fall[1];break;
        case ROUTE_VELOCITY:signal=v->velocity;break;
        case ROUTE_WHEEL:signal=m->wheel/127.f;break;
        case ROUTE_PRESSURE:signal=fmaxf(m->pressure,v->key_pressure)/127.f;break;
        default:continue;
        }
        if(r.target<MOD_TARGETS) out[r.target]+=signal*((int)r.amount-49)/49.f;
    }
}
static float modern_frame(Voice *v,float increment,float *side) {
    const Sound *s=&song.sound[v->program];
    int count=s->unison;
    if(!(v->age&31)) {
        float mods[MOD_TARGETS]={0};
        layer_routes(v,s,mods);
        v->layer_cross=layer_unit(v->layers.cross*.01f+mods[MOD_CROSS]);
        v->layer_detail[0]=layer_unit(s->warp*.01f+mods[MOD_DETAIL_A]);
        v->layer_detail[1]=layer_unit(v->layers.detail_b*.01f+mods[MOD_DETAIL_B]);
        v->layer_filter_goal=mods[MOD_FILTER]?exp2f(3*fminf(1,fmaxf(-1,mods[MOD_FILTER]))):1;
        if(!v->age) v->layer_filter=v->layer_filter_goal;
        v->layer_blend=layer_unit(s->blend*.01f+mods[MOD_BLEND]);
        v->position_offset+=.25f*(v->position_target-v->position_offset);
        for(int j=0;j<2;j++) {
            float contour=v->layer_fall[j]*v->layer_rise[j];
            float depth=((int)v->layers.motion[j]-50)*.02f;
            float lfo=sine(v->lfo+j*.25f)*s->lfo_depth*.0045f;
            float position=(j?v->shape:v->tone)+v->position_offset+mods[j]+depth*(.65f*contour+lfo);
            position=fmaxf(0,fminf(1,position));
            if(!v->age) v->layer_color[j]=position;
            v->layer_step[j]=(position-v->layer_color[j])/32;
            if(v->type==PRISM || v->layers.mode[j]==3)
                vector_tables(DECK,v->program,j,v->wt_band[j],s->osc[j].frames,position,
                              &v->wa[j],&v->wb[j],&v->wtfrac[j]);
        }
        v->lfo+=v->layer_lfo_step;v->lfo-=floorf(v->lfo);
    }
    float gain[2],blend=v->layer_blend;
    for(int j=0;j<2;j++) {
        v->layer_color[j]+=v->layer_step[j];
        v->layer_rise[j]+=v->layer_attack[j]*(1-v->layer_rise[j]);
        v->layer_fall[j]*=v->layer_decay[j];
        gain[j]=(j?blend:1-blend)*v->layer_rise[j]*(.48f+.52f*v->layer_fall[j]);
    }
    float mid=0,stereo=0;
    for(int u=0;u<count;u++) {
        float signal[2]={0};
        for(int j=1;j>=0;j--) {
            float phase=v->ph[j][u];
            float inc=fminf(.45f,increment*v->spread[u]*v->wt_ratio[j]);
            float mod=j?sine(phase*2):signal[1];
            signal[j]=v->type==PRISM?prism_osc(v,j,phase,inc,mod):alloy_osc(v,j,phase,inc,mod);
            phase+=inc;v->ph[j][u]=phase-floorf(phase);
        }
        float a=signal[0]*gain[0],b=signal[1]*gain[1];
        float ring=v->layer_cross*fminf(gain[0],gain[1]);
        float sum=a+b+ring*(1.6f*signal[0]*signal[1]-.5f*(signal[0]+signal[1]));
        mid+=sum;
        stereo+=sum*v->pan_weight[u];
        if(v->type==ALLOY) stereo+=.28f*(b-a);
    }
    static const float norm[]={1,1,.69f,.56f,.48f};
    v->stereo_width+=.015625f*(v->width_target-v->stereo_width);
    v->stereo_sample=v->stereo_width>.00001f && (count>1 || v->type==ALLOY);
    *side=stereo*norm[count]*v->stereo_width;
    float sub=sine(v->subphase)*s->sub*.006f;
    v->subphase+=increment*.5f;v->subphase-=floorf(v->subphase);
    return norm[count]*mid+sub;
}
