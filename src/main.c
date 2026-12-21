#include "native_instruments.h"
#include "native_pcm.h"
#include "settings.h"
#include "handheld.h"
#include "live_surface.h"
#include "user_presets.h"
#include <sys/stat.h>
#include <unistd.h>
#include "interface.h"
#include "studio.h"
#include "factory_cues.h"
#include "time_fx.h"
#include "library.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
SDL_AudioDeviceID device;
static unsigned cycles, late;
static double worst, total;
static Uint64 frequency, last_start;
static unsigned long long gap_blocks;
static unsigned long long profiled_frames;
static int profile_output;
static void callback(void *unused, Uint8 *stream, int bytes) {
    (void)unused;
    Uint64 start = SDL_GetPerformanceCounter();
    int n = bytes / (2 * sizeof(float));
    if(last_start && start-last_start > (double)frequency*n/SR*1.5) gap_blocks++;
    last_start=start;
    profiled_frames+=n;
    render((float *)stream, n);
    capture_block((float *)stream, n);
    mix_factory_cue((float *)stream,n);
    double ms = (SDL_GetPerformanceCounter() - start) * 1000. / frequency;
    if (ms > n * 1000. / SR)
        late++;
    if (ms > worst)
        worst = ms;
    total += ms;
    cycles++;
}
static void stats(void) {
    if (cycles)
        fprintf(stderr, "Audio blocks %u; mean %.2f ms; worst %.2f ms; over budget %u; intervals over 1.5 periods %llu\n", cycles,
                total / cycles, worst, late, gap_blocks);
}
int integration_test(void);
#define REQUIRE(c)                                                                                      \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #c);                                      \
            return 2;                                                                                   \
        }                                                                                               \
    } while (0)
