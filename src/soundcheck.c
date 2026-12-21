#include "studio.h"
#include "sample_filter.h"
#include "native_voice.h"
#include "native_instruments.h"
#include "library.h"
#include "dynamics.h"
#include "factory_cues.h"
#include "user_presets.h"
#include <unistd.h>
#include <time.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void rack0_reset_mix(void);
void rack0_prepare_mix(void);
void rack0_mix_tracks(float *lanes, float *left, float *right);
static float source[SR], dry[SR], wet[SR], block[1024];
static const int drum_notes[] = {36,38,39,37,41,45,42,46,49};

static float drive_signal(int frame) {
    int beat = frame % 4200;
    return frame < 15000 ? .83f * expf(-beat / 530.f) *
           (sinf(frame * .063f) + .24f*sinf(frame*.677f)) : 0;
}
static void fx_render(float *out) {
    rack0_reset_mix();
    rack0_prepare_mix();
    for (int i = 0; i < SR; i++) {
        float lanes[TRACKS] = {drive_signal(i)}, l, r;
        rack0_mix_tracks(lanes,&l,&r);
        out[i] = (l+r)*.5f;
    }
}
static int differs(const float *a, const float *b, int n) {
    double signal = 0, delta = 0;
    for (int i = 0; i < n; i++) {
        if (!isfinite(b[i]) || fabsf(b[i]) > 1.001f) return 0;
        signal += b[i]*b[i];
        delta += (b[i]-a[i])*(b[i]-a[i]);
    }
    return signal > .001 && delta > .00001;
}
static double eq_probe(int freq,int gain,int q) {
    song.rack[0][0].device.type=EQ_DEVICE;
    for(int i=0;i<4;i++) song.rack[0][0].eq[i]=(Band){50,18,50};
    song.rack[0][0].eq[0]=(Band){freq,gain,q};
    rack0_reset_mix();rack0_prepare_mix();
    double energy=0,angle=6.283185307179586*30*pow(600.,freq*.01)/SR;
    for(int i=0;i<SR;i++) {
        float lanes[TRACKS]={.025f*sinf(i*angle)},l,r;
        rack0_mix_tracks(lanes,&l,&r);
        if(i>=SR/2) energy+=l*l+r*r;
    }
    return energy;
}
static int eq_response_checks(void) {
    blank(&song);
    memset(song.returns,0,sizeof song.returns);
    song.track[0].level=100;
    const Band cases[]={{0,0,0},{24,30,60},{55,6,100},{100,36,80}};
    double worst=0;
    for(unsigned i=0;i<sizeof cases/sizeof *cases;i++) {
        Band b=cases[i];
        double dry_energy=eq_probe(b.freq,18,b.q);
        double wet_energy=eq_probe(b.freq,b.gain,b.q);
        double measured=10*log10(wet_energy/dry_energy);
        if(!isfinite(measured)) return 0;
        worst=fmax(worst,fabs(measured-(b.gain-18)));
    }
    /* Setting a ringing band flat leaves its stored correction to decay. */
    song.rack[0][0].eq[0]=(Band){55,36,70};
    rack0_reset_mix();rack0_prepare_mix();
    float lanes[TRACKS]={.25f},l,r;
    rack0_mix_tracks(lanes,&l,&r);
    song.rack[0][0].eq[0].gain=18;
    rack0_prepare_mix();
    memset(lanes,0,sizeof lanes);rack0_mix_tracks(lanes,&l,&r);
    if(fabsf(l)+fabsf(r)<.00001f || worst>.10) return 0;
    printf("PASS EQ centre gain at four frequencies from 30 Hz to 18 kHz, maximum error %.4f dB, ringing band survives a live edit.\n",worst);
    return 1;
}
/* Probe the real insert, return and post-performance paths at 48 kHz. */
void rack0_mix_reduction(Meter *meter);
static void steady_mix(float first,float last,int frames,float *l,float *r) {
    for(int i=0;i<frames;i++) {
        float lanes[TRACKS]={0};lanes[0]=first;lanes[TRACKS-1]=last;
        rack0_mix_tracks(lanes,l,r);
    }
}
static void prepare_probe(void) {
    rack0_reset_mix();rack0_prepare_mix();
    float l,r;steady_mix(0,0,2048,&l,&r);
}
void rack0_mix_sources(float *,float *,unsigned,int,float *,int,float *,double,int);
static void curve_probe(float *out,int frames,double beat,int onset) {
    float lanes[TRACKS*MIX_FRAMES]={0},lr[MIX_FRAMES*2];
    for(int i=0;i<frames;i++) {lanes[i]=.25f;lanes[MIX_FRAMES+i]=onset?.7f:0;}
    rack0_mix_sources(lanes,NULL,0,MIX_FRAMES,lr,frames,NULL,beat,1);
    for(int i=0;i<frames;i++) out[i]=lr[2*i];
}
/* Keep the transport phase explicit when probing a clocked insert. */
static void shaper_frame_block(float *lr,int n,float sample,double beat) {
    float lanes[TRACKS*MIX_FRAMES]={0};
    for(int k=0;k<n;k++) lanes[k]=sample;
    rack0_mix_sources(lanes,NULL,0,MIX_FRAMES,lr,n,NULL,beat,1);
}
static int creative_checks(void) {
#define VERIFY_FX(p) do {if(!(p)){fprintf(stderr,"Creative FX failed at %d: %s\n",__LINE__,#p);return 0;}}while(0)
    blank(&song);memset(song.returns,0,sizeof song.returns);
    song.track[0].pan=0;song.track[0].level=100;song.track[1].level=0;
    FxSlot *rack=&song.rack[0][0];CreativeFx *f=&song.rack_creative[0][0];
    rack->device=(Insert){DEESS_DEVICE,0,100};f->frequency=50;f->threshold=20;f->range=24;
    float db[2];
    for(int tone=0;tone<2;tone++) {
        prepare_probe();double sum=0,ref=0;
        for(int i=0;i<12000;i++) {
            float x=.4f*sinf(6.2831853f*i*(tone?5000:200)/SR),l,r;
            float lanes[TRACKS]={x};rack0_mix_tracks(lanes,&l,&r);
            if(i>=6000) {sum+=l*l;ref+=x*x*.704f*.704f;}
        }
        db[tone]=10*log10(sum/ref);
    }
    VERIFY_FX(db[0]>-.4f && db[1]<-11.f && db[1]>-13.f);
    rack->device.type=PITCH_DEVICE;f->window=25;
    int crosses[2];
    for(int j=0;j<2;j++) {
        f->pitch=j?36:12;prepare_probe();float previous=0;int count=0;
        for(int i=0;i<SR;i++) {
            float lanes[TRACKS]={.25f*sinf(i*.06544984695f)},l,r;rack0_mix_tracks(lanes,&l,&r);
            if(i>=SR/2 && previous<=0 && l>0) count++;previous=l;
        }
        crosses[j]=count;VERIFY_FX(abs(count-(j?500:125))<=1);
    }
    rack->device.type=SHAPER_DEVICE;f->division=3;f->depth=100;
    for(int i=0;i<8;i++) f->points[i]=i%2?100:0;
    prepare_probe();float out[128];curve_probe(out,128,0,0);VERIFY_FX(fabsf(out[0])<.00001f);
    curve_probe(out,128,.125,0);VERIFY_FX(out[0]>.17f);
    f->trigger=1;song.rack_dynamics[0][0].key=2;prepare_probe();
    curve_probe(out,128,0,0);VERIFY_FX(out[127]>.17f);
    curve_probe(out,128,0,1);VERIFY_FX(out[10]<.01f);
    f->trigger=0;song.rack_dynamics[0][0].key=0;
    float lr[2*MIX_FRAMES];
    memset(f->points,100,sizeof f->points);
    f->target=CURVE_VOLUME;prepare_probe();
    shaper_frame_block(lr,128,.25f,0);float unity=lr[254]*4;
    f->target=CURVE_PAN;song.track[0].pan=50;prepare_probe();
    shaper_frame_block(lr,128,.5f,.5);
    VERIFY_FX(fabsf(lr[254])<.001f && lr[255]>.3f*unity);
    memset(f->points,0,sizeof f->points);
    shaper_frame_block(lr,128,.5f,.5);
    VERIFY_FX(lr[254]>.3f*unity && fabsf(lr[255])<.001f);
    song.track[0].pan=0;
    f->target=CURVE_HIGHPASS;memset(f->points,100,sizeof f->points);prepare_probe();
    shaper_frame_block(lr,128,.25f,.5);VERIFY_FX(fabsf(lr[254])<.001f);
    f->target=CURVE_DRIVE;prepare_probe();
    shaper_frame_block(lr,128,.25f,.5);VERIFY_FX(lr[254]>.65f*unity);
    f->target=CURVE_CRUSH;prepare_probe();
    shaper_frame_block(lr,128,.08f,.5);VERIFY_FX(fabsf(lr[254]-.125f*unity)<.002f);
    f->target=CURVE_REPEAT;memset(f->points,0,sizeof f->points);prepare_probe();
    for(int i=0;i<200;i++) shaper_frame_block(lr,128,.25f,0);
    memset(f->points,100,sizeof f->points);
    for(int i=0;i<120;i++) shaper_frame_block(lr,128,0,.5);
    VERIFY_FX(lr[254]>.24f*unity);
    memset(f->points,0,sizeof f->points);
    shaper_frame_block(lr,128,0,.75);VERIFY_FX(fabsf(lr[254])<.001f);
    puts("PASS tempo shaper volume, filter, stereo pan, drive, bit depth and held sixteenth.");
    /* The detector high-pass changes the key without filtering the programme. */
    rack->device=(Insert){COMP,100,100};rack->character=100;
    song.rack_dynamics[0][0].key=2;f->key_hp=100;prepare_probe();
    float l=0,r=0;
    for(int i=0;i<48000;i++) {float lanes[TRACKS]={.02f,.6f};rack0_mix_tracks(lanes,&l,&r);}
    VERIFY_FX(fabsf(l-.02f*.704f)<.0001f);
    printf("PASS de-esser 200 Hz %.2f dB / 5 kHz %.2f dB, pitch 500 Hz to %d / %d Hz, transport and external audio curve retrigger, filtered compressor key.\n",db[0],db[1],crosses[0]*2,crosses[1]*2);
    return 1;
#undef VERIFY_FX
}

