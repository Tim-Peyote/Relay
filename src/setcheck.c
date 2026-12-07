#include "interface.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <stdlib.h>

// Same set and recorder in accelerated PCM mode and real hardware callback mode.
typedef struct {int frames,blocks,late,invalid;double slowest;float peak;} SetProbe;
enum { SET_FRAMES=30*60*SR };
static void set_audio(void *arg,Uint8 *stream,int size) {
    SetProbe *p=arg;
    int count=bound(SET_FRAMES-p->frames,0,size/(2*sizeof(float)));
    if(count){
        float *pcm=(float *)stream;Uint64 now=SDL_GetPerformanceCounter();
        render(pcm,count);capture_block(pcm,count);
        for(int i=0;i<2*count;i++){if(!isfinite(pcm[i]))p->invalid=1;p->peak=fmaxf(p->peak,fabsf(pcm[i]));}
        double ms=(SDL_GetPerformanceCounter()-now)*1000./SDL_GetPerformanceFrequency();
        p->frames+=count;p->blocks++;p->late+=ms>count*1000./SR;p->slowest=fmax(p->slowest,ms);
    }
    memset(stream,0,size);
}
int setcheck(int realtime) {
    static Project a,b,reopened;SetProbe p={0};int ok=0,engine=0,transitions=0,held=0;
    char cwd[4096],dir[]=".relay-soak-XXXXXX";struct statvfs fs;
    if(!getcwd(cwd,sizeof cwd)||statvfs(".",&fs)||((uint64_t)fs.f_bavail*fs.f_frsize<((uint64_t)SET_FRAMES*4+16000000) && fs.f_blocks))return 0;
    if(!mkdtemp(dir)||chdir(dir))return 0;
    if(SDL_Init(SDL_INIT_TIMER|(realtime?SDL_INIT_AUDIO:0))<0)goto done;
    demo(&a);
    for(int t=0;t<TRACKS;t++){
        Clip *c=&a.clip[0][t];c->length=16;
        if(!c->steps[t].note)c->steps[t]=(Step){48+t,82,70,100,1,0};
        a.track[t].aux[0]=27;a.track[t].aux[1]=19;
    }
    b=a;b.bpm=155;strcpy(b.name,"Incoming");
    if(!save_slot(0,&a)||!save_slot(1,&b))goto done;
    engine_init();engine=1;
    if(!new_session(&a,0))goto done;
    scene_launch(0);
    if(realtime){
        SDL_AudioSpec want={0};want.freq=SR;want.channels=2;want.format=AUDIO_F32SYS;want.samples=512;
        want.callback=set_audio;want.userdata=&p;device=open_relay_output(&want,NULL);if(!device)goto done;
    }
    if(!record_start())goto done;
    if(realtime)SDL_PauseAudioDevice(device,0);
    float samples[1024];int last=-1,previous=deck_id();
    for(;;){
        if(!realtime)set_audio(&p,(Uint8*)samples,sizeof samples);
        if(realtime)SDL_LockAudioDevice(device);
        int sec=p.frames/SR,done=p.frames>=SET_FRAMES;
        deck_sync();
        if(deck_id()!=previous){transitions++;previous=deck_id();}
        if(!done && sec!=last){
            int phase=sec%60;
            if(phase==20 && !deck_state()){
                int slot=ui.loadedslot==1?0:1;
                if(realtime)SDL_UnlockAudioDevice(device);
                int loaded=read_slot(slot,&reopened);
                if(realtime)SDL_LockAudioDevice(device);
                if(!loaded||!deck_cue(&reopened,slot))p.invalid=1;
            }
            if(phase>=25 && phase<=35 && deck_state()){
                if(sec/60%2)deck_manual((phase-25)*10);
                else if(phase==25)deck_go(2);
            }
            if(held){quick_punch_release();held=0;}
            if(sec%7==3){quick_punch_key((int[]){UP,RIGHT,DOWN,LEFT,X,Y}[(sec/7)%6]);held=1;}
            last=sec;
        }
        if(realtime)SDL_UnlockAudioDevice(device);
        if(done||record_failed())break;
        finish_deck_warm(0);
        if(realtime)SDL_Delay(10);
    }
    if(realtime)SDL_PauseAudioDevice(device,1);
    quick_punch_release();
    const char *path=record_stop();struct stat st;
    ok=!p.invalid && !record_failed() && p.frames==SET_FRAMES && p.peak>.001f && transitions==30 &&
       !stat(path,&st) && st.st_size==44+(off_t)p.frames*4 &&
       read_slot(0,&reopened) && !memcmp(&a,&reopened,sizeof a) &&
       read_slot(1,&reopened) && !memcmp(&b,&reopened,sizeof b);
    printf("%s %s set: %d frames, %d deck handovers, peak %.3f, max render %.3f ms, %d/%d late. 12 tracks and stereo master recording.\n",
           ok?"PASS":"FAIL",realtime?"hardware":"offline",p.frames,transitions,p.peak,p.slowest,p.late,p.blocks);
    if(*path)unlink(path);
done:
    if(recording())record_stop();
    if(device){SDL_CloseAudioDevice(device);device=0;}if(engine)decks_close();SDL_Quit();
    unlink("projects/session-01.rly");unlink("projects/session-02.rly");unlink("projects/last-slot");
    rmdir("projects");rmdir("recordings");chdir(cwd);rmdir(dir);
    return ok;
}