static void stress_sample(void) {
    static float wave[SR];
    for (int i = 0; i < SR; i++)
        wave[i] = .4f * sinf(i * .028f);
    nsamples = 1;
    samples[0] = (Sample){.name = "test.wav", .pcm = wave, .count = SR};
}
static void stress_session(void) {
    demo(&song);
    for (int t = 0; t < TRACKS; t++) {
        Track *a = &song.track[t];
        a->aux[0] = 65;
        a->aux[1] = 50;
        song.rack[t][0].device = (Insert){(uint8_t)(1 + t % (FXCOUNT - 1)), 60, 40};
        song.rack[t][1].device = (Insert){CHORUS, 50, 50};
        song.rack[t][2].device.type=EQ_DEVICE;
        for (int b=0;b<4;b++) song.rack[t][2].eq[b].gain=20;
        song.patch[t].release = 75;
        song.clip[0][t].length = 16;
        for (int i = 0; i < 16; i++)
            song.clip[0][t].steps[i] = (Step){48 + t, 100, 95, 100, 2, 0};
    }
    strcpy(song.patch[11].sample, "test.wav");
    reset_transport();
    scene_launch(0);
    song.returns[2] = (Insert){COMP, 58, 55};
    song.returns[3] = (Insert){DIFFUSER, 36, 37};
    for (int t=0; t<TRACKS; t++) {song.send_cd[t][0]=43; song.send_cd[t][1]=37;}
}
static void stress_reverbs(void) {
    song.bus_time[1].space=HALL_SPACE;
    song.returns[2]=(Insert){REVERB_DEVICE,57,50};song.bus_time[2].space=SPRING_SPACE;
    song.returns[3]=(Insert){ECHO,67,49};song.bus_time[3].echo=TAPE_ECHO;
    song.rack[TRACKS][0].device=(Insert){REVERB_DEVICE,40,16};
    song.rack_time[TRACKS][0].space=PLATE_SPACE;
    song.delaytype=PING;
}
static int checks(void) {
    float buf[512 * 2];
    Meter m;
    demo(&song);
    engine_init();
    REQUIRE(valid(&song));
    Project *copy = malloc(sizeof *copy);
    REQUIRE(copy);
    REQUIRE(save_slot(0, &song) && read_slot(0, copy) && !memcmp(copy, &song, sizeof song));
    free(copy);
    FILE *corrupt = fopen("projects/session-01.rly", "r+b");
    REQUIRE(corrupt);
    fputc('x', corrupt);
    fclose(corrupt);
    REQUIRE(!read_slot(0, &song) && valid(&song));
    unlink("projects/session-01.rly");
    song.bpm = 120;
    scene_launch(0);
    render(buf, 512);
    meters(&m);
    REQUIRE(m.tick == 1 && m.active[0] == 0);
    scene_launch(1);
    for (int i = 0; i < 185; i++)
        render(buf, 512);
    meters(&m);
    REQUIRE(m.active[0] == 0 && m.queued[0] == 1);
    for (int i = 0; i < 4; i++)
        render(buf, 512);
    meters(&m);
    REQUIRE(m.active[0] == 1 && m.position[0] == 0);
    transport();
    meters(&m);
    REQUIRE(!m.running);
    song.arrange = 1;
    reset_transport();
    transport();
    for (int i = 0; i < 190; i++)
        render(buf, 512);
    meters(&m);
    REQUIRE(m.order_pos == 1 && m.active[0] == 1);
    // All engines must render finite, non-silent audio, including a pitched WAV voice.
    stress_sample();
    for (int k = 0; k < ENGINES; k++) {
        blank(&song);
        song.patch[0].type = k;
        strcpy(song.patch[0].sample, "test.wav");
        song.clip[0][0].length = 16;
        song.clip[0][0].steps[0] = (Step){60, 100, 95, 100, 1, 0};
        reset_transport();
        scene_launch(0);
        float peak = 0;
        for (int j = 0; j < 20; j++) {
            render(buf, 512);
            for (int i = 0; i < 1024; i++) {
                REQUIRE(isfinite(buf[i]));
                peak = fmaxf(peak, fabsf(buf[i]));
            }
        }
        if(peak<=.001f) fprintf(stderr,"Silent default voice: %s\n",engines[k]);
        REQUIRE(peak > .001f);
    }
    blank(&song);
    song.track[0].free_mode = 1;
    song.clip[0][0].length = 1;
    song.clip[0][0].patch = 1;
    song.patch[1].type = SAMPLE;
    song.clip[0][0].steps[0] = (Step){48, 96, 80, 100, 1, 0};
    reset_transport();
    scene_launch(0);
    render(buf, 512);
    meters(&m);
    REQUIRE(m.outpeak == 0);
    song.clip[0][0].steps[0].patch = 1;
    reset_transport();
    scene_launch(0);
    render(buf, 512);
    meters(&m);
    REQUIRE(m.outpeak > .001f);
    song.track[0].free_mode = 0;
    song.track[0].patch = 1;
    reset_transport();
    scene_launch(0);
    render(buf, 512);
    meters(&m);
    REQUIRE(m.outpeak == 0);
    stress_session();
    double times[700];
    double sum = 0;
    unsigned over = 0;
    for (int i = 0; i < 700; i++) {
        song.delaytype = i * DELAYS / 700;
        Uint64 a = SDL_GetPerformanceCounter();
        render(buf, 512);
        double ms = (SDL_GetPerformanceCounter() - a) * 1000. / frequency;
        times[i] = ms;
        sum += ms;
        if (ms > 512000. / SR)
            over++;
        for (int j = 0; j < 1024; j++)
            REQUIRE(isfinite(buf[j]) && fabsf(buf[j]) <= .952f);
    }
    for (int a = 1; a < 700; a++) {
        double v = times[a];
        int j = a;
        while (j && times[j - 1] > v) {
            times[j] = times[j - 1];
            j--;
        }
        times[j] = v;
    }
    printf("PASS project I/O, corrupt input, bar launch, chain, %d engines, track/clip/step routing, "
           "DSP bounds\n12 tracks, 24 inserts, 48 EQ bands, 4 sends; 512 frames at 48 kHz: mean %.2f "
           "ms, p95 %.2f, p99 %.2f, max %.2f, over deadline %u/700\n",
           ENGINES, sum / 700, times[664], times[692], times[699], over);
    /* Keep the same playing arrangement and measure a demanding time-FX mix. */
    stress_reverbs();
    for(int i=0;i<8;i++) render(buf,512);
    sum=0;over=0;double max_time=0;
    for(int i=0;i<350;i++) {
        Uint64 start=SDL_GetPerformanceCounter();render(buf,512);
        double ms=(SDL_GetPerformanceCounter()-start)*1000./frequency;
        sum+=ms;if(ms>max_time) max_time=ms;if(ms>512000./SR) over++;
        for(int j=0;j<1024;j++) REQUIRE(isfinite(buf[j]) && fabsf(buf[j])<=.952f);
    }
    printf("12 tracks with Hall, Spring, Tape, Ping-pong and master Plate: mean %.2f ms, max %.2f ms, late %u/350\n",
           sum/350,max_time,over);
    REQUIRE(integration_test());
    /* Exercise the same source actions and take confirmation as the handheld. */
    blank(&song);reset_transport();memset(&ui,0,sizeof ui);
    studio_shortcut(INSTRUMENT);ui.instrument_open=EDIT_ENGINE;ui.rack=1;ui.panel=1;
    int id=selected_patch();
    load_preset(&song,id,preset_by_name("Grain freeze"));
    Knob knobs[64];int n=studio_knobs(knobs),record=-1,has_mic=0,has_file=0;
    for(int i=0;i<n;i++) {
        if(!strcmp(knobs[i].label,"Resample audio")) record=i;
        if(!strcmp(knobs[i].label,"Sample microphone")) has_mic=1;
        if(!strcmp(knobs[i].label,"Browse WAV")) has_file=1;
    }
    REQUIRE(record>=0 && has_mic && has_file);
    ui.param=record;studio_input(A);
    REQUIRE(ui.modal==RESAMPLE_TAKE);
    for(int i=0;i<512;i++) buf[2*i]=buf[2*i+1]=.5f*sinf(i*(6.2831853f*3/512));
    for(int i=0;i<24;i++) capture_block(buf,512);
    stage_input(A);
    REQUIRE(ui.modal==NONE && song.patch[id].type==GRANULAR);
    REQUIRE(!strcmp(song.patch[id].sample,"Resample-0001.wav"));
    studio_input(A);REQUIRE(ui.modal==RESAMPLE_TAKE);capture_block(buf,512);stage_input(B);
    REQUIRE(!strcmp(song.patch[id].sample,"Resample-0001.wav"));
    midi_note(0,60,106);
    midi_cc(0,16,96);midi_cc(0,17,68);midi_cc(0,18,92);midi_cc(0,19,21);midi_cc(0,80,127);
    REQUIRE(song.articulation[id].grain_position==75 && song.patch[id].tone==53 &&
            song.sound[id].lfo_rate==72 && song.patch[id].shape==16 && song.articulation[id].grain_freeze);
    float loud=0;
    for(int i=0;i<32;i++) {
        render(buf,512);
        for(int j=0;j<1024;j++) {REQUIRE(isfinite(buf[j]));loud=fmaxf(loud,fabsf(buf[j]));}
    }
    meters(&m);REQUIRE(loud>.001f && m.cloud[0].count>0);
    float head=m.cloud[0].head;
    render(buf,512);meters(&m);REQUIRE(head==m.cloud[0].head);
    midi_cc(0,80,0);render(buf,512);meters(&m);REQUIRE(head!=m.cloud[0].head);
    midi_note(0,60,0);
    REQUIRE(save_slot(0,&song));
    song.articulation[id].grain_position=0;
    REQUIRE(read_slot(0,&song) && song.articulation[id].grain_position==75 &&
            !strcmp(song.patch[id].sample,"Resample-0001.wav"));
    puts("PASS granular capture, discard, MIDI, freeze, audio and project recall");
    decks_close();
    return 0;
}
enum { MIX_TEST_BLOCKS=700, SPACE_TEST_BLOCKS=350, DYNAMICS_TEST_BLOCKS=350,
       DYNAMICS_START=MIX_TEST_BLOCKS+SPACE_TEST_BLOCKS, CREATIVE_START=DYNAMICS_START+DYNAMICS_TEST_BLOCKS, CREATIVE_TEST_BLOCKS=350, EXPRESSION_START=CREATIVE_START+CREATIVE_TEST_BLOCKS, EXPRESSION_BLOCKS=350, AUDIO_TEST_BLOCKS=EXPRESSION_START+EXPRESSION_BLOCKS };