static int dynamics_checks(void) {
#define VERIFY_DSP(test) do {if(!(test)) {fprintf(stderr,"Dynamics probe failed at %d: %s\n",__LINE__,#test);return 0;}} while(0)
    blank(&song);memset(song.returns,0,sizeof song.returns);
    int last=TRACKS-1;
    song.track[0].level=song.track[last].level=100;
    song.track[0].pan=0;song.track[last].pan=100;
    const float floor_gain=.50118723f; /* -6 dBFS */
    PeakSettings preset={48,120,30};
    float l,r;
    song.rack[0][0].device.type=LIMITER_DEVICE;
    song.rack_dynamics[0][0].limiter=preset;
    prepare_probe();steady_mix(-.7f,0,1,&l,&r);
    VERIFY_DSP(fabsf(l+.8f*.88f*floor_gain)<.00001f);
    song.rack[0][0].device.type=BYPASS;
    song.rack[TRACKS][1].device.type=LIMITER_DEVICE;
    song.rack_dynamics[TRACKS][1].limiter=preset;
    prepare_probe();steady_mix(.8f,-.2f,1,&l,&r);
    VERIFY_DSP(fabsf(l-.88f*floor_gain)<.00001f && fabsf(r+.25f*l)<.00001f);
    /* A mono fold after a limiter must see both processed channels. */
    song.rack[TRACKS][2].device.type=UTILITY_DEVICE;
    song.rack_utility[TRACKS][2]=(Utility){48,0,0};
    rack0_prepare_mix();steady_mix(.8f,-.2f,1,&l,&r);
    VERIFY_DSP(fabsf(l-r)<.00001f && fabsf(l-.375f*.88f*floor_gain)<.00001f);
    song.rack[TRACKS][1].device.type=BYPASS;
    song.rack_utility[TRACKS][2]=(Utility){36,200,2};
    prepare_probe();steady_mix(.2f,.1f,1,&l,&r);
    VERIFY_DSP(fabsf(l-.35f*.8f*.88f*floor_gain)<.00001f && fabsf(r+.25f*.8f*.88f*floor_gain)<.00001f);
    song.rack[TRACKS][2].device.type=BYPASS;
    for(int bus=0;bus<4;bus++) {
        song.returns[bus]=(Insert){LIMITER_DEVICE,0,100};
        song.bus_dynamics[bus].limiter=preset;
        if(bus<2) song.track[0].aux[bus]=100; else song.send_cd[0][bus-2]=100;
        prepare_probe();steady_mix(.2f,0,1,&l,&r);
        VERIFY_DSP(fabsf(l-(.16f+floor_gain)*.88f)<.00001f && fabsf(r)<.00001f);
        song.returns[bus].type=0;
    }
    float ducked=0,attack_fast=0,attack_slow=0,makeup=0;
    for(int direction=0;direction<2;direction++) {
        int target=direction?last:0,key=direction?0:last;
        FxSlot *slot=&song.rack[target][0];
        slot->device=(Insert){COMP,100,100};slot->character=100;slot->tone=50;
        Dynamics *dyn=&song.rack_dynamics[target][0];dyn->key=key+1;
        song.track[key].level=0;song.track[target].level=100;
        for(int slow=0;slow<2;slow++) {
            dyn->attack=slow?100:0;prepare_probe();
            steady_mix(direction?.8f:.02f,direction?.02f:.8f,64,&l,&r);
            float ratio=(direction?r:l)/(.02f*.8f*.88f);
            if(slow) attack_slow=ratio;else attack_fast=ratio;
        }
        VERIFY_DSP(attack_slow>.99f && attack_fast<.12f);
        dyn->attack=0;prepare_probe();
        steady_mix(direction?.8f:.02f,direction?.02f:.8f,1024,&l,&r);
        Meter m;rack0_mix_reduction(&m);ducked=m.rack_reduction[target][0];
        VERIFY_DSP(ducked>.06f && ducked<.07f && fabsf((direction?r:l)-ducked*.02f*.8f*.88f)<.00001f);
        dyn->key=0;dyn->makeup=24;prepare_probe();
        steady_mix(.02f,.02f,200,&l,&r);makeup=(direction?r:l)/(.02f*.8f*.88f);
        VERIFY_DSP(fabsf(makeup-1.9952623f)<.0001f);
        slot->device.type=BYPASS;
    }
    /* The louder side must reduce both channels by precisely the same factor. */
    song.track[0].level=song.track[last].level=100;
    song.rack[TRACKS][0].device=(Insert){COMP,95,100};
    song.rack[TRACKS][0].character=22;prepare_probe();
    steady_mix(.02f,.8f,4096,&l,&r);
    VERIFY_DSP(r>.01f && r<.4f && fabsf(l/r-.025f)<.0001f);
    /* Master and return sidechains must read the same pre-fader key. */
    song.track[0].level=100;song.track[last].level=0;
    song.rack[TRACKS][0].device=(Insert){COMP,100,100};
    song.rack[TRACKS][0].character=100;song.rack_dynamics[TRACKS][0].key=last+1;
    prepare_probe();steady_mix(.02f,.8f,1024,&l,&r);
    VERIFY_DSP(fabsf(l-ducked*.02f*.8f*.88f)<.00001f);
    song.rack[TRACKS][0].device.type=BYPASS;
    song.returns[2]=(Insert){COMP,100,100};song.return_character[2]=100;
    song.bus_dynamics[2].key=last+1;song.send_cd[0][0]=100;
    prepare_probe();steady_mix(.02f,.8f,1024,&l,&r);
    VERIFY_DSP(fabsf(l-(1.f+ducked)*.02f*.8f*.88f)<.00001f);
    /* Removing a device must retire its private repeats and predelay history. */
    blank(&song);memset(song.returns,0,sizeof song.returns);
    song.track[0].pan=0;song.track[0].level=100;song.track[0].aux[0]=100;
    song.returns[0].type=FXCOUNT;song.bpm=120;song.division=0;song.delaytype=MONO;
    song.feedback=90;song.return_a=100;
    prepare_probe();steady_mix(.6f,0,1,&l,&r);
    song.returns[0].type=UTILITY_DEVICE;rack0_prepare_mix();steady_mix(0,0,16,&l,&r);
    song.returns[0].type=FXCOUNT;rack0_prepare_mix();
    for(int i=0;i<SR/2;i++) {
        steady_mix(0,0,1,&l,&r);
        VERIFY_DSP(fabsf(l)+fabsf(r)<.000001f);
    }
    song.return_predelay[0]=20;song.returns[0]=(Insert){DRIVE,70,100};
    rack0_prepare_mix();steady_mix(.4f,0,1,&l,&r);
    song.returns[0]=(Insert){UTILITY_DEVICE,0,100};rack0_prepare_mix();
    for(int i=0;i<1200;i++) {
        steady_mix(0,0,1,&l,&r);
        VERIFY_DSP(fabsf(l)+fabsf(r)<.000001f);
    }
    puts("PASS replacing sends discards the removed device's delay and predelay audio.");
    master_mode=0;master_x=50;master_y=0;
    float recovery[2];
    for(int speed=0;speed<2;speed++) {
        preset.release=speed?100:0;
        PeakCoeffs limit=peak_coeffs(preset);reset_master_history();
        float pulse[2]={-1.5f,.375f};
        float g=master_fx(pulse,1,120,limit,limit);
        VERIFY_DSP(g<.1f && fabsf(pulse[0]+floor_gain)<.000001f && fabsf(pulse[1]-.25f*floor_gain)<.000001f);
        for(int i=0;i<1024;i++) block[i]=.01f;
        master_fx(block,512,120,limit,limit);recovery[speed]=block[1023];
    }
    VERIFY_DSP(recovery[0]>3*recovery[1]);
    /* Test all Performance FX downstream, both signs and a moving ceiling. */
    PeakCoeffs start=peak_coeffs((PeakSettings){96,200,0}),end=peak_coeffs((PeakSettings){96,60,100});
    float worst=0;
    for(int mode=0;mode<6;mode++) {
        master_mode=mode;master_x=27;master_y=85;reset_master_history();
        for(int j=0;j<96;j++) {
            for(int i=0;i<1024;i++) block[i]=((i/2+j)%2?-1.f:1.f)*(i%2?1.1f:1.7f);
            master_fx(block,512,120,start,end);
            for(int i=0;i<512;i++) {
                float ceiling=start.ceiling+(end.ceiling-start.ceiling)*(i+1)/512.f;
                VERIFY_DSP(isfinite(block[2*i]) && isfinite(block[2*i+1]));
                worst=fmaxf(worst,fmaxf(fabsf(block[2*i]),fabsf(block[2*i+1]))-ceiling);
            }
        }
    }
    VERIFY_DSP(worst<.000002f);
    master_x=50;master_y=master_mode=0;reset_master_history();
    printf("PASS linked track/master/4 return limiters, rack order, Utility mono/width/polarity, final limit after 6 performance FX. Max ceiling overshoot %.8f.\n",worst);
    printf("PASS compressor sidechain in both track orders, master and return, %.2f dB reduction; makeup %.2f dB; fast/slow attack gains %.3f / %.3f.\n",-20*log10f(ducked),20*log10f(makeup),attack_fast,attack_slow);
    return 1;
#undef VERIFY_DSP
}

/* Stereo impulses distinguish a clock division from an arbitrary wet signal. */
static int performance_timing(void) {
    PeakCoeffs safety=peak_coeffs((PeakSettings){0,231,0});
    for(int setting=0;setting<2;setting++) {
        int lag=setting?3000:24000;
        reset_master_history();master_mode=4;master_x=setting?100:0;master_y=100;
        for(int i=0;i<lag+2;i++) {
            float lr[]={i==0?.4f:0,i==0?-.3f:0};
            master_fx(lr,1,120,safety,safety);
            if((i==lag && fabsf(lr[0]-.4f)>.001f) || (i==lag*3/4 && fabsf(lr[1]+.3f)>.001f)) return 0;
            if(i>0 && ((i<lag && fabsf(lr[0])>.00001f) || (i<lag*3/4 && fabsf(lr[1])>.00001f))) return 0;
        }
    }
    reset_master_history();master_mode=0;master_x=15;master_y=0;
    for(int i=0;i<13000;i++) {
        float x=.3f*sinf(i*.077f),lr[]={x,-x};
        if(i==6000) {master_mode=1;master_x=100;master_y=100;}
        master_fx(lr,1,120,safety,safety);
        if(i>=96 && i<6000 && (lr[0]!=x || lr[1]!=-x)) return 0;
        /* The first captured period begins at sample 3000. Compare after the entry fade. */
        if(i>9200 && i<12000 && fabsf(lr[0]-.3f*sinf((3000+i%3000)*.077f))>.0001f) return 0;
    }
    reset_master_history();master_mode=2;master_x=0;master_y=100;
    for(int i=0;i<SR*2;i+=128) {
        float lr[256];for(int j=0;j<256;j++) lr[j]=.2f;
        master_fx(lr,128,120,safety,safety);
        if(i>SR && fabsf(lr[255])>.0001f) return 0;
    }
    master_mode=0;master_x=50;master_y=0;reset_master_history();
    puts("PASS Performance: dry filter, beat repeat at 1/32, stereo echo at 1/4 and 1/32, tape brake holds silence.");
    return 1;
}

