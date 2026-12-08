/* Machine mode uses the recorded transient where the original voice has a
   noisy attack. Its resonator runs independently of the recording's pitch. */
static void start_machine(MachineVoice *m,int kit,int pad,int decay,float velocity) {
    *m=(MachineVoice){.kit=kit,.pad=pad,.body=1,.sweep=1};
    float length=.08f+.0035f*decay;
    if(kit==1) length*=.48f;
    if(pad==0 && kit==3) length*=1.70f;
    if(pad==6) length=.025f+.00036f*decay;
    m->fall=expf(-4.6f/(SR*length));
    m->pitch_fall=expf(-1.f/(SR*(kit==4?.028f:kit==3?.012f:.006f)));
    m->frequency=pad==0?(kit==1?66:kit==3?49:53):pad==1?(kit==4?184:161):pad==4?106:154;
    m->sweep=.48f+.52f*velocity;
}
static float machine_frame(MachineVoice *m,float pcm,float tune) {
    if(m->kit==2 || m->kit==5) {
        /* PCM clock and output bandwidth stay coupled when tuning down. */
        float dac=m->kit==2?roundf(pcm*127.f)/127.f:
            copysignf(linn_dac[bound((int)(fabsf(pcm)*4096),0,4096)],pcm);
        float pole=fminf(.95f,(m->kit==2?.70f:.54f)*tune);
        m->output_filter+=pole*(dac-m->output_filter);
        return m->output_filter;
    }
    int pad=m->pad;
    if(pad>=6 && m->kit==4) return pcm; /* sampled 909 metal voices */
    float out=pcm;
    if(pad==0 || pad==1 || pad==4 || pad==5) {
        float inc=m->frequency*tune/SR;
        m->phase+=inc*(1+(m->kit==4?3.7f:m->kit==3?1.8f:.85f)*m->sweep);
        m->phase-=floorf(m->phase);
        float shell=sine(m->phase);
        if(m->kit==1) {
            m->metal_phase[0]+=1.48f*inc;m->metal_phase[0]-=floorf(m->metal_phase[0]);
            shell=.76f*shell+.24f*sine(m->metal_phase[0])*m->sweep;
        }
        if(m->kit==4) shell+=.19f*sine(2*m->phase)*m->sweep;
        if(pad==1) out=.72f*pcm+.34f*m->body*shell;
        else out=(.24f+.46f*m->sweep)*pcm+.78f*m->body*shell;
    } else if(pad>=6) {
        static const float clocks[]={205.3f,369.6f,304.4f,522.7f,540.f,800.f};
        float metal=0;
        for(int i=0;i<6;i++) {
            float phase=m->metal_phase[i]+clocks[i]*(m->kit==1?1.27f:1)*tune/SR;
            m->metal_phase[i]=phase-floorf(phase);
            metal+=m->metal_phase[i]<.5f?1.f:-1.f;
        }
        m->metal_filter+=.45f*(metal-m->metal_filter);
        out=.64f*pcm+.16f*(metal-m->metal_filter)*m->body;
    }
    m->sweep*=m->pitch_fall;m->body*=m->fall;
    return out;
}