static void stress_dynamics(void) {
    for(int t=0;t<TRACKS;t++) {
        if(t%2) {
            song.rack[t][3].device=(Insert){COMP,83,100};
            song.rack_dynamics[t][3].key=t;
        } else {
            song.rack[t][3].device.type=LIMITER_DEVICE;
            song.rack_dynamics[t][3].limiter=(PeakSettings){24,200,40};
        }
    }
    song.returns[2]=(Insert){COMP,70,60};song.bus_dynamics[2].key=1;
    song.rack[TRACKS][1].device.type=UTILITY_DEVICE;song.rack_utility[TRACKS][1].width=125;
    song.rack[TRACKS][2].device.type=LIMITER_DEVICE;song.output_limiter=(PeakSettings){24,180,40};
}
typedef struct {
    SDL_sem *complete;
    double elapsed[AUDIO_TEST_BLOCKS];
    int count;
    float signal[5];
} AudioProbe;

static float probe_side[SR];
static void stress_creative(void) {
    samples[0].side=probe_side;song.patch[11].type=SAMPLE;song.sample_edit[11].stereo=1;patch_samples();
    for(int t=0;t<6;t++) {
        song.rack[t][3].device=(Insert){(uint8_t)(DEESS_DEVICE+t%3),65,100};
        if(t%3!=1) song.rack_dynamics[t][3].key=12;
        if(t%3==2) song.rack_creative[t][3].trigger=1;
    }
    song.rack[11][0].device=(Insert){PITCH_DEVICE,50,65};
    song.rack[TRACKS][3].device=(Insert){SHAPER_DEVICE,0,75};
}
static void probe_callback(void *arg,Uint8 *stream,int bytes) {
    AudioProbe *probe=arg;
    int index=probe->count, total_blocks=AUDIO_TEST_BLOCKS;
    if(index<total_blocks) {
        if(index<MIX_TEST_BLOCKS) song.delaytype=index*DELAYS/MIX_TEST_BLOCKS;
        if(index==MIX_TEST_BLOCKS) stress_reverbs();
        if(index==DYNAMICS_START) stress_dynamics();
        if(index==CREATIVE_START) stress_creative();
        Uint64 start=SDL_GetPerformanceCounter();
        if(index>=EXPRESSION_START) {
            for(int t=0;t<TRACKS;t++) {
                midi_expression(t,MIDI_BEND,0,((index*257+t*401)&16383)-8192);
                midi_expression(t,MIDI_PRESSURE,0,(index+t*5)&127);
                midi_expression(t,MIDI_WHEEL,0,(index*3+t)&127);
            }
        }
        callback(NULL,stream,bytes);
        probe->elapsed[index]=(SDL_GetPerformanceCounter()-start)*1000./frequency;
        int phase=(index>=MIX_TEST_BLOCKS)+(index>=DYNAMICS_START)+(index>=CREATIVE_START)+(index>=EXPRESSION_START);
        const float *output=(const float *)stream;
        for(size_t i=0;i<(size_t)bytes/sizeof(float);i++)
            probe->signal[phase]=fmaxf(probe->signal[phase],fabsf(output[i]));
        if(++probe->count==total_blocks) SDL_SemPost(probe->complete);
    }
    /* Exercise the hardware clock and normal render path at silent monitor level. */
    memset(stream,0,(size_t)bytes);
}