static double band_amplitude(const float *pcm,int count,double hz);
static int modulation_drive_checks(void) {
    blank(&song);
    song.track[0].level=100;song.track[0].pan=50;
    song.rack[TRACKS][0].device=(Insert){CHORUS,72,65};
    rack0_reset_mix();rack0_prepare_mix();
    double mid=0,side=0;
    for(int i=0;i<SR;i++) {
        float lanes[TRACKS]={.12f*sinf(i*(6.283185307f*433/SR))},l,r;
        rack0_mix_tracks(lanes,&l,&r);
        if(i>2400) {mid+=(l+r)*(l+r);side+=(l-r)*(l-r);}
    }
    if(!isfinite(side) || side<mid*.004 || side>mid*2) return 0;
    song.rack[TRACKS][0].device=(Insert){BYPASS,0,0};
    for(int test=0;test<3;test++) {
        song.rack[0][1].device=(Insert){test==1?FLANGE:CHORUS,72,test==2?0:65};
        rack0_reset_mix();rack0_prepare_mix();
        double middle=0,sides=0;
        for(int i=0;i<SR/2;i++) {
            float lanes[TRACKS]={.12f*sinf(i*(6.283185307f*433/SR))},l,r;
            rack0_mix_tracks(lanes,&l,&r);
            if(i>2400) {middle+=(l+r)*(l+r);sides+=(l-r)*(l-r);}
        }
        if(middle<.01 || (test==2?sides>middle*1e-8:sides<middle*.001)) {
            fprintf(stderr,"Track modulation %d mid/side energy %.6f / %.6f\n",test,middle,sides);return 0;
        }
    }
    song.rack[0][1].device=(Insert){BYPASS,0,0};
    /* Compare the first folded harmonic to the original static nonlinear curve
       at the same fundamental level. Keep the legitimate overtones below Nyquist. */
    song.rack[TRACKS][0].device=(Insert){BYPASS,0,0};
    song.rack[0][0].device=(Insert){DRIVE,90,100};
    rack0_reset_mix();rack0_prepare_mix();
    for(int i=0;i<SR;i++) {
        float x=.5f*sinf(6.283185307179586*7000*i/SR),l,r,lanes[TRACKS]={x};
        float driven=x*(1+90*.14f);
        dry[i]=driven/(1+fabsf(driven));
        rack0_mix_tracks(lanes,&l,&r);wet[i]=l;
    }
    double clean=band_amplitude(dry+4800,43200,13000)/band_amplitude(dry+4800,43200,7000);
    double actual=band_amplitude(wet+4800,43200,13000)/band_amplitude(wet+4800,43200,7000);
    printf("FX stereo chorus side/mid %.1f dB; drive foldback at 13 kHz %+.1f dB vs static curve.\n",
           10*log10(side/mid),20*log10(actual/clean));
    return isfinite(actual) && actual<clean*.85;
}
static int fx_checks(void) {
    if(!modulation_drive_checks() || !performance_timing() || !creative_checks() || !dynamics_checks() || !eq_response_checks()) return 0;
    blank(&song);
    song.bpm = 140; song.division = 1;
    song.track[0].level = 100; song.track[0].pan = 28;
    fx_render(dry);
    for (int fx = 1; fx < FXCOUNT; fx++) {
        song.rack[0][0].device = (Insert){fx,65,95};
        fx_render(wet);
        if (!differs(dry,wet,SR)) { fprintf(stderr,"Insert failed: %s\n",fxnames[fx]); return 0; }
    }
    song.rack[0][0].device.type = BYPASS;
    for (int slot=0;slot<2;slot++) {
        for (int fx=1;fx<FXCOUNT;fx++) {
            song.rack[TRACKS][slot].device=(Insert){fx,65,95};
            fx_render(wet);
            if (!differs(dry,wet,SR)) return 0;
        }
        song.rack[TRACKS][slot].device.type=BYPASS;
    }
    song.rack[TRACKS][2].device.type=EQ_DEVICE;
    song.rack[0][2].device.type=EQ_DEVICE;
    for (int band=0;band<4;band++) {
        song.rack[TRACKS][2].eq[band].gain=28;
        fx_render(wet);
        if (!differs(dry,wet,SR)) return 0;
        song.rack[TRACKS][2].eq[band].gain=18;
    }
    for (int band = 0; band < 4; band++) {
        song.rack[0][2].eq[band].gain = 28;
        fx_render(wet);
        if (!differs(dry,wet,SR)) return 0;
        song.rack[0][2].eq[band].gain = 18;
    }
    song.track[0].aux[0] = 72; song.return_a = 80;
    for (int fx = 0; fx < DELAYS; fx++) {
        song.delaytype = fx;
        fx_render(wet);
        if (!differs(dry,wet,SR)) { fprintf(stderr,"Return failed: %s\n",delaynames[fx]); return 0; }
    }
    song.track[0].aux[0] = 0; song.track[0].aux[1] = 85;
    fx_render(wet);
    if (!differs(dry,wet,SR)) return 0;
    song.track[0].aux[1]=0;
    for(int bus=0;bus<SEND_COUNT;bus++) {
        Insert before=song.returns[bus];
        song.returns[bus]=(Insert){FOLD,73,81};
        uint8_t *send=bus<2?&song.track[0].aux[bus]:&song.send_cd[0][bus-2];
        *send=0;fx_render(wet);
        if(memcmp(dry,wet,sizeof dry)) {fprintf(stderr,"Return %d leaked at zero send\n",bus);return 0;}
        *send=76;fx_render(wet);
        if(!differs(dry,wet,SR)) return 0;
        *send=0;song.returns[bus]=before;
    }
    for(int bus=0;bus<SEND_COUNT;bus++) {
        blank(&song);song.track[0].pan=0;song.track[0].level=100;
        song.returns[bus]=(Insert){UTILITY_DEVICE,50,100};song.return_width[bus]=0;song.return_predelay[bus]=24;
        if(bus<2) song.track[0].aux[bus]=100;else song.send_cd[0][bus-2]=100;
        rack0_reset_mix();rack0_prepare_mix();
        for(int n=0;n<1600;n++) {
            float lanes[TRACKS]={0},l,r;if(n==400) lanes[0]=.25f;
            rack0_mix_tracks(lanes,&l,&r);
            if(n==1552 ? !(r>.02f) : fabsf(r)>.00001f) {fprintf(stderr,"Bus %d pre-delay/width at %d: %f\n",bus,n,r);return 0;}
        }
    }
    for (int fx = 0; fx < 6; fx++) {
        reset_master_history();
        master_mode = fx; master_x = 26; master_y = 84;
        for (int i = 0; i < SR; i += 256) {
            int n = SR-i > 256 ? 256 : SR-i;
            for (int j = 0; j < n; j++) block[j*2] = block[j*2+1] = dry[i+j];
            PeakCoeffs limit=peak_coeffs(song.output_limiter);
            master_fx(block,n,140,limit,limit);
            for (int j = 0; j < n; j++) wet[i+j] = block[j*2];
        }
        if (!differs(dry,wet,SR)) { fprintf(stderr,"Master failed: %s\n",master_modes[fx]); return 0; }
    }
    reset_master_history(); master_x=50; master_y=master_mode=0;
    puts("PASS 14 active insert effects and four independently routed sends, on track and master, 4 EQ bands on both, 12 delay returns, reverb and 6 master FX: finite, non-silent, different from dry");
    return 1;
}
enum { IR_FRAMES=60000, IR_START=1024 };
static float impulse[2][IR_FRAMES], baseline[IR_FRAMES];
static int render_impulse(void) {
    rack0_reset_mix();rack0_prepare_mix();
    double energy=0;
    for(int i=0;i<IR_FRAMES;i++) {
        float lanes[TRACKS]={0};
        if(i==IR_START) lanes[0]=.6f;
        float *l=&impulse[0][i],*r=&impulse[1][i];
        rack0_mix_tracks(lanes,l,r);
        if(!isfinite(*l) || !isfinite(*r) || fabsf(*l)>.951f || fabsf(*r)>.951f) return 0;
        if(i>IR_START) energy+=(*l)*(*l)+(*r)*(*r);
    }
    return energy>1e-9;
}
static void ir_setup(void) {
    blank(&song);song.bpm=120;song.track[0].level=song.master=100;
}
static int time_checks(void) {
    for(int family=TIME_ECHO;family<=TIME_SPACE;family++) {
        ir_setup();
        int stereo=family==TIME_STEREO;
        if(stereo) {song.return_a=100;song.track[0].aux[0]=100;}
        else song.rack[0][0].device=(Insert){family==TIME_ECHO?ECHO:REVERB_DEVICE,40,100};
        TimeView t=time_view(&song,0,0,stereo?0:-1);
        int models=stereo?DELAYS:family==TIME_SPACE?SPACE_MODELS:ECHO_MODELS;
        for(int m=0;m<models;m++) {
            *t.model=m;
            for(int preset=0;preset<3;preset++) {
                time_load(t,preset);
                if(time_preset_index(t)!=preset || !render_impulse() ||
                   (preset && !memcmp(impulse[0],baseline,sizeof baseline))) {
                    fprintf(stderr,"Time FX failed: %s / %s\n",time_model_name(family,m),time_preset(family,m,preset)->name);
                    return 0;
                }
                memcpy(baseline,impulse[0],sizeof baseline);
            }
        }
    }
    /* Compare topology with identical parameters, independent of factory tuning. */
    static float models[SPACE_MODELS][SR/2];
    for(int family=0;family<2;family++) {
        ir_setup();song.rack[0][0].device=(Insert){family?REVERB_DEVICE:ECHO,34,100};
        TimeView t=time_view(&song,0,0,-1);
        *t.second=62;*t.third=43;
        for(int m=0;m<(family?SPACE_MODELS:ECHO_MODELS);m++) {
            *t.model=m;if(!render_impulse()) return 0;
            for(int prev=0;prev<m;prev++) {
                double delta=0;
                for(int j=0;j<SR/2;j++) {float d=models[prev][j]-impulse[0][j];delta+=d*d;}
                if(delta<.00001) {fprintf(stderr,"Matching impulse responses %d/%d\n",prev,m);return 0;}
            }
            memcpy(models[m],impulse[0],sizeof models[m]);
        }
    }
    /* Returns and stereo master must produce a tail even from a hard-left source. */
    for(int route=-1;route<4;route++) {
        ir_setup();song.track[0].pan=route<0?50:0;
        if(route<0) song.rack[TRACKS][0].device=(Insert){REVERB_DEVICE,50,100};
        else {
            song.returns[route]=(Insert){route==1?FXCOUNT:REVERB_DEVICE,50,100};
            *send_amount(0,route)=100;
        }
        TimeView t=time_view(&song,TRACKS,0,route);
        for(int model=0;model<SPACE_MODELS;model++) {
            *t.model=model;time_load(t,1);
            if(!render_impulse()) return 0;
            double side=0,right=0;
            for(int n=IR_START+1;n<IR_FRAMES;n++) {
                float a=impulse[0][n],b=impulse[1][n];side+=(a-b)*(a-b);right+=b*b;
            }
            if(side<1e-7 || right<1e-7) {fprintf(stderr,"Reverb stereo route %d model %d\n",route,model);return 0;}
        }
    }
    ir_setup();song.delaytype=PING;song.division=0;song.feedback=70;song.damping=20;
    song.track[0].aux[0]=song.return_a=100;
    if(!render_impulse()) return 0;
    int first=IR_START+6000,second=first+6000;
    if(impulse[0][first]<.1f || fabsf(impulse[1][first])>1e-6f ||
       impulse[1][second]<.05f || fabsf(impulse[0][second])>1e-6f) return 0;
    ir_setup();song.rack[0][0].device=(Insert){ECHO,0,100};
    song.rack[0][0].tone=50;song.rack_time[0][0].echo_free=1;song.rack_time[0][0].free_time=20;
    for(int bpm=80;bpm<=160;bpm+=80) {
        song.bpm=bpm;if(!render_impulse()) return 0;
        int peak=IR_START+(int)(SR*.001f*echo_ms(20));
        if(impulse[0][peak]<.1f) return 0;
    }
    ir_setup();song.bpm=40;song.rack[0][0].device=(Insert){ECHO,100,100};
    rack0_reset_mix();rack0_prepare_mix();
    for(int i=0;i<=IR_START+144000;i++) {
        float lanes[TRACKS]={0},l,r;if(i==IR_START) lanes[0]=.6f;
        rack0_mix_tracks(lanes,&l,&r);
        if(i==IR_START+144000 ? l<.1f : fabsf(l)>1e-6f) return 0;
    }
    puts("PASS 63 time presets, four distinct echo and five reverb responses at matched settings, stereo reverb routing, alternating ping-pong taps and BPM-independent free time.");
    return 1;
}

/* One identical two-hit phrase per section; silence after the phrase exposes
   tap spacing and decay. Sections are three seconds and have equal input gain. */
static int time_audition(void) {
    const int types[]={BYPASS,ECHO,ECHO,ECHO,FXCOUNT,REVERB_DEVICE,REVERB_DEVICE,REVERB_DEVICE};
    const int models[]={0,CLEAN_ECHO,BUCKET_ECHO,TAPE_ECHO,PING,PLATE_SPACE,SPRING_SPACE,HALL_SPACE};
    const int programs[]={0,1,2,1,1,1,1,1};
    int length;
    const int16_t *snare=kit_hit(4,38,&length);
    if(!snare || !record_start()) return 0;
    for(int section=0;section<8;section++) {
        ir_setup();
        int type=types[section];
        if(type) {
            int bus=type==FXCOUNT?0:1;
            song.returns[bus]=(Insert){type==REVERB_DEVICE?FXCOUNT:type,50,100};
            song.return_a=song.return_b=95;
            song.track[0].aux[bus]=88;
            TimeView t=time_view(&song,0,0,bus);
            *t.model=models[section];time_load(t,programs[section]);
        }
        rack0_reset_mix();rack0_prepare_mix();
        for(int i=0;i<3*SR;i+=512) {
            int n=3*SR-i<512?3*SR-i:512;
            for(int j=0;j<n;j++) {
                float lanes[TRACKS]={0};
                for(int hit=0;hit<2;hit++) {
                    int frame=i+j-1800-hit*12000;
                    if(frame<0) continue;
                    int pos=frame;
                    if(pos+1<length) {
                        lanes[0]+=snare[pos]*(hit?.55f:.9f)/32768.f;
                    }
                }
                rack0_mix_tracks(lanes,&block[2*j],&block[2*j+1]);
                float fade=fminf(1,(3*SR-i-j-1)/480.f);
                block[2*j]*=fade;block[2*j+1]*=fade;
            }
            capture_offline(block,n);
        }
    }
    const char *take=record_stop();
    printf("Delay / reverb audition: %s\n",take);
    return !record_failed();
}

