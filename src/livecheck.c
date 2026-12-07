#include "interface.h"
#include "library.h"
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(expr) do { if(!(expr)) {fprintf(stderr,"Live check failed at %d: %s\n",__LINE__,#expr);return 0;} } while(0)
static Project first, second, third;

static float render_peak(int blocks) {
    float audio[1024], peak=0;
    for(int i=0;i<blocks;i++) {
        render(audio,512);
        for(int j=0;j<1024;j++) peak=fmaxf(peak,fabsf(audio[j]));
    }
    return peak;
}
static int complete_fade(void) {
    int from=deck_id();
    deck_manual(100);
    for(int i=0;i<800 && deck_id()==from;i++) render_peak(1);
    deck_sync();
    return deck_id()!=from;
}
static int make_wavs(void) {
    /* Independent 48 kHz mono RIFF fixture, indexed under 49 distinct names. */
    uint8_t header[44]={'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',
        16,0,0,0,1,0,1,0,128,187,0,0,0,119,1,0,2,0,16,0,'d','a','t','a'};
    uint32_t bytes=16000, riff=bytes+36;
    memcpy(header+4,&riff,4);memcpy(header+40,&bytes,4);
    CHECK(!mkdir("samples",0755));
    FILE *f=fopen("samples/01.wav","wb");CHECK(f);
    CHECK(fwrite(header,1,sizeof header,f)==sizeof header);
    for(int i=0;i<8000;i++) {int16_t s=14000*sinf(i*.0576f);CHECK(fwrite(&s,2,1,f)==1);}
    CHECK(!fclose(f));
    for(int i=2;i<=49;i++) {
        char path[32];snprintf(path,sizeof path,"samples/%02d.wav",i);CHECK(!link("samples/01.wav",path));
    }
    return 1;
}
/* Invoked by a fresh executable with a test-only working directory. */
int livecheck_reopen(void) {
    CHECK(read_slot(0,&first) && first.patch[0].cutoff==82);
    CHECK(read_slot(1,&second) && second.track[0].level==72);
    stage_home();CHECK(has_drafts);
    for(int i=0;i<project_count+1;i++) input(DOWN);
    input(A);CHECK(browse_kind==BROWSE_DRAFT && nentries==2);
    input(A);
    CHECK(ui.modal==NONE && ui.loadedslot==-1 && ui.dirty && song.patch[0].cutoff==17);
    stage_home();
    for(int i=0;i<project_count+1;i++) input(DOWN);
    input(A);input(DOWN);input(A);input(A);
    CHECK(ui.modal==NONE && ui.loadedslot==-1 && song.track[0].level==33);
    puts("PASS fresh process: Projects > Live drafts reopened both edits; original A/B slots match.");
    return 1;
}
static int check_projects(void) {
    CHECK(load_factory_sources() && make_wavs());
    scan_samples();
    int id=sample_by_name("49.wav");
    CHECK(id>=0 && !samples[id].pcm);
    make_template(&first,SETUP_EMPTY);
    strcpy(first.name,"A");
    first.patch[0]=(Patch){.type=SAMPLE,.tone=100,.sustain=100,.cutoff=82};
    first.sample_opts[0].root=60;first.sample_opts[0].end=100;
    first.clip[0][0].length=16;
    for(int i=0;i<16;i++) first.clip[0][0].steps[i]=(Step){60,110,90,100,1,0};
    strcpy(first.patch[0].sample,"01.wav");
    second=first;strcpy(second.name,"B");strcpy(second.patch[0].sample,"49.wav");second.track[0].level=72;
    third=first;strcpy(third.name,"C");
    CHECK(save_slot(0,&first) && save_slot(1,&second) && save_slot(2,&third));
    engine_init();
    CHECK(new_session(&first,0));scene_launch(0);
    CHECK(render_peak(12)>.005f);
    CHECK(deck_cue(&second,1) && samples[id].pcm);
    strcpy(third.patch[0].sample,"absent.wav");
    CHECK(!deck_cue(&third,2) && strstr(ui.message,"absent.wav"));
    CHECK(deck_state()==1 && !strcmp(deck_title(),"B"));
    Meter meter;meters(&meter);CHECK(meter.running && render_peak(12)>.005f);
    CHECK(!new_session(&third,2) && !strcmp(song.name,"A"));
    strcpy(third.patch[0].sample,"01.wav");
    song.patch[0].cutoff=17;ui.dirty=1;
    CHECK(complete_fade() && ui.loadedslot==1);
    reset_master_history();
    float peak=render_peak(24);
    CHECK(peak>.005f);
    printf("PASS 49th WAV on deck B, peak %.6f; failed cue named absent.wav and kept A playing and B cued.\n",peak);
    song.track[0].level=33;ui.dirty=1;
    CHECK(deck_cue(&third,2) && complete_fade() && ui.loadedslot==2 && finish_live_draft());
    fflush(NULL);
    pid_t child=fork();
    CHECK(child>=0);
    if(child==0) {execl("/proc/self/exe","relay","--livecheck-reopen",(char *)NULL);_exit(125);}
    int status=0;CHECK(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
    for(int i=3;i<32;i++) CHECK(save_slot(i,&third));
    Uint64 clock=SDL_GetPerformanceCounter(),hz=SDL_GetPerformanceFrequency();
    library_refresh();
    double cold=(SDL_GetPerformanceCounter()-clock)*1000./hz;
    double warm[9];
    for(int i=0;i<9;i++) {
        clock=SDL_GetPerformanceCounter();library_refresh();CHECK(project_count==32);
        warm[i]=(SDL_GetPerformanceCounter()-clock)*1000./hz;
    }
    for(int i=0;i<9;i++) for(int j=i+1;j<9;j++) if(warm[j]<warm[i]) {double t=warm[j];warm[j]=warm[i];warm[i]=t;}
    printf("Projects, 32 slots: first index %.3f ms, cached median %.3f ms, max %.3f ms.\n",cold,warm[4],warm[8]);
    second.bpm=159;
    CHECK(save_slot(1,&second));library_refresh();CHECK(library_bpm[1]==159);
    CHECK(trash_project(1));library_refresh();CHECK(project_count==31 && !library_slots[1][0]);
    CHECK(browser_start(BROWSE_DELETED,0) && restore_selected_project()==1);library_refresh();
    CHECK(project_count==32 && library_bpm[1]==159);
    make_template(&first,SETUP_EMPTY);first.track[0].patch=0;first.patch[0].type=KIT;first.kit[0]=3;
    first.clip[0][0].length=16;
    CHECK(overdub_note(&first,0,0,0,(Step){36,110,90,100,2,0}));
    CHECK(overdub_note(&first,0,0,0,(Step){42,25,90,100,2,0}));
    CHECK(new_session(&first,0));open_roll();ui.rollnote=42;
    input(Y);input(Y);input(RIGHT);
    CHECK(song.chord_velocity[0][0][0][0]==26 && song.clip[0][0].steps[0].vel==110);
    undo_edit();
    CHECK(song.chord_velocity[0][0][0][0]==25);
    CHECK(save_slot(0,&song) && read_slot(0,&second) && second.chord_velocity[0][0][0][0]==25);
    input(A);ui.rollnote=36;input(A);
    CHECK(!song.clip[0][0].steps[0].note);
    CHECK(new_session(&second,0));open_roll();ui.rollnote=36;input(A);
    CHECK(song.clip[0][0].steps[0].note==42 && song.clip[0][0].steps[0].vel==25);
    first.bpm=120;
    CHECK(new_session(&first,0));scene_launch(0);render_peak(1);
    CHECK(deck_cue(&second,1));deck_cut();
    float audio[1024];
    for(int i=0;i<186;i++) render(audio,512);
    render(audio,256);
    CHECK(deck_state()==2);
    render(audio,512);render(audio,63);CHECK(deck_state()==3);
    render(audio,1);deck_sync();CHECK(deck_state()==0 && ui.loadedslot==1);
    puts("PASS cut waits for the next bar and completes its 576-frame ramp at 48 kHz.");
    puts("PASS 808 kick 110 + hat 25, roll velocity edit and undo, save/reopen, note promotion.");
    decks_close();
    return 1;
}
int livecheck(void) {
    char original[512],factory[1024],dir[]="/tmp/relay-livecheck-XXXXXX";
    CHECK(getcwd(original,sizeof original) && realpath("factory",factory));
    CHECK(mkdtemp(dir) && !chdir(dir) && !symlink(factory,"factory"));
    int ok=check_projects();
    /* All test-owned assets live below the private directory. */
    for(int i=0;i<32;i++) {char p[64];slot_path(p,i);unlink(p);}
    for(int i=1;i<=49;i++) {char p[32];snprintf(p,sizeof p,"samples/%02d.wav",i);unlink(p);}
    unlink("projects/drafts/A - set 01.rly");unlink("projects/drafts/B - set 02.rly");
    unlink("projects/deleted/B - 159 BPM.rly");unlink("factory");
    rmdir("projects/drafts");rmdir("projects/deleted");rmdir("projects");rmdir("samples");
    chdir(original);rmdir(dir);
    return ok;
}

typedef struct {
    unsigned command,seen,blocks,late,edges,fading;
    Uint64 pressed,submitted,previous_callback;
    double lock_max,work_max,callback_max,gap_max,edge_ms[380];
    double slowest,edge_max;
    float peak;
} PerformanceProbe;
static void performance_audio(void *arg,Uint8 *stream,int bytes) {
    PerformanceProbe *p=arg;
    Uint64 now=SDL_GetPerformanceCounter(),hz=SDL_GetPerformanceFrequency();
    if(p->previous_callback)p->gap_max=fmax(p->gap_max,(now-p->previous_callback)*1000./hz);
    p->previous_callback=now;
    if(p->seen!=p->command) {
        p->callback_max=fmax(p->callback_max,(now-p->submitted)*1000./hz);
        if(p->edges<380)p->edge_ms[p->edges]=(now-p->pressed)*1000./hz;
        p->edge_max=fmax(p->edge_max,(now-p->pressed)*1000./hz);
        p->edges++;p->seen=p->command;
    }
    int frames=bytes/(2*sizeof(float));
    render((float *)stream,frames);
    if(deck_state()==3) p->fading++;
    double cost=(SDL_GetPerformanceCounter()-now)*1000./hz;
    p->slowest=fmax(p->slowest,cost);p->late+=cost>frames*1000./SR;p->blocks++;
    for(int i=0;i<frames*2;i++) p->peak=fmaxf(p->peak,fabsf(((float *)stream)[i]));
    memset(stream,0,bytes);
}
static int perform_edges(PerformanceProbe *p,int edges) {
    const int keys[]={UP,RIGHT,DOWN,LEFT,X,Y};
    for(int i=0;i<edges;i++) {
        poll_cue_load(0);finish_deck_warm(0);
        Uint64 start=SDL_GetPerformanceCounter();
        SDL_LockAudioDevice(device);
        Uint64 acquired=SDL_GetPerformanceCounter();
        deck_sync();
        int ok=1;
        if(i%2) {quick_punch_release();ok=!live_held() && !master_y;}
        else {
            ok=quick_punch_key(keys[(i/2)%6]) && live_held() && master_y>0;
        }
        unsigned next=++p->command;
        p->pressed=start;p->submitted=SDL_GetPerformanceCounter();
        double ms=1000./SDL_GetPerformanceFrequency();
        p->lock_max=fmax(p->lock_max,(acquired-start)*ms);
        p->work_max=fmax(p->work_max,(p->submitted-acquired)*ms);
        SDL_UnlockAudioDevice(device);
        CHECK(ok);
        for(int j=0;j<150;j++) {
            SDL_LockAudioDevice(device);int done=p->seen==next;SDL_UnlockAudioDevice(device);
            if(done) break;
            SDL_Delay(1);
        }
        SDL_LockAudioDevice(device);int seen=p->seen==next;SDL_UnlockAudioDevice(device);CHECK(seen);
    }
    return 1;
}
static int wait_cued(void) {
    for(int j=0;j<500;j++) {
        poll_cue_load(0);finish_deck_warm(0);
        SDL_LockAudioDevice(device);int state=deck_state();SDL_UnlockAudioDevice(device);
        if(state==1) return 1;
        SDL_Delay(4);
    }
    return 0;
}
static int compare_latency(const void *a,const void *b) {double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
int performance_check(void) {
    char dir[]="/tmp/relay-performance-XXXXXX",original[512];
    CHECK(getcwd(original,sizeof original) && mkdtemp(dir) && !chdir(dir));
    CHECK(SDL_Init(SDL_INIT_TIMER|SDL_INIT_AUDIO)==0);
    demo(&first);first.bpm=200;strcpy(first.name,"Stage A");
    second=first;second.bpm=170;strcpy(second.name,"Stage B");
    CHECK(save_slot(0,&first) && save_slot(1,&second));
    engine_init();CHECK(new_session(&first,0));scene_launch(0);
    PerformanceProbe p={0};
    SDL_AudioSpec want={0};
    want.freq=SR;want.channels=2;want.format=AUDIO_F32SYS;want.samples=512;
    want.callback=performance_audio;want.userdata=&p;
    device=open_relay_output(&want,NULL);CHECK(device);
    SDL_PauseAudioDevice(device,0);
    SDL_LockAudioDevice(device);stage_home();ui.homepos=2;input(Y);SDL_UnlockAudioDevice(device);
    CHECK(cue_loading() && perform_edges(&p,24) && wait_cued());
    SDL_LockAudioDevice(device);ui.fadebars=1;input(A);SDL_UnlockAudioDevice(device);
    CHECK(perform_edges(&p,160));
    /* All punch keys release to dry even as the active project changes. */
    for(int j=0;j<450;j++) {
        SDL_LockAudioDevice(device);deck_sync();int b=ui.loadedslot==1;SDL_UnlockAudioDevice(device);
        if(b)break;
        SDL_Delay(4);
    }
    SDL_LockAudioDevice(device);int arrived=ui.loadedslot==1 && !master_y;
    stage_home();ui.homepos=1;input(Y);SDL_UnlockAudioDevice(device);CHECK(arrived && wait_cued());
    SDL_LockAudioDevice(device);
    for(int i=0;i<20;i++) deck_stick(26000,16);
    int target=deck_fader_target();
    for(int i=0;i<300;i++) deck_stick(0,16);
    int parked=target==deck_fader_target() && target>5 && target<80;
    SDL_UnlockAudioDevice(device);
    CHECK(parked && perform_edges(&p,160));
    SDL_LockAudioDevice(device);int held=abs(deck_percent()-target)<=1;input(X);SDL_UnlockAudioDevice(device);CHECK(held);
    CHECK(perform_edges(&p,36));
    SDL_PauseAudioDevice(device,1);
    CHECK(deck_state()==0 && ui.loadedslot==1 && !master_y && p.peak>.001f && p.fading>30 && p.edges==380);
    qsort(p.edge_ms,p.edges,sizeof p.edge_ms[0],compare_latency);
    printf("Punch ms: median %.3f, p95 %.3f, max %.3f. Max lock wait %.3f, edit %.3f, next callback %.3f, callback gap %.3f.\n",
           p.edge_ms[p.edges/2],p.edge_ms[(p.edges*95+99)/100-1],p.edge_max,p.lock_max,p.work_max,p.callback_max,p.gap_max);
    printf("PASS hardware performance: %u punch press/release edges during background cue, auto and manual fades; command to first audio callback max %.3f ms.\n",p.edges,p.edge_max);
    printf("PASS deck handoff A to B and manual return from %d%% to B; %u mixed-deck blocks, render max %.3f ms, over deadline %u/%u.\n",target,p.fading,p.slowest,p.late,p.blocks);
    SDL_CloseAudioDevice(device);device=0;decks_close();SDL_Quit();
    unlink("projects/session-01.rly");unlink("projects/session-02.rly");rmdir("projects");chdir(original);rmdir(dir);
    return 1;
}