static int audio_check(void) {
    if(SDL_Init(SDL_INIT_AUDIO|SDL_INIT_TIMER)<0) return 0;
    blank(&song);engine_init();stress_sample();stress_session();
    for(int i=0;i<SR;i++) probe_side[i]=.28f*sinf(i*.043f);
    AudioProbe probe={0};
    probe.complete=SDL_CreateSemaphore(0);
    SDL_AudioSpec want={0},got;
    want.freq=SR;want.format=AUDIO_F32SYS;want.channels=2;want.samples=512;
    want.callback=probe_callback;want.userdata=&probe;
    if(probe.complete) device=open_relay_output(&want,&got);
    int ok=0;
    if(device) {
        SDL_PauseAudioDevice(device,0);
        ok=SDL_SemWaitTimeout(probe.complete,30000)==0;
        SDL_PauseAudioDevice(device,1);
        SDL_CloseAudioDevice(device);
        const int lengths[]={MIX_TEST_BLOCKS,SPACE_TEST_BLOCKS,DYNAMICS_TEST_BLOCKS,CREATIVE_TEST_BLOCKS,EXPRESSION_BLOCKS};
        const char *names[]={"12 tracks","Hall/Spring/Tape/Plate","sidechains/limiters/width","stereo sampler/de-ess/pitch/curve","12-channel bend/pressure/wheel"};
        int offset=0;
        for(int phase=0;ok && phase<5;phase++) {
            int count=lengths[phase];
            const double *times=probe.elapsed+offset;
            offset+=count;
            double sum=0,max=0;
            int overruns=0, worst_block=0;
            for(int i=0;i<count;i++) {
                sum+=times[i];
                if(times[i]>max) {max=times[i];worst_block=i;}
                if(times[i]>1000.*got.samples/got.freq) overruns++;
            }
            printf("Hardware callback %s, %s, %d Hz/%d frames: mean %.2f ms, max %.2f ms at block %d, late %d/%d, signal %.4f\n",
                   names[phase],SDL_GetCurrentAudioDriver(),
                   got.freq,got.samples,sum/count,max,worst_block+1,overruns,count,probe.signal[phase]);
            ok=probe.signal[phase]>.001f && (phase!=2 || probe.signal[phase]<=.707948f);
        }
    } else fprintf(stderr,"Audio probe: %s\n",SDL_GetError());
    if(probe.complete) SDL_DestroySemaphore(probe.complete);
    decks_close();SDL_Quit();
    return ok;
}

static int private_playback;
static void configure_playback(void) {
    char config[1024];
    if(!brick_controls || getenv("ALSA_CONFIG_PATH") || getenv("AUDIODEV") || !realpath("relay-alsa.conf",config)) return;
    if(!SDL_setenv("ALSA_CONFIG_PATH",config,0)) private_playback=1;
}
/* The Brick stock menu holds the codec through dmix. Its wakeup period can
   be larger than the direct RelayStage period. Query the running PCM so the
   shared client gets a full hardware period between render deadlines. */