static int phrase(int frames, int capture) {
    double energy = 0;
    for (int i = 0; i < frames; i+=512) {
        int n = frames-i > 512 ? 512 : frames-i;
        render(block,n);
        for (int j = 0; j < 2*n; j++) {
            if (!isfinite(block[j]) || fabsf(block[j]) > .951f) return 0;
            energy += block[j]*block[j];
        }
        if (capture) capture_offline(block,n);
    }
    return energy > .0001;
}
static void render_channel(float *out, int frames) {
    for (int i=0; i<frames; i+=512) {
        int n = frames-i < 512 ? frames-i : 512;
        render(block,n);
        for (int j=0; j<n; j++) out[i+j] = block[2*j];
    }
}
static int sid_timing_check(void) {
    blank(&song);
    Patch *p=&song.patch[0];
    *p=(Patch){.type=CHIP,.sustain=100,.cutoff=100};
    OscBank *o=&song.bank[0];
    *o=(OscBank){.wave={1,0,0},.level={90,0,0},.tune={31,24,24},.fine={50,50,50}};
    /* A4 clocks the muted master from phase .37 to its first MSB edge
       in 15 output frames. A wrap detector fires about 54 frames later. */
    for(int sync=0;sync<2;sync++) {
        o->sync=sync;reset_transport();reset_master_history();
        midi_note(0,69,110);render_channel(sync?wet:dry,256);
    }
    int onset=0,edge=0;
    while(onset<256 && fabsf(dry[onset])<1e-6f) onset++;
    while(edge<256 && fabsf(wet[edge]-dry[edge])<1e-6f) edge++;
    if(edge-onset<13 || edge-onset>17) {
        fprintf(stderr,"SID sync: onset %d, first changed frame %d\n",onset,edge);return 0;
    }
    o->sync=0;
    /* The noise shift register runs even while a tonal waveform is selected. */
    for(int switched=0;switched<2;switched++) {
        o->wave[0]=switched?2:3;reset_transport();reset_master_history();midi_note(0,69,110);
        render_channel(wet,2048);o->wave[0]=3;
        render_channel(switched?wet:dry,2048);
    }
    double residual=0,energy=0;
    for(int i=1024;i<2048;i++) {
        double delta=wet[i]-dry[i];residual+=delta*delta;energy+=dry[i]*dry[i];
    }
    if(energy<.001 || residual>energy*.0001) {
        fprintf(stderr,"SID clocked noise: residual %.7f, energy %.7f\n",residual,energy);return 0;
    }
    o->wave[0]=0;
    for(int ring=0;ring<2;ring++) {
        o->ring=ring;reset_transport();reset_master_history();midi_note(0,69,110);
        render_channel(ring?wet:dry,256);
    }
    /* The source is low for the first 15 frames, so ring inverts the carrier. */
    if(onset+10>=256 || fabsf(dry[onset+10])<.0001f ||
       fabsf(wet[onset+10]+dry[onset+10])>fabsf(dry[onset+10])*.03f) return 0;
    puts("PASS SID: fractional hard sync on the rising MSB, muted ring source polarity, continuous noise clock across waveform changes.");
    return 1;
}
static int pitch_check(void) {
    const int keys[] = {24,57,93};
    for (int k=0; k<3; k++) {
        int note = keys[k];
        blank(&song); song.patch[0].type=PLUCK;
        song.patch[0].shape=96; song.patch[0].tone=66; song.patch[0].sustain=100;
        reset_transport(); midi_note(0,note,110);
        render_channel(dry,18000);
        double period = SR/(440*exp2((note-69)/12.));
        int center = (int)round(period), radius = (int)(period*.04)+2, best = center;
        double scores[160] = {0}, high = -1;
        for (int lag=center-radius; lag<=center+radius; lag++) {
            double corr=0, e1=0, e2=0;
            for (int j=3000;j<11000;j++) {
                double a=dry[j], b=dry[j+lag];
                corr+=a*b; e1+=a*a; e2+=b*b;
            }
            double score=corr/sqrt(e1*e2+1e-40);
            scores[lag-center+radius]=score;
            if (score>high) { high=score; best=lag; }
        }
        int i=best-center+radius;
        if (i==0 || i==2*radius || high<.85) return 0;
        double fraction=.5*(scores[i-1]-scores[i+1])/(scores[i-1]-2*scores[i]+scores[i+1]);
        double cents = 1200*log2(period/(best+fraction));
        printf("Pluck MIDI %d: %+.2f cents\n",note,cents);
        if (!isfinite(cents) || fabs(cents)>7) return 0;
    }
    return 1;
}
static int filter_check(void) {
    blank(&song); song.patch[0].type=SAMPLE;
    strcpy(song.patch[0].sample,"Audition");
    song.patch[0].cutoff=34; song.patch[0].sustain=100;
    for (int mode=0; mode<4; mode++) {
        song.filter_mode[0]=0;
        reset_transport(); midi_note(0,60,110);
        render_channel(wet,8192);
        song.filter_mode[0]=mode;
        render_channel(mode ? wet : dry,8192);
        if (mode && !differs(dry,wet,8192)) return 0;
    }
    int engines_to_check[]={CHIP,LADDER,ANALOG,FM,WAVE,VECTOR};
    for(int k=0;k<6;k++) for(int change=0;change<2;change++) {
        blank(&song);int ids[128];engine_presets(engines_to_check[k],ids);load_preset(&song,0,ids[0]);
        song.patch[0].attack=0;song.patch[0].sustain=100;
        reset_transport();audition_patch(0,0,72);render_channel(wet,2048);
        if(change) {
            if(k==0) {song.pwm_depth[0]=94;song.pwm_rate[0]=95;}
            else if(k==1) song.keytrack[0]=99;
            else {song.patch[0].tone=99;song.patch[0].shape=93;}
        }
        render_channel(change?wet:dry,8192);
        if(change && !differs(dry,wet,8192)) {fprintf(stderr,"Held-note control failed on %s\n",engines[engines_to_check[k]]);return 0;}
    }
    for(int parameter=0;parameter<5;parameter++) for(int change=0;change<2;change++) {
        blank(&song);int ids[128];
        engine_presets(parameter<3?FM:parameter==3?ANALOG:WAVE,ids);load_preset(&song,0,ids[0]);
        song.patch[0].attack=0;song.patch[0].sustain=100;
        reset_transport();midi_note(0,60,110);render_channel(wet,2048);
        if(change) {
            uint8_t *params[]={&song.timbre[0].feedback,&song.timbre[0].fine,&song.timbre[0].decay,
                               &song.timbre[0].sub,&song.timbre[0].bend};
            *params[parameter]=parameter==2?12:82;
        }
        render_channel(change?wet:dry,8192);
        if(change && !differs(dry,wet,8192)) {fprintf(stderr,"Factory timbre control %d failed\n",parameter);return 0;}
    }
    for(int parameter=0;parameter<5;parameter++) for(int change=0;change<2;change++) {
        blank(&song);int ids[128];engine_presets(ANALOG,ids);load_preset(&song,0,ids[0]);
        song.modulation[0]=(VoiceMod){41,0,52,41,0};
        if(change) {
            uint8_t *values[]={&song.modulation[0].rate,&song.modulation[0].shape,&song.modulation[0].cutoff,
                               &song.modulation[0].amplitude,&song.modulation[0].velocity};
            *values[parameter]=parameter==1?3:97;
        }
        reset_transport();midi_note(0,60,66);render_channel(change?wet:dry,8192);
        if(change && !differs(dry,wet,8192)) {fprintf(stderr,"Voice modulation failed: %d\n",parameter);return 0;}
    }
    puts("PASS five voice modulation parameters change rendered PCM.");
    puts("PASS audible FM feedback, ratio offset and mod decay, analog sub and wavetable phase bend.");
    puts("PASS held-note timbre on six synths, SID PWM, ladder key tracking, filter changes and fractional string tuning.");
    return 1;
}
static void kit_pattern(int model) {
    blank(&song);
    song.bpm = 120;
    song.patch[0].type = KIT;
    song.kit[0] = model;
    song.track[0].level = 82;
    song.clip[0][0].length = 16;
    for (int i = 0; i < 16; i++) {
        int note = i%4==0 ? (i%8 ? 38 : 36) : i==7 ? 46 : i==13 ? 45 : i==15 ? 37 : 42;
        song.clip[0][0].steps[i] = (Step){note, i%4 ? 77 : 112, 80, 100, 1, 0};
        if (!(i%4)) song.chord[0][0][i][0] = 42;
        if (i==12) song.chord[0][0][i][1] = 39;
    }
    reset_transport(); scene_launch(0);
}
/* Compare the dry signal after the actual voice, filter and mixer to the ROM
   at unity pitch. Warming the fader removes its gain ramp from the measurement. */
