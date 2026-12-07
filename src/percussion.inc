/* Standalone percussion. Model zero takes the original voice path in engine.c.
   Time constants and noise-band coefficients are derived at note-on or on edit. */
static float drum_fall(float seconds) {return expf(-1.f/(SR*seconds));}
static void prepare_drum(Voice *v,DrumVoice spec,int tone,int onset) {
    PercussionState *d=&v->percussion;
    if(!onset && d->tone==tone && !memcmp(&d->spec,&spec,sizeof spec)) return;
    d->spec=spec;d->tone=tone;
    float time=spec.contour*.01f,color=spec.color*.01f,length=tone*.01f;
    float base,low,high,tail,sweep,body,tick;
    if(v->type==KICK) {
        base=49;tail=.021f+.36f*length*length;sweep=.003f+.073f*time*time;
        body=.011f+.076f*time;tick=.0012f+.007f*(1-color);
        low=350+1800*color;high=1900+11500*color;
    } else if(v->type==SNARE) {
        base=spec.model==3?425:183;
        tail=.016f+.225f*length*length;body=.006f+.135f*time*time;
        sweep=.005f+.028f*time;tick=.0024f+.004f*(1-color);
        low=210+2150*color*color;high=1650+13500*color;
        d->burst_spacing=(int)(SR*(.0075f+.009f*time));
        d->gate_frame=(int)(SR*(.045f+.27f*length));
    } else {
        base=spec.model==3?442:605;
        tail=.006f+(spec.model==3?.56f:.27f)*length*length;
        body=.012f+.34f*time*time;sweep=.004f+.06f*time;
        tick=.002f+.018f*(1-color);
        low=1300+6700*color*color;high=4700+13300*color;
    }
    int reference=instrument_key(v->type);
    float hz=base*exp2f((v->key-reference+(int)spec.tune-24)/12.f);
    d->base_inc=fminf(hz,v->type==HAT?1250.f:1500.f)/SR;
    d->hp=1-expf(-TAU*low/SR);d->lp=1-expf(-TAU*high/SR);
    d->sweep_fall=drum_fall(sweep);d->shell_fall=drum_fall(body);d->transient_fall=drum_fall(tick);
    v->release=1.f-drum_fall(tail);
    if(onset) {
        d->sweep=d->transient=d->shell=d->ramp=1;
        if(v->type==HAT) for(int j=0;j<5;j++) d->phase[j]=.5f+.5f*bipolar(&v->seed);
    }
}
static float drum_band(PercussionState *d,float x) {
    d->low+=d->hp*(x-d->low);
    d->band+=d->lp*(x-d->low-d->band);
    return d->band;
}
static float partial(PercussionState *d,int i,float inc) {
    float p=d->phase[i];
    d->phase[i]=p+inc-floorf(p+inc);
    return sine(p);
}
static float drum_kick(Voice *v,float p,float *inc) {
    PercussionState *d=&v->percussion;
    float force=v->velocity*(.35f+.65f*v->impact),shape=v->shape;
    float base=d->base_inc*v->bend;
    *inc=fminf(.42f,base*(1+(1.7f+4.4f*force)*shape*d->sweep));
    float core=sine(p),noise=drum_band(d,bipolar(&v->seed));
    float tick=d->transient*force*(.30f*noise+.21f*sine(3*p));
    float x;
    switch(d->spec.model) {
    case 1: x=1.48f*core+.28f*tick;break;
    case 2: x=1.26f*core+.29f*d->shell*sine(2*p)+1.55f*tick;break;
    case 3: x=.98f*core+d->shell*(.55f*partial(d,0,base*1.54f)+.29f*partial(d,1,base*2.39f))+.67f*tick;break;
    default: {
        float hot=(2.0f+3.1f*shape)*core+.7f*d->shell*sine(2*p);
        x=1.68f*hot/(1+fabsf(hot))+1.1f*tick;break;
    }}
    d->sweep*=d->sweep_fall;d->shell*=d->shell_fall;d->transient*=d->transient_fall;
    return x;
}
static float drum_snare(Voice *v,float p,float *inc) {
    PercussionState *d=&v->percussion;
    float base=d->base_inc*v->bend;
    *inc=fminf(.4f,base*(1+.28f*v->velocity*d->sweep));
    float wire=drum_band(d,bipolar(&v->seed));
    /* Low-force strokes couple more to the head and less to the wires. */
    d->wire_low+=.18f*(wire-d->wire_low);
    float brightness=.24f+1.05f*v->velocity*v->velocity;
    wire=d->wire_low+brightness*(wire-d->wire_low);
    float force=(.35f+.65f*v->velocity)*v->impact,shape=v->shape;
    float shell=(sine(p)+.52f*partial(d,0,base*1.587f))*d->shell;
    float x;
    switch(d->spec.model) {
    case 2:
        if(v->age==d->burst_spacing || v->age==2*d->burst_spacing) d->transient=1;
        x=wire*(.52f+.57f*shape+2.7f*force*d->transient)+.15f*shell;break;
    case 3:
        x=(.90f*shell+.41f*d->shell*partial(d,1,base*2.71f))*(.45f+.55f*force)
            +wire*(.10f+shape*.72f+force*d->transient);break;
    case 4:
        x=wire*(1-d->sweep)*(.92f+.88f*shape)+.24f*shell+.25f*wire*force*d->transient;break;
    default:
        if(d->spec.model==5 && v->age>=d->gate_frame) d->ramp*=.997f;
        x=d->ramp*(shell*(1.12f-.62f*shape)*(.48f+.52f*force)
            +wire*(.24f+1.50f*shape+.62f*force*d->transient));break;
    }
    d->shell*=d->shell_fall;d->sweep*=d->sweep_fall;d->transient*=d->transient_fall;
    return x;
}
static float drum_hat(Voice *v,float p,float *inc) {
    PercussionState *d=&v->percussion;
    float base=fminf(.029f,d->base_inc*v->bend);
    *inc=base;
    float noise=bipolar(&v->seed),shape=v->shape;
    float force=v->impact*(.32f+.68f*v->velocity),x;
    switch(d->spec.model) {
    case 1: {
        /* Cross-modulated, inharmonic oscillators excite a shared metal band. */
        float a=partial(d,0,base*1.447f),b=partial(d,1,base*2.619f);
        float c=partial(d,2,base*3.403f),e=partial(d,3,base*5.173f);
        float metal=sine(5*p+.44f*a+.31f*b)+.68f*c*e;
        x=(.29f+.61f*(1-shape))*noise+(.30f+shape)*metal*(.38f+.62f*d->shell);
        break;
    }
    case 2:
        x=noise*(.58f+.73f*d->shell)+shape*.57f*sine(9*p)*d->shell;break;
    case 3: {
        float bell=partial(d,0,base*2.76f)+.64f*partial(d,1,base*4.18f)
            +.44f*partial(d,2,base*6.79f)+.27f*partial(d,3,base*9.41f);
        x=bell*(.57f+.74f*shape)*(.29f+.71f*d->shell)+noise*(.15f+.48f*d->transient);break;
    }
    default:
        x=noise*(1-d->sweep)*(.85f+.39f*shape)+.14f*shape*sine(7*p)*d->shell;break;
    }
    x=drum_band(d,x+noise*force*d->transient*.58f);
    d->shell*=d->shell_fall;d->sweep*=d->sweep_fall;d->transient*=d->transient_fall;
    return 2.25f*x;
}