static int shared_codec_frames(void) {
    FILE *f=fopen("/proc/asound/card0/pcm0p/sub0/hw_params","r");
    if(!f) return 0;
    char line[96];int rate=0,frames=0;
    while(fgets(line,sizeof line,f)) {
        if(sscanf(line,"rate: %d",&rate)==1) continue;
        sscanf(line,"period_size: %d",&frames);
    }
    fclose(f);
    return rate==SR && frames>=512 && frames<=4096 && !(frames&(frames-1)) ? frames : 0;
}
SDL_AudioDeviceID open_relay_output(const SDL_AudioSpec *want,SDL_AudioSpec *got) {
    SDL_AudioSpec shared=*want;
    if(private_playback) {
        SDL_setenv("AUDIODEV","RelayStage",1);
        SDL_AudioDeviceID id=SDL_OpenAudioDevice(NULL,0,want,got,0);
        if(id) {fprintf(stderr,"Playback: RelayStage, stock Soft Volume Master\n");return id;}
        fprintf(stderr,"RelayStage unavailable (%s), opening shared output\n",SDL_GetError());
        SDL_setenv("AUDIODEV","default",1);
        if(want->callback==callback) {
            int frames=shared_codec_frames();
            if(frames>want->samples) shared.samples=(Uint16)frames;
        }
    }
    SDL_AudioDeviceID output=SDL_OpenAudioDevice(NULL,0,&shared,got,0);
    if(!output && shared.samples!=want->samples) output=SDL_OpenAudioDevice(NULL,0,want,got,0);
    /* BananaOS releases the menu's ALSA handle asynchronously on app launch. */
    if(!output && handheld_model==RG_DS_PLUS) {
        Uint32 since=SDL_GetTicks();
        while(!output && strstr(SDL_GetError(),"busy") && SDL_GetTicks()-since<3000) {
            SDL_Delay(100);
            output=SDL_OpenAudioDevice(NULL,0,want,got,0);
        }
    }
    return output;
}
static const char *const boot_steps[]={"Reading sound banks","Indexing samples","Preparing instruments","Reading projects","Opening audio and MIDI"};
static int load_library(void *unused,SDL_atomic_t *phase) {
    (void)unused;
    new_empty_project(&song);
    read_pins();
    if(!read_factory_cues()) fprintf(stderr,"Factory audition bank unavailable\n");
    SDL_AtomicSet(phase,1);
    scan_samples();
    SDL_AtomicSet(phase,2);
    engine_init();
    SDL_AtomicSet(phase,3);
    library_refresh();
    return 1;
}
/* Run only from --mic-check inside its temporary working directory.
   Use the Source menu and the same accept/discard actions as a musician. */