static int drum_references(void) {
    double minimum=1;
    for(int kit=1;kit<USER_KIT;kit++) {
        blank(&song);song.patch[0].type=KIT;song.kit[0]=kit;
        song.patch[0].shape=50;song.patch[0].tone=song.patch[0].cutoff=100;song.patch[0].resonance=0;
        for(int h=0;h<9;h++) {
            reset_transport();for(int i=0;i<4;i++) render(block,512);
            const int velocity=h%2?100:112;
            int length;const int16_t *ref=kit_voice(kit,drumnotes[h],velocity,50,&length);
            if(!ref || length<512) return 0;
            midi_note(0,drumnotes[h],velocity);
            /* Compare at the same point in the signal path. Compute the
               10 Hz output pole independently in double precision. */
            double dc=0,alpha=1-exp(-2*3.141592653589793*10/SR);
            double aa=0,bb=0,ab=0;
            for(int pos=0;pos<length-1;pos+=512) {
                int n=bound(length-1-pos,1,512);
                render(block,n);
                for(int j=0;j<n;j++) {
                    double a=ref[pos+j]/32768.-dc,b=block[j*2];dc+=alpha*a;
                    aa+=a*a;bb+=b*b;ab+=a*b;
                }
            }
            double score=ab/sqrt(aa*bb);
            if(!isfinite(score) || score<.9999) {fprintf(stderr,"Kit reference mismatch %s %d: %.7f\n",kit_names[kit],h,score);return 0;}
            minimum=fmin(minimum,score);
        }
    }
    for(int kit=1;kit<USER_KIT;kit++) {
        blank(&song);song.patch[0].type=KIT;song.patch[0].tone=song.patch[0].cutoff=100;
        song.kit[0]=kit;song.timbre[0].drum_color.machine=1;
        for(int row=0;row<kit_rows(kit);row++) {
            reset_transport();midi_note(0,kit_row_note(kit,row),112);
            if(!phrase(2048,0)) return 0;
        }
    }
    blank(&song);song.patch[0].type=KIT;song.kit[0]=USER_KIT;
    reset_transport();midi_note(0,36,120);render(block,512);
    for(int i=0;i<1024;i++) if(block[i]!=0) return 0;
    puts("PASS machine mode on every mapped drum, including extras; unassigned User WAV pad is silent.");
    int a,b,c;
    const int native606[]={36,38,41,45,42,46,49};
    for(size_t i=0;i<sizeof native606/sizeof *native606;i++) {
        const int16_t *soft=kit_voice(1,native606[i],109,50,&a);
        const int16_t *accent=kit_voice(1,native606[i],110,50,&b);
        if(soft==accent || !a || !b) return 0;
    }
    if(kit_hit(0,36,&c) || c) return 0;
    int extras=0;
    for(int model=1;model<KIT_COUNT;model++)
        for(int row=9;row<kit_rows(model);row++) {
            int note=kit_row_note(model,row);
            const int16_t *hit=kit_hit(model,note,&a);
            if(!hit || !a || kit_note_row(model,note)!=row || !*kit_row_name(model,row)) return 0;
            for(int earlier=0;earlier<row;earlier++)
                if(hit==kit_hit(model,kit_row_note(model,earlier),&b)) return 0;
            extras++;
        }
    if(extras!=20) return 0;
    kit_voice(3,36,100,20,&a);kit_voice(3,36,100,50,&b);kit_voice(3,36,100,85,&c);
    if(!(a<b && b<c)) {fprintf(stderr,"808 decay layers %d / %d / %d\n",a,b,c);return 0;}
    printf("PASS 45 dry pad paths against captured PCM, minimum correlation %.7f; 7 accented 606 voices, 3 recorded 808 kick decays and 20 distinct extra voices.\n",minimum);
    return 1;
}
static int drum_audition(void) {
    if(!record_start()) return 0;
    const int order[]={2,3,4,1,5,0};
    int ok=1;
    for(int k=0;k<6 && ok;k++) {
        int kit=order[k];kit_pattern(kit);
        int ids[128],count=engine_presets(KIT,ids);
        for(int i=0;i<count;i++) if(preset_kit(ids[i])==kit) {load_preset(&song,0,ids[i]);break;}
        reset_transport();scene_launch(0);
        for(int i=0;i<4*SR && ok;i+=512) {
            int n=bound(4*SR-i,1,512);render(block,n);
            for(int j=0;j<n;j++) {
                float fade=fminf(1,(4*SR-i-j-1)/240.f);
                block[j*2]*=fade;block[j*2+1]*=fade;
                if(!isfinite(block[j*2]) || fabsf(block[j*2])>.951f) ok=0;
            }
            capture_offline(block,n);
        }
    }
    const char *file=record_stop();
    if(ok && !record_failed()) {printf("Drum machine comparison: %s\n",file);return 1;}
    return 0;
}
static double band_amplitude(const float *pcm,int count,double hz) {
    double re=0,im=0;
    for(int i=0;i<count;i++) {
        double window=.5-.5*cos(6.28318530718*i/(count-1)), ph=6.28318530718*hz*i/SR;
        re+=pcm[i]*window*cos(ph);im+=pcm[i]*window*sin(ph);
    }
    return hypot(re,im)/count;
}
static int modern_response_check(void) {
    int ids[32];
    for(int type=PRISM;type<=ALLOY;type++) {
        int count=engine_presets(type,ids);
        if(count!=12) return 0;
        blank(&song);load_preset(&song,0,ids[0]);
        Sound *s=&song.sound[0];
        memset(s->routes,0,sizeof s->routes);
        s->unison=1;s->sub=0;s->blend=0;s->layers.cross=0;
        s->layers.motion[0]=50;s->layers.attack[0]=0;
        song.patch[0].attack=0;song.patch[0].sustain=100;
        song.patch[0].cutoff=100;song.patch[0].resonance=0;
        song.patch[0].tone=90;song.modulation[0]=(VoiceMod){0};
        song.expression[0].wheel_depth=0;
        s->layers.mode[0]=type==PRISM?3:2;
        if(type==PRISM) {
            WaveBank *w=&s->osc[0];w->frames=1;
            for(int i=0;i<WTSIZE;i++) {
                double phase=i*6.28318530718/WTSIZE;
                int16_t pcm=lround(13000*(sin(phase)+.75*sin(2*phase)));
                memcpy(w->pcm[0][i],&pcm,2);
            }
        }
        s->warp=0;
        s->routes[0]=(LayerRoute){ROUTE_WHEEL,MOD_DETAIL_A,98};
        char path[]="/tmp/relay-layer-XXXXXX";
        int fd=mkstemp(path);
        if(fd<0) return 0;
        close(fd);
        static Project copy;
        int saved=write_file(path,&song) && read_file(path,&copy) &&
                  !memcmp(s,&copy.sound[0],sizeof *s);
        unlink(path);
        if(!saved) return 0;
        double partials[2][2];
        for(int state=0;state<2;state++) {
            reset_transport();reset_master_history();
            midi_expression(0,MIDI_WHEEL,0,state?127:0);
            midi_note(0,69,105);
            render_channel(dry,16384);
            partials[state][0]=band_amplitude(dry+4096,12288,440);
            partials[state][1]=band_amplitude(dry+4096,12288,880);
        }
        midi_expression(0,MIDI_WHEEL,0,0);
        printf("Layer response %s, H1/H2: %.5f/%.5f -> %.5f/%.5f\n",engines[type],
               partials[0][0],partials[0][1],partials[1][0],partials[1][1]);
        if(type==PRISM && !(partials[0][0]>8*partials[0][1] &&
                            partials[1][1]>8*partials[1][0])) return 0;
        if(type==ALLOY && !(partials[0][1]>3*partials[1][1] && partials[1][0]>.001)) return 0;
    }
    puts("PASS independent oscillator response, MIDI modulation and project recall.");
    return 1;
}
static int chip_patch_check(void) {
    int ids[32],count=engine_presets(CHIP,ids),checked=0;
    for(int k=0;k<count;k++) {
        int i=ids[k],pulse=!strcmp(preset_name(i),"Pocket pulse");
        if(!pulse && strcmp(preset_name(i),"Triangle sub")) continue;
        blank(&song);load_preset(&song,0,i);
        reset_transport();reset_master_history();midi_note(0,69,110);render_channel(dry,16384);
        double fundamental=band_amplitude(dry+4096,12288,440);
        double second=band_amplitude(dry+4096,12288,880)/fundamental;
        double third=band_amplitude(dry+4096,12288,1320)/fundamental;
        printf("SID %s at A4: H2/H1 %.4f, H3/H1 %.4f\n",preset_name(i),second,third);
        if(!(fundamental>.0001 && (pulse?(second>.82 && second<1.03):
                                 (second<.02 && third>.085 && third<.14)))) return 0;
        checked++;
    }
    if(checked!=2) return 0;
    blank(&song);
    for(int t=0;t<4;t++) load_preset(&song,t,ids[t]);
    reset_transport();reset_master_history();
    for(int t=0;t<4;t++) for(int k=0;k<3;k++) midi_note(t,48+3*t+4*k,86);
    render(block,512);
    uint64_t frequency=SDL_GetPerformanceFrequency(),total=0,worst=0;
    int late=0;
    for(int n=0;n<256;n++) {
        uint64_t begin=SDL_GetPerformanceCounter();
        render(block,512);
        uint64_t elapsed=SDL_GetPerformanceCounter()-begin;
        total+=elapsed;
        if(elapsed>worst) worst=elapsed;
        if(elapsed*SR>512*frequency) late++;
    }
    printf("SID 12 voices / 36 oscillators, 512 frames: mean %.2f ms, worst %.2f ms, over budget %d/256\n",
           1000.*total/(256.*frequency),1000.*worst/frequency,late);
    return 1;
}
static double partial_level(int note,int harmonic) {
    NativeVoice voice={0};
    float line[512]={0};
    native_prepare(&voice,&song,0,note,.85f,1,12345);
    double hz=440*exp2((note-69)/12.)*harmonic;
    for(int i=0;i<SR/4;i++) {
        float side=0;
        dry[i]=native_sample(&voice,1,1,&side,line);
    }
    return band_amplitude(dry+SR/8,SR/8,hz);
}
static int voice_model_check(void) {
    blank(&song);load_preset(&song,0,preset_by_name("Drawbar glass"));
    uint8_t *dx=song.sound[0].dx;
    /* All carriers and modulators ignore velocity in this program. */
    for(int op=0;op<6;op++) dx[21*op+15]=0;
    song.modulation[0]=(VoiceMod){0};
    double energy[2]={0};
    for(int n=0;n<2;n++) {
        reset_transport();reset_master_history();midi_note(0,60,n?112:48);
        render_channel(dry,8192);
        for(int i=2048;i<8192;i++) energy[n]+=dry[i]*dry[i];
    }
    if(energy[0]<.001 || fabs(10*log10(energy[1]/energy[0]))>.3) {
        fprintf(stderr,"DX velocity-off output energy %.5f / %.5f\n",energy[0],energy[1]);return 0;
    }
    int ids[64];engine_presets(JUNO,ids);load_preset(&song,0,ids[0]);
    uint8_t *juno=song.sound[0].osc[0].native.data;
    juno[10]=0;double low_trim=partial_level(57,1);
    juno[10]=127;double high_trim=partial_level(57,1);
    if(!(low_trim>.0001 && high_trim>2*low_trim && high_trim<4*low_trim)) {
        fprintf(stderr,"Juno VCA balance endpoints %.6f / %.6f\n",low_trim,high_trim);return 0;
    }
    engine_presets(OB_SIX,ids);load_preset(&song,0,ids[0]);
    uint8_t *d=song.sound[0].osc[0].native.data;
    d[7]=110;d[8]=d[9]=d[10]=0;d[5]=128;d[19]=164;d[20]=d[23]=d[26]=0;
    d[29]=127;d[27]=d[31]=d[40]=120;d[36]=0;
    d[3]=0;double saw=partial_level(57,1);
    d[3]=85;double morph=partial_level(57,1);
    if(!(saw>.01 && morph>.75*saw)) {
        fprintf(stderr,"OB fundamental at saw and intermediate shape %.5f / %.5f\n",saw,morph);return 0;
    }
    printf("PASS velocity-insensitive DX range %.2f dB; OB oscillator fundamental through morph %+.2f dB.\n",
           10*log10(energy[1]/energy[0]),20*log10(morph/saw));
    return 1;
}
static int native_response_check(void) {
    blank(&song);song.patch[0].type=JP8000;
    uint8_t *d=song.sound[0].osc[0].native.data;
    memset(d,0,1024);memcpy(song.sound[0].osc[0].native.tag,"RBN1",4);
    d[30]=5;d[25]=d[27]=d[44]=d[46]=d[52]=d[59]=d[60]=64;
    d[35]=25;d[36]=50;d[41]=64;d[51]=d[56]=127;d[73]=2;
    for(int mode=0;mode<=2;mode+=2) {
        d[39]=mode;double ratio[2];
        for(int steep=0;steep<=1;steep++) {
            d[40]=steep;
            double bass=partial_level(40,1),treble=partial_level(93,1);
            ratio[steep]=mode==0?treble/bass:bass/treble;
        }
        if(!(ratio[1]>3*ratio[0] && ratio[0]>2)) return 0;
    }
    song.patch[0].type=D50;memset(d,0,1024);
    d[0]=24;d[1]=50;d[2]=11;d[6]=1;d[8]=50;d[9]=7;d[13]=100;d[15]=3;
    d[35]=100;d[36]=50;d[44]=d[45]=d[46]=d[47]=100;d[174]=1;
    d[406]=d[407]=24;d[408]=d[409]=50;d[416]=100;d[417]=50;
    double fundamental=partial_level(69,1),octave=partial_level(69,2);
    d[8]=20;double shifted=partial_level(69,1);
    if(!(octave>.01 && shifted>.01 && octave>20*fundamental && shifted>20*fundamental)) return 0;
    song.patch[0].type=PCM_KEYS;memset(d,0,1024);
    d[10]=1;d[12]=d[14]=6;d[86]=d[126]=99;d[63]=99;d[103]=(uint8_t)-99;d[64]=d[104]=10;
    d[68]=(uint8_t)-99;d[108]=99;
    NativeVoice pcm={0};native_prepare(&pcm,&song,0,60,1,1,123);
    if(pcm.pitch_curve[0].ratio<1.99f || pcm.pitch_curve[1].ratio>.51f) return 0;
    float history[512]={0},side=0;
    for(int i=0;i<SR/12;i++) native_sample(&pcm,1,i<SR/24,&side,history);
    if(pcm.pitch_curve[0].ratio>.51f || pcm.pitch_curve[1].ratio<1.99f) return 0;
    BankProgram acid={.model=BANK_TB303,.length=21,.bytes={[12]=48,118,101,0,84,64,55,84,100}};
    if(acid_pattern_length(&acid)!=3 || !acid_pattern_fits(&song,0,0)) return 0;
    acid_write_pattern(&song,0,0,0,&acid);
    const Step *notes=song.clip[0][0].steps;
    if(acid_pattern_fits(&song,0,0) || notes[0].gate!=100 || notes[0].vel!=118 ||
       notes[1].note || notes[2].gate!=99 || notes[2].note!=55 || song.clip[0][0].length!=3) return 0;
    puts("PASS JP filter slopes, LA octave, dual M1 pitch EG and editable 303 slide/rest sequence.");
    return 1;
}
static int articulation_checks(void) {
    blank(&song);load_preset(&song,0,preset_by_name("Pocket pulse"));
    Articulation *art=&song.articulation[0];
    art->arp_rate=10;art->arp_third=3;art->arp_fifth=7;
    reset_transport();midi_note(0,69,105);render_channel(dry,3*SR/10);
    for(int step=0;step<3;step++) {
        double frequencies[]={440,523.25113,659.25511};
        float *window=dry+step*(SR/10)+768;
        double expected=band_amplitude(window,3072,frequencies[step]);
        if(expected<.0001 || expected<4*band_amplitude(window,3072,frequencies[(step+1)%3])) return 0;
    }
    for(int change=0;change<=1;change++) {
        blank(&song);load_preset(&song,0,preset_by_name("Dry acid"));
        song.articulation[0].acid_accent=change?100:0;
        reset_transport();reset_master_history();midi_note(0,45,115);render_channel(change?wet:dry,8192);
    }
    double strongest=0;
    for(int harmonic=2;harmonic<14;harmonic++) {
        double a=band_amplitude(dry,4096,110*harmonic)/band_amplitude(dry,4096,110);
        double b=band_amplitude(wet,4096,110*harmonic)/band_amplitude(wet,4096,110);
        strongest=fmax(strongest,fabs(a-b));
    }
    if(!(strongest>.015)) {fprintf(stderr,"Acid accent harmonic change %.6f\n",strongest);return 0;}
    blank(&song);load_preset(&song,0,preset_by_name("Drawbar glass"));
    uint8_t *dx=song.sound[0].dx;dx[134]=31;
    for(int op=0;op<6;op++) {
        uint8_t *param=dx+21*op;
        for(int j=0;j<4;j++) {param[j]=99;param[4+j]=99;}
        param[16]=op==5?99:0;param[17]=0;param[18]=1;param[19]=0;param[20]=7;
    }
    reset_transport();midi_note(0,69,105);render_channel(dry,8192);
    dx[5*21+18]=2;render_channel(wet,8192);
    double original=band_amplitude(dry+4096,4096,440), changed=band_amplitude(wet+4096,4096,880);
    if(!(original>.0001 && changed>.0001 && changed>4*band_amplitude(wet+4096,4096,440))) {
        fprintf(stderr,"DX held retune %.6f %.6f\n",original,changed);return 0;
    }
    dx[5*21+16]=30;render_channel(wet,SR);
    if(band_amplitude(wet+SR-4096,4096,880)>changed*.15) return 0;
    printf("PASS held SID arp at 440/523/659 Hz, Psytrance acid accent harmonic change %.3f, held DX frequency and level.\n",strongest);
    return 1;
}
static int instrument_controls(void) {
    /* Compare the same held note before/after a single front-panel change. */
    for(int test=0;test<4;test++) {
        int type=test==0?SAMPLE:test<3?GRANULAR:VECTOR;
        for(int changed=0;changed<=1;changed++) {
            blank(&song);int ids[32];engine_presets(type,ids);load_preset(&song,0,ids[0]);
            Patch *p=&song.patch[0];
            strcpy(p->sample,"Audition");p->attack=0;p->sustain=100;
            p->tone=20;p->shape=0;song.sound[0].lfo_rate=0;song.sound[0].blend=100;
            reset_transport();midi_note(0,60,110);render_channel(wet,8192);
            if(changed) {
                if(test<=1) p->tone=97;
                else if(test==2) song.sound[0].lfo_rate=80;
                else p->shape=99;
            }
            render_channel(changed?wet:dry,16000);
        }
        if(!differs(dry,wet,16000)) {fprintf(stderr,"Held control %d on %s failed\n",test,engines[type]);return 0;}
    }
    for(int param=0;param<2;param++) {
        for(int changed=0;changed<=1;changed++) {
            blank(&song);int ids[32];engine_presets(DX,ids);load_preset(&song,0,ids[1]);
            uint8_t *dx=song.sound[0].dx;dx[137]=75;dx[142]=4;dx[140]=param==0 && changed?99:0;
            for(int op=0;op<6;op++) {
                dx[21*op+14]=3;
                dx[21*op+7]=dx[21*op+6];
            }
            song.patch[0].release=param==1 && changed?100:0;
            reset_transport();midi_note(0,60,110);render_channel(wet,4096);
            if(param==1) midi_note(0,60,0);
            render_channel(changed?wet:dry,24000);
        }
        if(!differs(dry,wet,24000)) {fprintf(stderr,"Six/FM control %d failed\n",param);return 0;}
    }
    blank(&song);song.patch[0].type=WAVE;song.patch[0].shape=0;song.patch[0].tone=100;
    song.patch[0].attack=0;song.patch[0].sustain=100;song.patch[0].cutoff=100;song.patch[0].resonance=0;
    reset_transport();midi_note(0,108,110);render_channel(wet,2048);render_channel(dry,16384);
    double fundamental=440*exp2((108-69)/12.);
    double wanted=band_amplitude(dry,16384,fundamental);
    double folded=band_amplitude(dry,16384,fabs(SR-11*fundamental));
    if(wanted<.002 || folded>wanted*.004) {fprintf(stderr,"Wavetable high note: %.6f / %.6f\n",wanted,folded);return 0;}

    const int measured[]={PLUCK,KICK,SNARE,HAT};
    for(size_t i=0;i<sizeof measured/sizeof *measured;i++) {
        blank(&song);int ids[32];engine_presets(measured[i],ids);load_preset(&song,0,ids[0]);
        reset_transport();audition_patch(0,0,60);render_channel(dry,4096);
        Meter m;meters(&m);
        if(m.scope.frames!=SCOPE_BINS*SCOPE_STRIDE) return 0;
        float peak=0;
        for(int j=0;j<SCOPE_BINS;j++) peak=fmaxf(peak,fmaxf(m.scope.high[j],-m.scope.low[j]));
        if(peak<.005f || !isfinite(peak)) return 0;
    }
    puts("PASS held sampler tone, grain size and scan speed, vector B detune, Six/FM amplitude modulation and release, high-register wavetable spectrum and 4 real attack traces.");
    return 1;
}

