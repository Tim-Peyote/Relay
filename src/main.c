#include "user_presets.h"
#include <sys/stat.h>
#include <unistd.h>
#include "interface.h"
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
static Uint64 frequency;
static void callback(void *unused, Uint8 *stream, int bytes) {
    (void)unused;
    Uint64 start = SDL_GetPerformanceCounter();
    int n = bytes / (2 * sizeof(float));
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
static int key(SDL_Keycode k) {
    switch (k) {
    case SDLK_LEFT:
        return LEFT;
    case SDLK_RIGHT:
        return RIGHT;
    case SDLK_UP:
        return UP;
    case SDLK_DOWN:
        return DOWN;
    case SDLK_RETURN:
    case SDLK_z:
        return A;
    case SDLK_ESCAPE:
        return B;
    case SDLK_x:
        return X;
    case SDLK_c:
        return Y;
    case SDLK_q:
        return L;
    case SDLK_e:
        return R;
    case SDLK_SPACE:
        return START;
    case SDLK_TAB:
        return SELECT;
    case SDLK_F1:
        return MENU;
    default:
        return -1;
    }
}
static void dispatch(int k) {
    if (k < 0)
        return;
    SDL_LockAudioDevice(device);
    deck_sync();
    input(k);
    SDL_UnlockAudioDevice(device);
}
static int pro_controls;
static int rawbutton(int b) {
    if(pro_controls && b>=9 && b<=12) return (int[]){QUICK_ENGINE,QUICK_LIVE,QUICK_MIX,QUICK_SEND}[b-9];
    const int btn[] = {B, A, Y, X, L, R, SELECT, START, MENU};
    return b >= 0 && b < 9 ? btn[b] : -1;
}
static void stats(void) {
    if (cycles)
        fprintf(stderr, "Audio blocks %u; mean %.2f ms; worst %.2f ms; over budget %u\n", cycles,
                total / cycles, worst, late);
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
    if(getenv("ALSA_CONFIG_PATH") || getenv("AUDIODEV") || !realpath("relay-alsa.conf",config)) return;
    if(!SDL_setenv("ALSA_CONFIG_PATH",config,0)) private_playback=1;
}
SDL_AudioDeviceID open_relay_output(const SDL_AudioSpec *want,SDL_AudioSpec *got) {
    if(private_playback) {
        SDL_setenv("AUDIODEV","RelayStage",1);
        SDL_AudioDeviceID id=SDL_OpenAudioDevice(NULL,0,want,got,0);
        if(id) {fprintf(stderr,"Playback: RelayStage, stock Soft Volume Master\n");return id;}
        fprintf(stderr,"RelayStage unavailable (%s), opening shared output\n",SDL_GetError());
        SDL_setenv("AUDIODEV","default",1);
    }
    return SDL_OpenAudioDevice(NULL,0,want,got,0);
}
static const char *const boot_steps[]={"Reading sound banks","Indexing samples","Preparing instruments","Reading projects","Opening audio and MIDI"};
static int load_library(void *unused,SDL_atomic_t *phase) {
    (void)unused;
    make_template(&song,SETUP_EMPTY);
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
int main(int argc, char **argv) {
    configure_playback();
#if defined(__aarch64__)
    /* New audio threads inherit FPCR. Subnormal filter tails are below -750 dBFS. */
    unsigned long fp_control;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fp_control));
    fp_control |= 1ul << 24;
    __asm__ volatile("msr fpcr, %0" :: "r"(fp_control));
#endif
    frequency = SDL_GetPerformanceFrequency();
    if(argc==2 && !strcmp(argv[1],"--performancecheck")) {extern int performance_check(void);return performance_check()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--livecheck")) {extern int livecheck(void);return livecheck()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--livecheck-reopen")) {extern int livecheck_reopen(void);return livecheck_reopen()?0:2;}
    if(argc==2 && !strcmp(argv[1],"--audiocheck")) return audio_check()?0:2;
    if (argc == 2 && !strcmp(argv[1], "--midicheck")) {
        extern int midi_loopback_check(void);
        return midi_loopback_check() ? 0 : 2;
    }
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
        if(code) {
            code=mic_take_begin() && !mic_on();
            SDL_Delay(600);
            int sample=mic_take_finish(1);
            code=code && sample>=0 && samples[sample].count>SR/4 && !samples[sample].side && !mic_on();
            if(sample>=0) {
                printf("Sampler direct mic take %d mono frames, normal WAV library loader.\n",samples[sample].count);
                unlink(samples[sample].path);drop_samples_after(sample);
            }
            rmdir("samples");
        }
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
    FILE *prefs = fopen("theme.pref", "r");
    if (prefs) {
        int skin = 0;
        if (fscanf(prefs, "%d", &skin) == 1)
            ui_skin = bound(skin, 0, 2);
        fclose(prefs);
    }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    SDL_Window *w = SDL_CreateWindow("Relay", 0, 0, 1024, 768, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!w || !graphics(w)) {
        fprintf(stderr, "Display: %s\n", SDL_GetError());
        return 1;
    }
    show_loading("Starting Relay","Connecting controls",0,5);
    if(SDL_InitSubSystem(SDL_INIT_AUDIO | SDL_INIT_JOYSTICK)<0) {
        fprintf(stderr,"Audio / controls: %s\n",SDL_GetError());
        return 1;
    }
    FILE *model=fopen("/etc/model","r");
    char model_name[32]={0};
    if(model) {fgets(model_name,sizeof model_name,model);fclose(model);}
    pro_controls=!strncmp(model_name,"TG4040",6);
    SDL_Joystick *joy = SDL_NumJoysticks() ? SDL_JoystickOpen(0) : NULL;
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
    device = open_relay_output(&want,&got);
    if (!device) {
        fprintf(stderr, "Audio: %s\n", SDL_GetError());
        return 1;
    }
    fprintf(stderr, "Relay build " RELAY_BUILD " ready: %s / %s, %d Hz, %u frames, %d WAV files\n",
            SDL_GetCurrentVideoDriver(), SDL_GetCurrentAudioDriver(), got.freq, got.samples, nsamples);
    mkdir("templates", 0755);
    mkdir("exchange", 0755);
    mkdir("waves", 0755);
    mkdir("banks", 0755);
    ui.modal = HOME;
    ui.homecat = ui.homepos = 0;
    for (int i = 0; i < project_count; i++)
        if (project_slots[i] == ui.slot) ui.homepos = i + 1;
    midi_init(1);
    SDL_PauseAudioDevice(device, 0);
    int hat_key=-1,shift_fx=0,shift_used=0,jog=0;
    uint32_t last_jog=SDL_GetTicks();
    int held = -1, redraw = 1, selectdown = 0, selectused = 0, axisengaged[6] = {0};
    int trigger_down[2]={0};
    uint32_t repeat_at = 0, next = 0;
    while (!ui.quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            int k = -1;
            if (e.type == SDL_QUIT) {
                request_exit();
                redraw = 1;
            }
            if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                k = key(e.key.keysym.sym);
                if (k >= LEFT && k <= DOWN) {
                    held=ui.modal==PERFORM && !ui.fx_tab && !ui.xy?-1:k;
                    repeat_at = SDL_GetTicks() + 300;
                }
            }
            if (e.type == SDL_KEYUP)
                held = -1;
            if (e.type == SDL_JOYBUTTONDOWN) {
                k = rawbutton(e.jbutton.button);
                if(!ui.library_only && k==QUICK_LIVE && !selectdown && (ui.modal==NONE || ui.modal==PERFORM || ui.modal==HOME || ui.modal==FILES)) {
                    shift_fx=1;shift_used=0;k=-1;held=-1;
                } else if (k == SELECT) {
                    selectdown = 1;
                    selectused = 0;
                    k = -1;
                } else if(selectdown && ui.library_only && k!=START) {selectused=1;k=-1;} else if(selectdown && cue_loading()) {selectused=1;k=-1;} else if (selectdown && ui.modal != NONE && ui.modal != HOME &&
                           ui.modal != PERFORM && ui.modal != ROLL &&
                           !(k == X && (ui.modal == STEP_DETAIL || ui.modal == PATTERN_TOOLS || ui.modal == PATTERN_LENGTH))) {
                    selectused = 1;
                    k = -1;
                } else if (selectdown && k == START) {
                    selectused = 1;
                    request_exit();
                    k = -1;
                    redraw = 1;
                } else if (selectdown && k == X) {
                    selectused = 1;
                    SDL_LockAudioDevice(device);
                    undo_edit();
                    SDL_UnlockAudioDevice(device);
                    k = -1;
                    redraw = 1;
                } else if (selectdown && (k == Y || k == A)) {
                    selectused = 1;
                    studio_shortcut(k==Y?MIXER:PROCESS);
                    k = -1;
                    redraw = 1;
                } else if (selectdown && (k == L || k == R || k == B)) {
                    selectused = 1;
                    ui.modal = PERFORM;
                    ui.fx_tab = k == L; ui.xy=0;
                    k = -1;
                    redraw = 1;
                }
            }
            if(e.type==SDL_JOYBUTTONUP || e.type==SDL_KEYUP) {
                int released=e.type==SDL_KEYUP?key(e.key.keysym.sym):rawbutton(e.jbutton.button);
                if(ui.punch || shift_fx) {SDL_LockAudioDevice(device);live_release(released);SDL_UnlockAudioDevice(device);redraw=1;}
                if(released==QUICK_LIVE && shift_fx) {
                    SDL_LockAudioDevice(device);quick_punch_release();SDL_UnlockAudioDevice(device);
                    if(!shift_used) k=QUICK_LIVE;
                    shift_fx=0;redraw=1;
                }
            }
            if (e.type == SDL_JOYBUTTONUP && rawbutton(e.jbutton.button) == SELECT) {
                if (selectdown && !selectused)
                    k = SELECT;
                selectdown = 0;
            }
            if(pro_controls && e.type==SDL_JOYAXISMOTION && (e.jaxis.axis==2 || e.jaxis.axis==5)) {
                int side=e.jaxis.axis==5;
                if(e.jaxis.value>18000 && !trigger_down[side]) {k=side?NEXT_TRACK:PREV_TRACK;trigger_down[side]=1;}
                if(e.jaxis.value<8000) trigger_down[side]=0;
            }
            if (e.type == SDL_JOYAXISMOTION && (ui.modal == PERFORM || quick_punching()) && e.jaxis.axis < 6 &&
                (axisengaged[e.jaxis.axis] || abs(e.jaxis.value) > 5500)) {
                axisengaged[e.jaxis.axis] = abs(e.jaxis.value) > 3500;
                int a = e.jaxis.axis, v = (e.jaxis.value + 32768) * 100 / 65535;
                if (quick_punching() || !ui.fx_tab) {
                    SDL_LockAudioDevice(device);
                    live_axis(a,v);
                    SDL_UnlockAudioDevice(device);
                } else if(a==0) jog=e.jaxis.value;
                redraw = 1;
            }
            if (e.type == SDL_JOYHATMOTION) {
                int h = e.jhat.value;
                k = h & SDL_HAT_UP      ? UP
                    : h & SDL_HAT_DOWN  ? DOWN
                    : h & SDL_HAT_LEFT  ? LEFT
                    : h & SDL_HAT_RIGHT ? RIGHT
                                        : -1;
                if(hat_key!=k && (ui.punch || shift_fx)) {SDL_LockAudioDevice(device);live_release(hat_key);SDL_UnlockAudioDevice(device);redraw=1;}
                hat_key=k;
                if(!shift_fx && selectdown && !ui.library_only && ui.modal==NONE && ui.page==SESSION && (k==LEFT || k==RIGHT || k==DOWN)) {
                    SDL_LockAudioDevice(device);
                    deck_sync();
                    if (k == DOWN) session_stop_clip();
                    else session_clip_switch(k==LEFT?1:2);
                    SDL_UnlockAudioDevice(device);
                    selectused=1; k=-1; redraw=1;
                }
                held = ui.modal==PERFORM && !ui.fx_tab && !ui.xy ? -1 : k;
                repeat_at = SDL_GetTicks() + 300;
            }
            if(!ui.library_only && shift_fx && k>=0) {
                SDL_LockAudioDevice(device);
                int played=quick_punch_key(k);
                SDL_UnlockAudioDevice(device);
                if(played) {shift_used=1;held=-1;k=-1;redraw=1;}
            }
            if (k >= 0) {
                dispatch(k);
                redraw = 1;
            }
        }
        if(live_held() && !quick_punching() && (ui.modal!=PERFORM || ui.fx_tab || ui.xy)) {SDL_LockAudioDevice(device);live_clear();SDL_UnlockAudioDevice(device);}
        if(finish_deck_warm(0)) redraw=1;
        if(poll_cue_load(0)) redraw=1;
        midi_poll();
        uint32_t now = SDL_GetTicks();
        if(ui.modal!=PERFORM || !ui.fx_tab || shift_fx) jog=0;
        SDL_LockAudioDevice(device);
        deck_stick(jog,(int)(now-last_jog));
        SDL_UnlockAudioDevice(device);
        last_jog=now;
        if (ui.modal != PADS && held >= 0 && (int32_t)(now - repeat_at) >= 0) {
            dispatch(held);
            repeat_at = now + 85;
            redraw = 1;
        }
        if (redraw || (int32_t)(now - next) >= 0) {
            Meter m;
            SDL_LockAudioDevice(device);
            deck_sync();
            meters(&m);
            SDL_UnlockAudioDevice(device);
            draw(&m);
            int audition=ui.page==INSTRUMENT && ui.cue_started && now-ui.cue_started<1536;
            next = now + (m.running || audition ? 42 : 150);
            redraw = 0;
        }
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
            }
        }
        SDL_Delay(4);
    }
    if (recording())
        record_stop();
    SDL_PauseAudioDevice(device, 1);
    mic_close();
    midi_close();
    decks_close();
    stats();
    SDL_CloseAudioDevice(device);
    if (joy)
        SDL_JoystickClose(joy);
    release_graphics();
    SDL_DestroyWindow(w);
    free_samples();
    SDL_Quit();
    return 0;
}