static int check_mic_instrument(int type) {
    blank(&song);reset_transport();memset(&ui,0,sizeof ui);
    studio_shortcut(INSTRUMENT);ui.instrument_open=EDIT_ENGINE;ui.panel=1;
    int id=selected_patch();
    load_preset(&song,id,preset_by_name(type==SAMPLE?"Tape keys":"Cloud string"));
    REQUIRE(song.patch[id].type==type);
    PlaySettings *play=&song.play[id];
    if(type==SAMPLE) {
        play->keymap=1;
        strcpy(play->zone[0].wav[0],"old-zone.wav");
        strcpy(play->zone[0].wav[1],"old-accent.wav");
    }
    SampleZone old=play->zone[0];
    for(ui.rack=1;ui.rack<studio_rows();ui.rack++) if(instrument_section()==6) break;
    Knob knobs[64];int count=studio_knobs(knobs);
    for(ui.param=0;ui.param<count;ui.param++) if(!strcmp(knobs[ui.param].label,"Sample microphone")) break;
    REQUIRE(ui.param<count);
    Patch before=song.patch[id];
    input(A);REQUIRE(ui.modal==SAMPLE_TAKE && !mic_on());
    SDL_Delay(100);input(B);
    REQUIRE(ui.modal==NONE && !memcmp(&before,&song.patch[id],sizeof before));
    REQUIRE(type!=SAMPLE || play->keymap);
    input(A);REQUIRE(ui.modal==SAMPLE_TAKE && !mic_on());
    SDL_Delay(850);input(A);
    REQUIRE(ui.modal==NONE && !mic_on() && song.patch[id].type==type);
    REQUIRE(!play->keymap && !memcmp(&old,&play->zone[0],sizeof old));
    int sample=sample_by_name(song.patch[id].sample);
    REQUIRE(sample>=0 && !strncmp(song.patch[id].sample,"Mic-",4));
    const Sample *take=&samples[sample];
    REQUIRE(take->pcm && !take->side && take->count>SR/4);
    float peak=0,mix=0,buf[1024];
    for(int i=0;i<take->count;i++) peak=fmaxf(peak,fabsf(take->pcm[i]));
    reset_transport();midi_note(0,song.sample_opts[id].root,110);
    for(int b=0;b<80;b++) {
        render(buf,512);
        for(int i=0;i<1024;i++) {REQUIRE(isfinite(buf[i]));mix=fmaxf(mix,fabsf(buf[i]));}
    }
    reset_transport();
    printf("%s mic: %d mono frames, input %.6f, rendered %.6f, discard and assignment OK.\n",
           type==SAMPLE?"Sampler":"Granular",take->count,peak,mix);
    REQUIRE(peak>0 && mix>0);
    return 0;
}
int main(int argc, char **argv) {
    native_pcm_load();
    if(argc>=3 && argc<=5 && !strcmp(argv[1],"--check-bank")) {
        extern int bank_check(const char *,int,int);
        return bank_check(argv[2],argc>=4?atoi(argv[3]):-1,argc==5?bound(atoi(argv[4]),0,120):60)?0:2;
    }
    if(argc==3 && !strcmp(argv[1],"--list-bank")) {
        NativeBank bank={0};
        if(!native_bank_read(&bank,argv[2])) {fprintf(stderr,"Unsupported bank format\n");return 2;}
        for(int i=0;i<bank.count;i++) {
            BankProgram *v=&bank.programs[i];
            printf("%s\t%d\t%s\t%s\n",native_model_name(v->model),v->slot,v->name,native_playable(v)?"playable":"catalog only");
        }
        native_bank_close(&bank);return 0;
    }
    settings_boot_init();
    handheld_init();
    if(argc==2 && !strcmp(argv[1],"--device-info")) {
        printf("Relay " RELAY_BUILD " | %s\n",handheld_name());
        if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)<0) {fprintf(stderr,"%s\n",SDL_GetError());return 2;}
        for(int i=0;i<SDL_GetNumVideoDisplays();i++) {
            SDL_DisplayMode m={0};SDL_GetCurrentDisplayMode(i,&m);
            printf("Display %d: %s (%dx%d)\n",i,SDL_GetDisplayName(i),m.w,m.h);
        }
        HandheldPad pad={0};open_handheld_pad(&pad);
        printf("Touch devices %d; controller %s; axes %d; hats %d; buttons %d\n",
            SDL_GetNumTouchDevices(),pad.joy?SDL_JoystickName(pad.joy):"none",
            pad.joy?SDL_JoystickNumAxes(pad.joy):0,pad.joy?SDL_JoystickNumHats(pad.joy):0,pad.joy?SDL_JoystickNumButtons(pad.joy):0);
        close_handheld_pad(&pad);SDL_Quit();return 0;
    }
    configure_playback();
#if defined(__aarch64__)
    /* New audio threads inherit FPCR. Subnormal filter tails are below -750 dBFS. */
    unsigned long fp_control;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fp_control));
    fp_control |= 1ul << 24;
    __asm__ volatile("msr fpcr, %0" :: "r"(fp_control));