/* Two bars per family at 160 BPM. Record the normal sequencer and master path. */
static int instrument_audition(void) {
    const int picks[ENGINES]={0,0,0,2,0,1,0,0,0,1,1};
    if(!record_start()) return 0;
    int ok=1;
    for(int k=0;k<ENGINES && ok;k++) {
        int type=engine_order[k],ids[32];
        blank(&song);
        if(type==KIT) kit_pattern(2);
        if(engine_presets(type,ids)<=picks[k]) {ok=0;break;}
        load_preset(&song,0,ids[picks[k]]);
        song.bpm=160;song.track[0].level=80;
        song.track[0].aux[0]=song.track[0].aux[1]=0;
        Clip *c=&song.clip[0][0];c->length=16;
        if(type!=KIT) {
            int notes[]={48,55,60,58}, steps[]={0,6,10,14};
            for(int i=0;i<4;i++) {
                int note=type==KICK?36:type==SNARE?50:type==HAT?76:notes[i];
                int n=steps[i];c->steps[n]=(Step){note,i==0?116:90+i*6,85,100,1,0};
                song.lengths[0][0][n][0]=i==0?4:2;
            }
        }
        reset_transport();scene_launch(0);
        for(int start=0;start<3*SR;start+=512) {
            int n=bound(3*SR-start,1,512);render(block,n);
            for(int j=0;j<n;j++) {
                float g=fminf(1,(3*SR-start-j-1)/240.f);
                for(int c=0;c<2;c++) {
                    float *x=block+2*j+c;
                    if(!isfinite(*x) || fabsf(*x)>.951f) ok=0;
                    *x*=g;
                }
            }
            capture_offline(block,n);
        }
        printf("Instrument %02ds  %s / %s\n",k*3,engines[type],preset_name(ids[picks[k]]));
    }
    const char *path=record_stop();printf("Instrument comparison: %s\n",path);
    return ok && !record_failed();
}

static float template_output_peak(void) {
    float peak=0;
    for(int chunk=0;chunk<36;chunk++) {
        render(block,512);
        for(int i=0;i<1024;i++) {
            if(!isfinite(block[i])) return -1;
            peak=fmaxf(peak,fabsf(block[i]));
        }
    }
    return peak;
}

/* Exercise New project and both ways of playing its instruments. All test
   notes exist only in the diagnostic process. */
static int template_auditions(void) {
    {
        stage_home();ui.homepos=0;input(A);
        input(A);
        if(ui.modal!=NONE || ui.library_only || ui.loadedslot!=-1 || ui.dirty ||
           song.bpm!=112 || strcmp(song.name,"Untitled")) return 0;
        if(!valid(&song) || song.arrange) return 0;
        reset_master_history();
        scene_launch(0);
        if(template_output_peak()!=0) return 0;
        float quietest_live=1,quietest_clip=1;
        for(int t=0;t<TRACKS;t++) {
            for(int scene=0;scene<SCENES;scene++) if(song.clip[scene][t].length) return 0;
            reset_transport();reset_master_history();
            int id=song.track[t].patch,type=song.patch[id].type;
            int note=type==KIT || type==KICK?36:type==SAMPLE || type==GRANULAR?60:55;
            if(type==SAMPLE || type==GRANULAR) {
                int asset=sample_by_name(song.patch[id].sample);
                if(asset<0 || !samples[asset].pcm) {
                    fprintf(stderr,"Missing sample in %s / %s\n","Empty Session",track_name(&song,t));
                    return 0;
                }
            }
            midi_note(t,note,106);
            float live=template_output_peak();
            reset_transport();reset_master_history();
            Clip *c=&song.clip[0][t];
            Clip original=*c;
            c->length=16;
            c->steps[0]=(Step){note,106,90,100,1,0};
            launch(t,0);
            float pattern=template_output_peak();
            *c=original;
            if(live<.0005f || pattern<.0005f) {
                fprintf(stderr,"Template %s / %s / %s: live %.6f, sequenced %.6f\n",
                        "Empty Session",track_name(&song,t),engines[type],live,pattern);
                return 0;
            }
            quietest_live=fminf(quietest_live,live);
            quietest_clip=fminf(quietest_clip,pattern);
        }
        printf("PASS empty session, 12 live and 12 sequenced tracks, minimum peaks %.5f / %.5f.\n",quietest_live,quietest_clip);
    }
    return 1;
}
/* Play the full arrangements through the same project loader and transport as
   the handheld. Record four bars from each final section for the release reel. */
typedef struct {
    unsigned bins[256], blocks, late;
    double ms_per_tick, worst, worst_cpu;
    unsigned cpu_blocks,cpu_late;
} RenderTimes;
static void timed_render(RenderTimes *times,int frames) {
    /* Offline QA only. Separate time spent rendering from time the OS
       descheduled this thread. Keep counting all missed wall deadlines. */
    struct timespec start,stop;
    int cpu=clock_gettime(CLOCK_THREAD_CPUTIME_ID,&start)==0;
    Uint64 begin=SDL_GetPerformanceCounter();
    render(block,frames);
    if(frames!=512) return;
    double ms=(SDL_GetPerformanceCounter()-begin)*times->ms_per_tick;
    if(cpu && !clock_gettime(CLOCK_THREAD_CPUTIME_ID,&stop)) {
        double used=(stop.tv_sec-start.tv_sec)*1000.+(stop.tv_nsec-start.tv_nsec)*1e-6;
        times->worst_cpu=fmax(times->worst_cpu,used);
        times->cpu_blocks++;times->cpu_late+=used>512000./SR;
    }
    times->bins[bound((int)ceil(ms*8),0,255)]++;
    times->blocks++;times->worst=fmax(times->worst,ms);
    if(ms>512000./SR) times->late++;
}
static void report_render_times(const RenderTimes *times) {
    unsigned total=0;int bin=0;
    for(;bin<255;bin++) {
        total+=times->bins[bin];
        if(total>=.99*times->blocks) break;
    }
    printf("DSP %s: p99 %.3f ms, worst %.3f ms, over deadline %u/%u at 512 frames\n",
           song.name,bin/8.,times->worst,times->late,times->blocks);
    if(times->cpu_blocks) printf("Render thread %s: worst CPU %.3f ms, over budget %u/%u\n",
                               song.name,times->worst_cpu,times->cpu_late,times->cpu_blocks);
}
int demo_check(int full) {
    blank(&song);engine_init();
    if(!full && !record_start()) return 0;
    int ok=1;
    refresh_local_demos();
    for(int id=0;ok && id<local_demo_count;id++) {
        stage_home();home_pick(HOME_PROJECTS,home_demo_index(),1);
        if(ui.homecat!=HOME_DEMOS || home_count()!=local_demo_count) {ok=0;break;}
        home_pick(HOME_DEMOS,id,1);
        if(ui.modal!=NONE || ui.loadedslot!=-1 || ui.dirty ||
           !song.arrange || !song.order_length) {ok=0;break;}
        static Project copy;
        if(!write_file("demo-check.rly",&song) || !read_file("demo-check.rly",&copy) ||
           memcmp(&song,&copy,sizeof copy)) {ok=0;break;}
        int total=0,before=0;
        for(int i=0;i<song.order_length;i++) {total+=song.bars[i];if(i<4) before+=song.bars[i];}
        double bar=(double)SR*240/song.bpm;
        int first=lround(bar*before),last=lround(bar*(before+4)),end=lround(bar*total);
        /* The listening reel takes four bars from the reprise. Keep bus
           metering on the first chorus so level checks remain comparable. */
        int reprise_bar=0;
        for(int i=0;i<6 && i<song.order_length;i++) reprise_bar+=song.bars[i];
        if(song.order_length>6 && song.bars[6]>4) reprise_bar+=song.bars[6]-4;
        if(reprise_bar+4>total) reprise_bar=total>4?total-4:0;
        int listen_start=full?0:lround(bar*reprise_bar);
        int listen_end=full?end:lround(bar*(reprise_bar+4));
        uint32_t sections=0;double peak=0,energy[32]={0},key_reduction=1,master_reduction=1;
        int keyed_count=0,master_count=0;
        for(int j=0;j<RACK_SLOTS;j++) {
            master_count+=song.rack[TRACKS][j].device.type==COMP;
            for(int t=0;t<TRACKS;t++) keyed_count+=song.rack[t][j].device.type==COMP && song.rack_dynamics[t][j].key;
        }
        /* Measure A and B at the actual post-effect mixer taps over the
           first and second halves of the chorus. Compare each to that mix. */
        int split=lround(bar*(before+2)),tap=-1,frames[2]={0};
        double bus_energy[2]={0},full_energy[2]={0};
        RenderTimes times={.ms_per_tick=1000./SDL_GetPerformanceFrequency()};
        if(full && !record_start()) {ok=0;break;}
        transport();
        for(int frame=0;ok && frame<end;) {
            int bus=frame<first || frame>=last?-1:frame<split?0:1;
            if(bus!=tap) {
                if(tap>=0) {bus_energy[tap]=resample_mean_square();resample_finish(0);}
                tap=bus;
                if(tap>=0 && !resample_begin(TRACKS+1+tap,deck_id())) {ok=0;break;}
            }
            int boundary=frame<first?first:frame<split?split:frame<last?last:end;
            int n=bound(boundary-frame,1,512);timed_render(&times,n);
            if(tap>=0) {
                frames[tap]+=n;
                for(int j=0;j<2*n;j++) full_energy[tap]+=(double)block[j]*block[j];
            }
            Meter m;meters(&m);
            if(m.order_pos<0 || m.order_pos>=song.order_length) {ok=0;break;}
            sections|=UINT32_C(1)<<m.order_pos;
            for(int j=0;j<RACK_SLOTS;j++) {
                if(song.rack[TRACKS][j].device.type==COMP)
                    master_reduction=fmin(master_reduction,m.rack_reduction[TRACKS][j]);
                if(keyed_count) for(int t=0;t<TRACKS;t++)
                    if(song.rack[t][j].device.type==COMP && song.rack_dynamics[t][j].key)
                        key_reduction=fmin(key_reduction,m.rack_reduction[t][j]);
            }
            for(int j=0;j<2*n;j++) {
                double x=block[j];if(!isfinite(x)) {ok=0;break;}
                energy[m.order_pos]+=x*x;peak=fmax(peak,fabs(x));
            }
            int start=listen_start,stop=listen_end;
            int from=bound(start-frame,0,n),to=bound(stop-frame,0,n);
            for(int j=from;j<to;j++) {
                float gain=fminf(1.f,fminf((frame+j-start)/480.f,(stop-frame-j-1)/1440.f));
                block[2*j]*=gain;block[2*j+1]*=gain;
            }
            if(to>from) capture_offline(block+2*from,to-from);
            frame+=n;
        }
        if(tap>=0) resample_finish(0);
        for(int b=0;b<2;b++) {
            double ratio=bus_energy[b]*2*frames[b]/fmax(1e-12,full_energy[b]);
            printf("RETURN %s / %c / %.2f dB relative to mix\n",song.name,'A'+b,10*log10(fmax(1e-12,ratio)));
            if(!isfinite(ratio)) ok=0;
        }
        for(int i=0;i<song.order_length;i++) if(energy[i]<.0001*bar*song.bars[i]) ok=0;
        if(keyed_count) printf("KEY %s / keyed compressors / %.2f dB\n",song.name,20*log10(fmax(1e-8,key_reduction)));
        if(master_count) printf("MASTER %s / bus compressor %.2f dB\n",song.name,20*log10(fmax(1e-8,master_reduction)));
        uint32_t expected=UINT32_MAX>>(32-song.order_length);
        if(sections!=expected || peak>.999 || peak<.08) ok=0;
        printf("DEMO %s / %d BPM / %d bars / scenes %02x / peak %.2f dBFS / %s\n",
               song.name,song.bpm,total,sections,20*log10(fmax(peak,.00001)),ok?"PASS":"FAIL");
        report_render_times(&times);
        if(full && strncmp(record_stop(),"recordings/",11)) ok=0;
        reset_transport();
    }
    unlink("demo-check.rly");if(!full && strncmp(record_stop(),"recordings/",11)) ok=0;decks_close();free_samples();return ok;
}


/* Render the same editable project the library opens, without overwriting
   a user slot or borrowing a factory demo's arrangement length. */
int render_local_demos(void) {
    blank(&song);engine_init();
    stage_home();home_pick(HOME_PROJECTS,home_demo_index(),1);
    int count=local_demo_count,ok=count>0;
    for(int id=0;ok && id<count;id++) {
        home_pick(HOME_DEMOS,id,0);
        input(START);
        Meter state;meters(&state);
        if(!state.running) {ok=0;break;}
        if(ui.modal!=NONE || ui.loadedslot!=-1 || ui.dirty || !song.arrange || !song.order_length) {ok=0;break;}
        int bars=0;
        for(int i=0;i<song.order_length;i++) bars+=song.bars[i];
        int64_t end=llround((double)SR*240*bars/song.bpm);
        if(!record_start()) {ok=0;break;}
        double peak=0,power=0;
        RenderTimes times={.ms_per_tick=1000./SDL_GetPerformanceFrequency()};
        for(int64_t frame=0;frame<end && ok;) {
            int n=(int)fmin(512,end-frame);
            timed_render(&times,n);
            for(int i=0;i<2*n;i++) {
                double x=block[i];
                if(!isfinite(x)) {ok=0;break;}
                power+=x*x;peak=fmax(peak,fabs(x));
            }
            capture_offline(block,n);frame+=n;
        }
        const char *path=record_stop();
        report_render_times(&times);
        ok=ok && peak>.001 && peak<=1 && !strncmp(path,"recordings/",11);
        printf("LOCAL %s / %d BPM / %d bars / %.2f dBFS peak / %.2f dBFS RMS / %s\n",
               library_demo_info(id).name,song.bpm,bars,20*log10(fmax(peak,1e-10)),
               10*log10(fmax(power/(2*end),1e-20)),path);
        reset_transport();stage_home();home_pick(HOME_PROJECTS,home_demo_index(),1);
        if(local_demo_count!=count) ok=0;
    }
    decks_close();free_samples();return ok;
}

/* Use the post-insert, post-fader tap with the whole band playing. Solo would
   change the signal seen by the keyed compressor on the bass. */
int demo_stems_check(void) {
    blank(&song);engine_init();
    int ok=1;
    refresh_local_demos();
    for(int id=0;ok && id<local_demo_count;id++) {
        stage_home();home_pick(HOME_PROJECTS,home_demo_index(),1);home_pick(HOME_DEMOS,id,1);
        if(ui.modal!=NONE) {ok=0;break;}
        uint8_t order[32];
        int count=song.order_length;
        memcpy(order,song.order,sizeof order);
        for(int t=0;t<TRACKS && song.lane_name[t][0];t++) {
            int pos=count>4?4:0;
            if(!song.clip[order[pos]][t].length) {
                for(pos=0;pos<count && !song.clip[order[pos]][t].length;pos++) {}
            }
            if(pos==count) continue;
            song.order[0]=order[pos];song.order_length=1;
            reset_transport();reset_master_history();
            if(!resample_begin(1+t,deck_id())) {ok=0;break;}
            transport();
            int frames=lround(4.*240*SR/song.bpm);
            while(frames>0) {
                int n=bound(frames,1,512);render(block,n);frames-=n;
            }
            double power=resample_mean_square();
            resample_finish(0);
            printf("STEM %s / %s / %.1f dBFS RMS\n",song.name,track_name(&song,t),10*log10(fmax(1e-12,power)));
            if(!isfinite(power) || power<1e-7) ok=0;
        }
    }
    reset_transport();decks_close();free_samples();return ok;
}

/* Identical performance through the project mixer, before preview normalization. */
int level_check(void) {
    if(!load_factory_sources()) return 0;
    blank(&song);engine_init();
    for(int id=0;id<preset_count();id++) {
        blank(&song);load_preset(&song,0,id);reset_transport();reset_master_history();
        int type=song.patch[0].type;
        int note=preset_role(id)==ROLE_BASS?43:instrument_key(type);
        midi_note(0,note,105);
        double peak=0,loudest=0,energy=0;int window=0;
        for(int frame=0;frame<SR*2;frame+=256) {
            if(frame==49152) midi_note(0,note,0);
            float pcm[512];render(pcm,256);
            for(int j=0;j<512;j+=2) {
                double l=pcm[j],r=pcm[j+1];
                if(!isfinite(l) || !isfinite(r)) return 0;
                peak=fmax(peak,fmax(fabs(l),fabs(r)));
                energy+=(l*l+r*r)*.5;
                if(++window==2400) {loudest=fmax(loudest,energy/window);energy=0;window=0;}
            }
        }
        printf("LEVEL %d|%s|%s|%.2f|%.2f\n",id,engines[type],preset_name(id),
               20*log10(fmax(peak,1e-10)),10*log10(fmax(loudest,1e-20)));
        if(peak<.00001 || peak>1.001) return 0;
    }
    decks_close();free_samples();return 1;
}
/* Four seconds per instrument. Identical notes and gate times make comparisons
   between releases reproducible. All sends and inserts are dry. */
int voice_demo(void) {
    static const char *const names[]={"Round ladder bass","Porcelain keys","Orbit pad"};
    static const int bass[]={36,36,43,39,36,48,43,34};
    static const int chords[][3]={{53,60,67},{51,58,65},{48,55,62},{50,57,64}};
    blank(&song);
    engine_init();
    if(!record_start()) return 0;
    for(int patch=0;patch<3;patch++) {
        int id=preset_by_name(names[patch]);
        if(id<0) {record_stop();return 0;}
        blank(&song);
        load_preset(&song,0,id);
        song.track[0].aux[0]=song.track[0].aux[1]=0;
        memset(song.send_cd[0],0,sizeof song.send_cd[0]);
        reset_transport();
        reset_master_history();
        for(int tick=0;tick<32;tick++) {
            int group=tick/(patch==0?4:8), pos=tick%(patch==0?4:8);
            int velocity=(int[]){78,112,89,118}[group%4];
            if(patch==0 && (pos==0 || pos==3))
                midi_note(0,bass[group],pos==0?velocity:0);
            if(patch && (pos==0 || pos==6))
                for(int n=0;n<3;n++) midi_note(0,chords[group][n],pos==0?velocity:0);
            for(int frame=0;frame<SR/8;) {
                int count=bound(SR/8-frame,1,512);
                render(block,count);
                for(int n=0;n<count;n++) {
                    int left=(31-tick)*(SR/8)+SR/8-frame-n-1;
                    float gain=fminf(1.f,left/240.f);
                    block[n*2]*=gain;block[n*2+1]*=gain;
                }
                capture_offline(block,count);
                frame+=count;
            }
        }
    }
    printf("Voice demo: %s\n",record_stop());
    decks_close();
    return !record_failed();
}

/* A dry 12-second performance through the real sequencer and WAV importer. */
/* Identical MIDI and export path for comparing timbres without a demo mix. */
int voice_comparison(void) {
    if(!load_factory_sources()) return 0;
    blank(&song);engine_init();
    const int keys[]={48,55,60,55}, velocities[]={72,108,90,116};
    for(int type=0;type<ENGINES;type++) {
        if(type==KIT || (type>=KICK && type<=HAT)) continue;
        int ids[64];
        if(!engine_presets(type,ids)) return 0;
        blank(&song);load_preset(&song,0,ids[0]);
        memset(song.track[0].aux,0,sizeof song.track[0].aux);
        memset(song.returns,0,sizeof song.returns);
        reset_transport();reset_master_history();
        if(!record_start()) return 0;
        for(int note=0;note<4;note++) {
            midi_note(0,keys[note],velocities[note]);
            for(int step=0;step<40;step++) {
                if(step==28) midi_note(0,keys[note],0);
                render(block,512);capture_offline(block,512);
            }
        }
        const char *path=record_stop();
        if(record_failed()) return 0;
        printf("VOICE %s | %s | %s\n",engines[type],preset_name(ids[0]),path);
    }
    decks_close();free_samples();return 1;
}