#endif
    frequency = SDL_GetPerformanceFrequency();
    if(argc==2 && (!strcmp(argv[1],"--setcheck") || !strcmp(argv[1],"--stage-soak"))) {extern int setcheck(int);return setcheck(!strcmp(argv[1],"--stage-soak"))?0:2;}
    if(argc==2 && !strcmp(argv[1],"--drum-storage-check")) {extern int drum_storage_check(void);return drum_storage_check()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--drum-check")) {extern int drum_check(void);return drum_check()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--render-local-demos")) {
        extern int render_local_demos(void);return render_local_demos()?0:2;
    }
    if(argc==2 && !strcmp(argv[1],"--demo-stems")) {extern int demo_stems_check(void);return demo_stems_check()?0:2;}
    if(argc==2 && (!strcmp(argv[1],"--demo-check") || !strcmp(argv[1],"--render-demos"))) {
        extern int demo_check(int full);return demo_check(!strcmp(argv[1],"--render-demos"))?0:2;
    }
    if(argc==2 && !strcmp(argv[1],"--voice-demo")) {extern int voice_demo(void);return voice_demo()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--levels")) {extern int level_check(void);return level_check()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--settingscheck")) {extern int settings_check_run(void);return settings_check_run()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--surfacecheck")) return surface_check()?0:2;
    if(argc==2 && !strcmp(argv[1],"--performancecheck")) {extern int performance_check(void);return performance_check()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--livecheck")) {extern int livecheck(void);return livecheck()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--livecheck-reopen")) {extern int livecheck_reopen(void);return livecheck_reopen()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--audiocheck")) return audio_check()?0:2;
    if (argc == 2 && !strcmp(argv[1], "--midicheck")) {
        extern int midi_loopback_check(void);
        return midi_loopback_check() ? 0 : 2;
    }
    if(argc==2 && !strcmp(argv[1],"--voice-comparison")) {extern int voice_comparison(void);return voice_comparison()?0:2;}
    if(argc==3 && !strcmp(argv[1],"--character-demo")) {extern int character_demo(const char *);return character_demo(argv[2])?0:2;}
    if(argc==4 && !strcmp(argv[1],"--render-user")) return render_user_file(argv[2],argv[3])?0:2;
    if (argc==2 && !strcmp(argv[1],"--make-previews")) return make_factory_cues()?0:2;
    if (argc == 2 && !strcmp(argv[1], "--soundcheck")) {
        extern int soundcheck(void);
        return soundcheck() ? 0 : 2;
    }
    if (argc == 2 && !strcmp(argv[1], "--mic-check")) {
        /* Never monitor a diagnostic recording through the built-in speaker. */
        blank(&song);engine_init();song.mic_track=3;song.mic_gain=100;song.track[3].pan=0;
        memset(song.returns,0,sizeof song.returns);
        song.rack[3][0].device=(Insert){DEESS_DEVICE,0,100};
        if(!mic_open()) {decks_close();return 2;}
        char dir[]="/tmp/relay-mic-XXXXXX";
        if(!mkdtemp(dir) || chdir(dir) || !record_start()) {mic_close();decks_close();return 2;}
        float peak=0,right=0,pcm[960];
        for(int i=0;i<120;i++) {
            SDL_Delay(10);render(pcm,480);capture_block(pcm,480);
            for(int j=0;j<480;j++) {
                peak=fmaxf(peak,fabsf(pcm[2*j]));right=fmaxf(right,fabsf(pcm[2*j+1]));
            }
        }
        mic_close();const char *name=record_stop();
        FILE *take=record_failed()?NULL:fopen(name,"rb");int code=0,frames=0,integer_peak=0;
        if(take && !fseek(take,44,SEEK_SET)) {
            int16_t lr[2];while(fread(lr,sizeof lr,1,take)==1) {frames++;if(abs(lr[0])>integer_peak) integer_peak=abs(lr[0]);}
            code=frames==57600 && integer_peak>0 && peak>0 && right<.000001f;
        }
        if(take) fclose(take);
        if(!record_failed()) unlink(name);
        rmdir("recordings");
        int sampler=check_mic_instrument(SAMPLE);
        int granular=check_mic_instrument(GRANULAR);
        code=code && !sampler && !granular;
        mic_close();
        unlink("samples/Mic-0001.wav");unlink("samples/Mic-0002.wav");
        rmdir("samples");
        chdir("/");rmdir(dir);decks_close();
        printf("Mic through track 04 and de-esser: %.6f left, %.6f right; %d WAV frames, peak %d/32768.\n",peak,right,frames,integer_peak);
        return code?0:2;
    }
    if (argc == 2 && !strcmp(argv[1], "--selftest")) {
        // QA must never replace a musician's project slot.
        char factory[1024],dir[] = "/tmp/relay-test-XXXXXX";
        if (!realpath("factory",factory) || !mkdtemp(dir) || chdir(dir) || symlink(factory,"factory"))
            return 2;
        int result = checks();
        unlink("samples/Resample-0001.wav");
        rmdir("samples");
        unlink("projects/session-01.rly");
        unlink("factory");
        rmdir("projects");
        chdir("/");
        rmdir(dir);
        return result;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) < 0) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }
    settings_load();
    SDL_ShowCursor(SDL_DISABLE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"0");
    int main_position=SDL_WINDOWPOS_CENTERED_DISPLAY(main_display_index());
    SDL_Window *w = SDL_CreateWindow("Relay", main_position, main_position, 1024, 768, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!w || !graphics(w)) {
        fprintf(stderr, "Display: %s\n", SDL_GetError());
        return 1;
    }
    show_loading("Starting Relay","Connecting controls",0,5);
    if(SDL_InitSubSystem(SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)<0) {
        fprintf(stderr,"Audio / controls: %s\n",SDL_GetError());
        return 1;
    }
    controls_open();
    open_touch_window();
    fprintf(stderr,"Device: %s, displays %d, touch devices %d, joysticks %d\n",handheld_name(),
            SDL_GetNumVideoDisplays(),SDL_GetNumTouchDevices(),SDL_NumJoysticks());
    ui.library_only=1;
    run_loading("Starting Relay",boot_steps,5,load_library,NULL);
    show_loading("Starting Relay",boot_steps[4],4,5);
    ui.slot=last_slot();
    SDL_AudioSpec want = {0}, got;
    want.freq = SR;
    want.channels = 2;
    want.samples = 512;
    want.format = AUDIO_F32SYS;
    want.callback = callback;
    mkdir("templates", 0755);
    mkdir("exchange", 0755);
    mkdir("waves", 0755);
    mkdir("banks", 0755);
    ui.modal = HOME;
    ui.homecat = ui.homepos = 0;
    for (int i = 0; i < project_count; i++)
        if (project_slots[i] == ui.slot) ui.homepos = i + 1;
    int profile_seconds=0;
    if(argc==5 && !strcmp(argv[1],"--profile-demo")) {
        int bar=atoi(argv[3]);
        profile_seconds=bound(atoi(argv[4]),1,600);
        stage_home();home_pick(HOME_PROJECTS,home_demo_index(),1);
        int id=0;
        while(id<local_demo_count && strcmp(library_demo_info(id).name,argv[2])) id++;
        if(id==local_demo_count) {fprintf(stderr,"Unknown demo\n");return 2;}
        home_pick(HOME_DEMOS,id,0);input(START);
        Meter m;meters(&m);
        int bars=0;for(int i=0;i<song.order_length;i++) bars+=song.bars[i];
        if(!m.running || bar<0 || bar>=bars) return 2;
        float pcm[512*2];
        int64_t seek=llround((double)bar*240*SR/song.bpm);
        while(seek>0) {int frames=seek<512?(int)seek:512;render(pcm,frames);seek-=frames;}
        profile_output=1;
    }
    device = open_relay_output(&want,&got);
    if (!device) {
        fprintf(stderr, "Audio: %s\n", SDL_GetError());
        return 1;
    }
    fprintf(stderr, "Relay build " RELAY_BUILD " ready: %s / %s, %d Hz, %u frames, %d WAV files\n",
            SDL_GetCurrentVideoDriver(), SDL_GetCurrentAudioDriver(), got.freq, got.samples, nsamples);
    midi_init(1);
    SDL_PauseAudioDevice(device, 0);
    if(profile_output) fprintf(stderr,"Device-clock profile started at bar %s\n",argv[3]);
    int redraw=1,boot_ready=0;
    uint32_t next=0,profile_start=SDL_GetTicks();
    while (!ui.quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) redraw |= controls_event(e);
        if(live_held() && !surface_pad_held() && !quick_punching() && (ui.modal!=PERFORM || ui.fx_tab || ui.xy)) {SDL_LockAudioDevice(device);live_clear();SDL_UnlockAudioDevice(device);}
        if(finish_deck_warm(0)) redraw=1;
        if(poll_cue_load(0)) redraw=1;
        midi_poll();
        uint32_t now = SDL_GetTicks();
        redraw |= settings_poll();
        redraw |= controls_tick(now);
        if (redraw || (int32_t)(now - next) >= 0) {
            Meter m;
            SDL_LockAudioDevice(device);
            deck_sync();
            meters(&m);
            SDL_UnlockAudioDevice(device);
            draw(&m);
            draw_touch_window(&m);
            if(!boot_ready) {boot_ready=1;settings_boot_ready();}
            int audition=ui.page==INSTRUMENT && (m.cloud[ui.track].count ||
                         (ui.cue_started && now-ui.cue_started<1536));
            next = now + (m.running || audition || (ui.modal==UPDATE_TRANSFER && transfer_active()) ? 42 : (ui.library_only && ui.modal==HOME ? 250 : 150));
            redraw = 0;
        }
        if(profile_output && SDL_GetTicks()-profile_start >= (unsigned)profile_seconds*1000u) ui.quit=1;
        if(ui.quit) {
            poll_cue_load(1);
            finish_deck_warm(1);
            SDL_PauseAudioDevice(device,1);
            SDL_LockAudioDevice(device);
            deck_sync();
            SDL_UnlockAudioDevice(device);
            if(!finish_live_draft()) {
                ui.quit=0;notice("Live draft write failed - check internal storage");
                SDL_PauseAudioDevice(device,0);
            } else if(settings_installing()) {
                ui.modal=UPDATE_TRANSFER;
                Meter meter;meters(&meter);
                while(settings_installing()) {
                    SDL_PumpEvents();settings_poll();draw(&meter);draw_touch_window(&meter);SDL_Delay(32);
                }
                if(transfer.phase!=TRANSFER_READY) {
                    ui.quit=0;redraw=1;
                    SDL_PauseAudioDevice(device,0);
                }
            }
        }
        SDL_Delay(4);
    }
    settings_stop();
    if (recording())
        record_stop();
    SDL_PauseAudioDevice(device, 1);
    mic_close();
    midi_close();
    decks_close();
    stats();
    if(profile_output) fprintf(stderr,"Device-clock profile: %llu frames, %u callbacks, %llu intervals over 1.5 periods\n",
                               profiled_frames,cycles,gap_blocks);
    SDL_CloseAudioDevice(device);
    controls_close();
    release_graphics();
    SDL_DestroyWindow(w);
    free_samples();
    SDL_Quit();
    settings_finalize();
    return profile_output && profiled_frames<(uint64_t)SR*profile_seconds*9/10 ? 2 : 0;
}