int character_demo(const char *file) {
    blank(&song);engine_init();
    int asset=ingest_wav(file);
    if(asset<0 || !record_start()) return 0;
    int ok=1;
    for(int part=0;part<3 && ok;part++) {
        blank(&song);song.bpm=120;
        load_preset(&song,0,preset_by_name((const char *[]){"Counter melody","Dry acid","Tape keys"}[part]));
        song.track[0].aux[0]=song.track[0].aux[1]=0;
        if(part==2) {
            snprintf(song.patch[0].sample,sizeof song.patch[0].sample,"%s",samples[asset].name);
            song.patch[0].tone=song.patch[0].cutoff=100;
            song.sample_edit[0]=SAMPLE_EDIT_DEFAULT;song.output_trim[0]=48;
            song.sample_opts[0].root=60;song.sample_opts[0].loop=0;
        }
        Clip *c=&song.clip[0][0];c->length=32;
        for(int i=0;i<32;i++) {
            if(part==2) {
                if(i==0 || i==8) c->steps[i]=(Step){i?65:60,112,96,100,1,0};
                else if(i>=16 && !(i%2)) c->steps[i]=(Step){60+(i/2)%4,110,87,100,1,0};
                if(i<16)song.lengths[0][0][i][0]=8;
            } else if(part==0 ? i%4==0 : i%8!=7) {
                static const int chip[]={60,55,58,63,60,67,58,55};
                static const int acid[]={36,36,43,48,39,36,46,36};
                int vel=part==1 && i>=16 && (i%4==0 || i%4==3)?119:87;
                int gate=part==1 && i>=16 && (i%4==1 || i%4==2)?100:72;
                c->steps[i]=(Step){part?acid[i%8]:chip[i/4],vel,gate,100,1,0};
                if(part==0) song.lengths[0][0][i][0]=3;
            }
        }
        reset_transport();reset_master_history();scene_launch(0);
        for(int tick=0;tick<32 && ok;tick++) {
            if(part==2 && tick==16) {
                song.sample_edit[0].mode=SAMPLE_SLICES;song.sample_edit[0].slices=1;song.sample_opts[0].reverse=1;
            }
            for(int frame=0;frame<SR/8;) {
                int n=bound(SR/8-frame,1,512);render(block,n);
                for(int j=0;j<n;j++) {
                    float gain=fminf(1,((32-tick)*SR/8-frame-j-1)/240.f);
                    for(int ch=0;ch<2;ch++) {
                        float *v=block+2*j+ch;
                        if(!isfinite(*v) || fabsf(*v)>.951f)ok=0;
                        *v*=gain;
                    }
                }
                capture_offline(block,n);frame+=n;
            }
        }
    }
    printf("SID, acid and imported WAV: %s\n",record_stop());
    decks_close();free_samples();return ok && !record_failed();
}

/* Regressions measured at the output, using the same note path as a controller. */
static int oscillator_balance(void) {
    blank(&song);
    song.patch[0]=(Patch){.type=ANALOG,.tone=50,.sustain=100,.cutoff=100};
    reset_transport();reset_master_history();midi_note(0,45,105);render_channel(dry,16384);
    song.patch[0].shape=33;
    reset_transport();reset_master_history();midi_note(0,45,105);render_channel(wet,16384);
    double ratio=band_amplitude(wet+4096,12288,110)/band_amplitude(dry+4096,12288,110);
    blank(&song);load_preset(&song,0,preset_by_name("Pocket pulse"));
    reset_transport();reset_master_history();midi_note(0,57,105);render_channel(wet,26400);
    double sum=0,power=0;
    for(int i=7200;i<26400;i++){sum+=wet[i];power+=wet[i]*wet[i];}
    double dc=sum*sum/(19200*power);
    printf("Analog morph fundamental %+.2f dB; Pocket pulse DC power %.4f%%\n",20*log10(ratio),100*dc);
    return ratio>1.0 && ratio<1.6 && dc<.0002;
}
static int vector_interval_check(void) {
    blank(&song);load_preset(&song,0,preset_by_name("Rave Octaves"));
    if(song.bank[0].tune[1]-song.bank[0].tune[0]!=12) return 0;
    Sound *s=&song.sound[0];
    s->unison=1;s->warp=0;s->sub=0;s->lfo_depth=0;
    song.patch[0].shape=0;song.patch[0].sustain=100;
    for(int o=0;o<2;o++){
        s->osc[o].frames=1;song.bank[0].fine[o]=50;
        for(int i=0;i<WTSIZE;i++) {
            int16_t pcm=(int16_t)lrint(24000*sin(6.28318530718*i/WTSIZE));
            memcpy(s->osc[o].pcm[0][i],&pcm,2);
        }
    }
    for(int o=0;o<2;o++){
        s->blend=o?100:0;reset_transport();reset_master_history();
        midi_note(0,57,105);render_channel(wet,16384);
        double a=band_amplitude(wet+4096,12288,220),b=band_amplitude(wet+4096,12288,440);
        if(o?(b<.001 || b<20*a):(a<.001 || a<20*b)) return 0;
    }
    printf("Vector independent oscillator fundamentals: A 220 Hz, B 440 Hz.\n");
    return 1;
}

static int transposition_check(void) {
    /* At +24 semitones, 13 kHz aliases to the same 4 kHz as a true 1 kHz
       source. They must be rejected and passed respectively. */
    static float tone[32768];
    double energy[2][2];
    for(int high=0;high<2;high++) {
        for(int i=0;i<32768;i++) tone[i]=.5f*sinf((float)(i%48)*(high?13:1)*6.28318530718f/48);
        Sample s={.pcm=tone,.count=32768};
        if(!prepare_sample_levels(&s)) return 0;
        for(int j=0;j<2;j++) {
            int speed=j?8:4;
            SampleFilter filter=sample_filter(&s,speed,0,s.count);
            double power=0;
            for(int i=64;i<4000;i++) {
                float y=filtered_pcm(&s,filter,0,(double)i*speed+.37,0,s.count,0);
                power+=y*y;
            }
            energy[high][j]=power/3936;
        }
        free(s.reduced[0].mid);
    }
    for(int j=0;j<2;j++) {
        double residual=10*log10(energy[1][j]/energy[0][j]);
        printf("Sampler %+d semitones, folded 13 kHz relative to passband %.1f dB\n",j?36:24,residual);
        if(energy[0][j]<.09 || residual>-55) return 0;
    }
    return 1;
}

int soundcheck(void) {
    for (int i=0;i<SR;i++)
        source[i]=.55f*sinf(i*.025f + 2*sinf(i*.053f))*(.6f+.4f*sinf(i*.00027f));
    nsamples=1; samples[0]=(Sample){.name="Audition",.pcm=source,.count=SR};
    if(!load_factory_sources()) return 0;
    blank(&song); engine_init();
    if(!oscillator_balance() || !vector_interval_check() || !transposition_check() || !template_auditions() || !sid_timing_check() || !chip_patch_check()) return 0;
    if (!fx_checks() || !time_checks() || !pitch_check() || !filter_check() || !drum_references() || !native_response_check() || !voice_model_check() || !modern_response_check() || !articulation_checks() || !instrument_controls()) return 0;
    for (int k = 0; k < USER_KIT; k++) {
        blank(&song); song.patch[0].type=KIT; song.kit[0]=k;
        for (int h = 0; h < 9; h++) {
            reset_transport(); play_pad(0,0,drum_notes[h],0);
            if (!phrase(1024,0)) { fprintf(stderr,"Silent kit %s note %d\n",kit_names[k],drum_notes[h]); return 0; }
        }
    }
    for (int type = 0; type < ENGINES; type++) {
        blank(&song); song.patch[0].type=type;
        strcpy(song.patch[0].sample,"Audition");
        for (int mode=0; mode<4; mode++) {
            song.filter_mode[0]=mode;
            reset_transport(); midi_note(0,60,110);
            if (!phrase(4096,0)) { fprintf(stderr,"Filter render failed: %s mode %d\n",engines[type],mode); return 0; }
        }
        song.filter_mode[0]=0;
        for (int mono=0;mono<2;mono++) {
            song.mono[0]=mono;
            reset_transport();
            for (int n=60;n<64;n++) midi_note(0,n,99);
            if (!phrase(2048,0)) return 0;
            Meter m; meters(&m);
            int single = mono && type!=KIT && !(type>=KICK && type<=HAT);
            if (m.voices != (single ? 1 : 4)) {
                fprintf(stderr,"Voice allocation failed: %s, %u\n",engines[type],m.voices); return 0;
            }
        }
    }
    int used_sources[FACTORY_SOURCES]={0};
    for(int i=0;i<preset_count();i++) {
        blank(&song);load_preset(&song,0,i);
        if(song.patch[0].type==SAMPLE || song.patch[0].type==GRANULAR) {
            int source=0;
            while(source<FACTORY_SOURCES && strcmp(song.patch[0].sample,factory_sources[source])) source++;
            if(source==FACTORY_SOURCES) return 0;
            used_sources[source]++;
        }
        if(!valid(&song) || patch_preset(&song,0)!=i) return 0;
        for(int key=0;key<3;key++) {
            int n=song.patch[0].type==KIT?(int[]){36,38,42}[key]:(int[]){43,60,76}[key];
            int velocity=(int[]){52,96,119}[key];
            reset_transport();reset_master_history();midi_note(0,n,velocity);
            if(!phrase(12288,0)) {
                fprintf(stderr,"Preset failed: %s / note %d velocity %d\n",preset_name(i),n,velocity);
                return 0;
            }
        }
    }
    for(int engine=0;engine<ENGINES;engine++) {
        user_index(engine);
        for(int row=0;row<user_count();row++) {
            char error[104];
            if(!user_select(engine,row)) {fprintf(stderr,"Invalid user preset: %s\n",user_name(row));return 0;}
            blank(&song);user_apply(&song,0);
            if(!prepare_project_samples(&song,error,sizeof error)) {fprintf(stderr,"%s: %s\n",user_name(row),error);return 0;}
            reset_transport();reset_master_history();midi_note(0,engine==KIT?36:60,105);
            printf("User preset %s / %s: %s\n",engines[engine],user_name(row),
                   phrase(16384,0)?"audible":"no usable signal at test note");
        }
    }
    for(int i=0;i<FACTORY_SOURCES;i++) if(!used_sources[i]) return 0;
    int ids[32];engine_presets(SAMPLE,ids);
    strcpy(song.patch[0].sample,"Audition");song.sample_opts[0].root=47;
    load_preset(&song,0,ids[0]);
    if(strcmp(song.patch[0].sample,"Audition") || song.sample_opts[0].root!=47) return 0;
    printf("PASS factory sample assignment across %d patches and preservation of user sample and root.\n",engine_presets(SAMPLE,NULL)+engine_presets(GRANULAR,NULL));
    if(access("factory/cues-v2.pcm",R_OK)==0) {
        if(!read_factory_cues()) return 0;
        for(int i=0;i<preset_count();i++) {
            if(!play_factory_cue(i)) return 0;
            double energy=0;
            for(int n=0;n<2*CUE_FRAMES;n+=512) {
                memset(block,0,sizeof block);mix_factory_cue(block,512);
                for(int j=0;j<1024;j++) energy+=block[j]*block[j];
            }
            if(energy<.002) return 0;
        }
        if(!play_factory_cue(2)) return 0;
        mix_factory_cue(block,512);stop_factory_cue();
        memset(block,0,sizeof block);mix_factory_cue(block,512);
        for(int j=2*160;j<1024;j++) if(block[j]!=0) return 0;
        puts("PASS every monitor cue, and fade to silence on cancel.");
    }
    if (!record_start()) return 0;
    int ok=1;
    for (int model=0; model<USER_KIT && ok; model++) {
        kit_pattern(model);
        ok=phrase(2*SR,1);
    }
    for (int type=0;type<3 && ok;type++) {
        blank(&song); song.bpm=120;
        song.patch[0].type=(int[]){DX,VECTOR,GRANULAR}[type];
        strcpy(song.patch[0].sample,"Audition");
        song.track[0].aux[0]=26; song.track[0].aux[1]=22;
        song.clip[0][0].length=16;
        for (int j=0;j<4;j++) {
            int r=j*4;
            song.clip[0][0].steps[r]=(Step){(int[]){48,55,58,60}[j],100,90,100,1,0};
            song.chord[0][0][r][0]=song.clip[0][0].steps[r].note+7;
            song.lengths[0][0][r][0]=song.lengths[0][0][r][1]=3;
        }
        reset_transport(); scene_launch(0); ok=phrase(2*SR,1);
    }
    const char *take=record_stop();
    ok = ok && !record_failed();
    if (ok) printf("PASS %d instruments, %d presets, voice allocation, 6 kits x 9 hits; audition: %s\n", ENGINES,preset_count(),take);
    if(!ok || !record_start()) return 0;
    const int order[]={0,1,3,4,22,23};
    for(int j=0;j<6 && ok;j++) {
        kit_pattern(j==4?3:4);
        if(j<4) {
            song.track[0].patch=1;
            load_preset(&song,1,order[j]); song.clip[0][0]=(Clip){.length=16};
            for(int n=0;n<8;n++) song.clip[0][0].steps[2*n]=(Step){(j<2?60:36)+(int[]){0,7,12,3,0,10,7,5}[n],99,80,100,1,0};
            song.track[0].aux[0]=21;
        } else load_preset(&song,0,order[j]);
        reset_transport();scene_launch(0);ok=phrase(2*SR,1);
    }
    take=record_stop();
    if(ok && !record_failed()) printf("Studio audition: %s\n",take); else ok=0;
    if(ok) ok=time_audition() && drum_audition() && instrument_audition();
    decks_close(); return ok;
}
