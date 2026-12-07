/* Offline content build. Link against Relay with its application main renamed.
   Run in an empty staging directory containing factory/ and samples/. */
#include "../src/interface.h"
#include "../src/time_fx.h"
#include "../src/library.h"
#include "../src/user_presets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { DNB, LIQUID, BIG_BEAT, GENRES };
typedef struct {
    const char *name, *preset;
    int engine, level, pan, echo, space, parallel;
} Strip;
static const char *const titles[]={"Drum and Bass","Liquid DnB","Big Beat"};
static const int tempos[]={174,172,136};
static const Strip layout[GENRES][TRACKS]={
    [DNB]={
        {"Break cuts","Short splice",SAMPLE,89,50,0,5,16}, {"Kick","Short punch",KICK,73,50,0,0,0},
        {"Snare","Tight whip",SNARE,62,50,0,12,9},{"Hats","Dry pin",HAT,42,60,0,4,0},
        {"Sub","Reed bass",FM,82,50,0,0,0},{"Reese","Twin bass",VECTOR,64,50,0,2,0},
        {"Stab","Resin brass",ANALOG,53,40,21,12,0},{"Keys","Bright clav",DX,46,58,16,10,0},
        {"Kit 707","707 circuit",KIT,60,50,2,10,14},{"Pad","Orbit pad",VECTOR,46,54,7,25,0},
        {"Cut voice","Ghost choir",SAMPLE,55,52,20,16,0},{"Texture","Dust shower",GRANULAR,42,42,18,30,0}
    },
    [LIQUID]={
        {"Brush cuts","Short splice",SAMPLE,88,50,0,13,0},{"Soft kick","Soft felt",KICK,67,50,0,0,0},
        {"Ghost snr","Brush snap",SNARE,52,46,3,19,0},{"Shaker","Loose sand",HAT,46,62,3,9,0},
        {"Sub","Reed bass",FM,82,50,0,0,0},{"Round bass","Round ladder bass",LADDER,56,50,0,3,0},
        {"FM piano","Felt hammer",DX,61,43,13,23,0},{"Warm pad","Polar choir",VECTOR,50,55,10,35,0},
        {"Wire pluck","Nylon mute",PLUCK,51,61,17,19,0},{"Organ","Drawbar glass",DX,49,46,8,17,0},
        {"Vowel","Ghost choir",SAMPLE,53,48,12,30,0},{"Mist","Slow ribbon",GRANULAR,43,60,12,35,0}
    },
    [BIG_BEAT]={
        {"Break cuts","Short splice",SAMPLE,91,50,0,7,23},{"Kick 909","909 club",KIT,66,50,0,0,0},
        {"Room snare","Room crack",SNARE,58,51,0,13,14},{"Open hat","Open cymbal",HAT,44,64,0,8,0},
        {"Sub","Reed bass",FM,74,50,0,0,0},{"Riff","Dry acid",LADDER,77,50,5,4,15},
        {"Rave stab","Split saw",VECTOR,60,44,23,10,13},{"Metal FM","Steel bell",FM,48,61,12,14,0},
        {"Kit Linn","Linn dry",KIT,64,50,0,9,16},{"Wire riff","Steel bridge",PLUCK,62,40,10,8,21},
        {"Shout key","Ghost choir",SAMPLE,60,50,20,13,13},{"Reverse","Rewind mist",GRANULAR,54,57,23,22,0}
    }
};
static Project build, loaded;
static void require(int ok,const char *why) {
    if(!ok) {fprintf(stderr,"Content check failed: %s\n",why);exit(1);}
}
static int find_preset(int engine,const char *name) {
    int ids[32],n=engine_presets(engine,ids);
    for(int i=0;i<n;i++) if(!strcmp(name,preset_name(ids[i]))) return ids[i];
    fprintf(stderr,"Unknown preset: %s\n",name);exit(1);
}
static void reese(Project *p,int slot) {
    /* Two independent saw oscillators. Keep sub energy on its own mono lane. */
    Sound *s=&p->sound[slot];
    for(int o=0;o<2;o++) {
        WaveBank *w=&s->osc[o];w->frames=1;
        strcpy(w->name,"Reese saw");
        for(int i=0;i<WTSIZE;i++) {
            int16_t sample=(int16_t)(-30000+60000*i/(WTSIZE-1));
            memcpy(w->pcm[0][i],&sample,2);
        }
    }
    s->sub=0;s->unison=2;s->detune=19;s->warp=0;s->blend=50;s->lfo_depth=0;
    p->patch[slot].shape=39;p->patch[slot].cutoff=58;p->patch[slot].sustain=89;
    p->modulation[slot]=(VoiceMod){.rate=18,.cutoff=19};
    p->mono[slot]=1;mark_preset_edit(p,slot);
}
static void make_setup(Project *p,int g) {
    make_template(p,SETUP_EMPTY);p->bpm=tempos[g];
    snprintf(p->name,sizeof p->name,"%s",titles[g]);
    for(int t=0;t<TRACKS;t++) {
        const Strip *ch=&layout[g][t];
        load_preset(p,t,find_preset(ch->engine,ch->preset));
        require(strlen(ch->name)<sizeof p->lane_name[t],"track name width");
        strcpy(p->lane_name[t],ch->name);
        Track *track=&p->track[t];track->level=ch->level;track->pan=ch->pan;
        track->aux[0]=ch->echo;track->aux[1]=ch->space;p->send_cd[t][0]=ch->parallel;
    }
    strcpy(p->patch[0].sample,g==LIQUID?"Relay Brush Cuts.wav":"Relay Room Cuts.wav");
    p->patch[0].sample_start=0;p->sample_opts[0].end=100;p->sample_opts[0].root=60;
    p->sample_opts[0].reverse=p->sample_opts[0].loop=0;
    p->sample_edit[0]=SAMPLE_EDIT_DEFAULT;p->sample_edit[0].mode=SAMPLE_SLICES;p->sample_edit[0].slices=3;
    p->sample_edit[0].tune=g==BIG_BEAT?22:24;
    p->patch[0].attack=0;p->patch[0].sustain=100;p->patch[0].cutoff=100;p->patch[0].resonance=0;
    p->modulation[0]=(VoiceMod){0};mark_preset_edit(p,0);
    p->patch[4].shape=0;p->patch[4].attack=2;p->patch[4].sustain=100;p->patch[4].release=10;
    p->modulation[4]=(VoiceMod){0};p->mono[4]=1;mark_preset_edit(p,4);
    if(g==DNB) reese(p,5);
    p->delaytype=g==DNB?STEREO:TAPE;p->division=g==DNB?2:3;p->feedback=g==LIQUID?29:39;
    p->damping=g==BIG_BEAT?69:54;p->return_a=43;
    p->bus_time[1].space=g==LIQUID?CHAMBER_SPACE:g==DNB?PLATE_SPACE:ROOM_SPACE;
    time_load(time_view(p,0,0,1),g==DNB?1:0);p->return_b=g==LIQUID?54:42;
    if(g!=LIQUID) {
        p->returns[2]=(Insert){g==DNB?COMP:DRIVE,g==DNB?78:67,50};
        p->return_character[2]=g==DNB?76:58;p->return_tone[2]=49;p->return_release[2]=36;
    }
    clear_performance(p);
}
static float test_lane(int t,int note) {
    reset_transport();reset_master_history();midi_note(t,note,110);
    float peak=0,lr[1024];
    for(int i=0;i<22;i++) {
        render(lr,512);
        for(int j=0;j<1024;j++) {require(isfinite(lr[j]),"finite PCM");peak=fmaxf(peak,fabsf(lr[j]));}
    }
    return peak;
}
static void verify_setup(int g) {
    char error[104];
    require(valid(&loaded) && loaded.bpm==tempos[g] && !memcmp(&loaded,&build,sizeof loaded),"project round trip");
    for(int s=0;s<SCENES;s++) for(int t=0;t<TRACKS;t++)
        require(!loaded.clip[s][t].length,"blank clip");
    require(prepare_project_samples(&loaded,error,sizeof error),error);
    song=loaded;
    for(int i=0;i<16;i++) require(test_lane(0,60+i)>.002f,"audible slice");
    for(int t=1;t<TRACKS;t++) {
        int type=song.patch[t].type;
        int key=type==KIT || type==KICK ?36 : t==4||t==5?40:60;
        float peak=test_lane(t,key);
        if(peak<.0005f) fprintf(stderr,"Quiet lane %s / %s: %.8f\n",titles[g],layout[g][t].name,peak);
        require(peak>.0005f,"audible lane");
    }
}
/* Musical audition is a separate in-memory project. The saved template stays empty. */
static void note(int scene,int t,int row,int n,int vel,int length,int late) {
    if(t==0) n=60+(const int[]){0,2,3,5,7,8,10,12}[n-60];
    Step hit={(uint8_t)n,(uint8_t)vel,87,100,1,0};
    Clip *c=&song.clip[scene][t];c->length=64;c->patch=t;
    require(overdub_note(&song,t,scene,row,hit),"audition note");
    int member=0;
    if(c->steps[row].note!=n) {
        while(member<3 && song.chord[scene][t][row][member]!=n) member++;
        member++;
    }
    song.lengths[scene][t][row][member]=length;
    song.timing[scene][t][row]=late;
}
static void audition_pattern(int g) {
    const int roots[GENRES][4]={{29,29,32,27},{34,30,37,32},{28,28,31,26}};
    const int minor7[]={0,3,7,10},major7[]={0,4,7,11};
    for(int s=0;s<2;s++) for(int bar=0;bar<4;bar++) for(int i=0;i<16;i++) {
        int r=bar*16+i, root=roots[g][bar];
        int kick=(i==0 || i==(g==BIG_BEAT?7:10) || (bar%2 && i==13));
        int back=i==4 || i==12;
        if(kick) {note(s,0,r,60,105,1,0);note(s,1,r,36,i?83:103,1,0);}
        if(back) {note(s,0,r,61,i==4?113:122,1,g==LIQUID?1:0);note(s,2,r,49,83,1,0);}
        if(i%2==0) note(s,3,r,g==LIQUID?74:79,i%4?84:58,1,i%4?1:0);
        if(i==3 || i==9 || (bar%2 && i==15))
            note(s,0,r,63,bar%2?70:52,1,g==BIG_BEAT?3:2);
        if(i==6 || i==14) note(s,0,r,(bar==3 && i==14)?67:65,bar==3?89:57,1,1);
        if(i==0 || i==(g==BIG_BEAT?7:10)) note(s,4,r,root,i?92:109,i?3:6,0);
        if(g==LIQUID) {
            if(i==0 || (s && i==10)) {
                const int *ch=bar==1 || bar==2 ? major7 : minor7;
                for(int k=0;k<4;k++) note(s,6,r,root+24+ch[k],92-k*6,i?4:8,1);
                if(s) for(int k=0;k<3;k++) note(s,7,r,root+24+ch[k],72-k*5,10,0);
            }
            if(i==7 || i==14) note(s,5,r,root+12+(i==14?7:0),70,2,1);
            if(s && (i==3 || i==11)) note(s,8,r,root+36+(i==3?7:10),76,2,2);
        } else {
            if(i==2 || i==7 || i==11 || (s && i==14))
                note(s,5,r,root+12+(i==11?7:i==14?10:0),s?110:91,i==2?3:2,0);
            if((s || bar==3) && (i==1 || i==9)) {
                note(s,6,r,root+24,99,2,0);note(s,6,r,root+31,87,2,0);
            }
            if(s && i==6) note(s,7,r,root+36+3,78,2,2);
            if(s && (i==5 || i==15)) note(s,8,r,i==5?39:51,74,1,1);
        }
        if(s && bar==3 && i==15) note(s,10,r,55,96,3,0);
        if(s && bar==2 && i==0) note(s,11,r,57,71,12,0);
    }
    song.arrange=1;song.order_length=2;song.order[0]=0;song.order[1]=1;song.bars[0]=song.bars[1]=4;
}
static void audition(int g) {
    song=loaded;audition_pattern(g);reset_transport();reset_master_history();
    require(record_start(),"start audition WAV");scene_launch(0);
    const int total=(int)lround(SR*60.*32/song.bpm);
    float peak=0,lr[1024];double energy=0;
    for(int offset=0;offset<total;offset+=512) {
        int n=total-offset<512?total-offset:512;render(lr,n);
        for(int i=0;i<n;i++) {
            float fade=fminf(1,(total-offset-i)/2400.f);
            for(int c=0;c<2;c++) {
                lr[i*2+c]*=fade;peak=fmaxf(peak,fabsf(lr[i*2+c]));energy+=lr[i*2+c]*lr[i*2+c];
            }
        }
        capture_block(lr,n);SDL_Delay(1);
    }
    const char *path=record_stop();
    require(!record_failed() && peak>.025f && isfinite(energy),"audible recording");
    printf("%s: %s, %.3f peak, %.4f RMS, %d frames\n",titles[g],path,peak,sqrt(energy/(total*2)),total);
}
static void check_in_browser(int g) {
    stage_home();ui.homepos=0;input(A);
    for(int i=0;i<SETUP_DNB+g;i++) input(DOWN);
    input(A);
    require(ui.modal==NONE && ui.loadedslot<0 && !ui.dirty && song.bpm==tempos[g],"open from browser");
    require(!strcmp(song.name,"Untitled") && !song.clip[0][0].length,"new empty project");
    const int keys[]={LEFT,DOWN,UP,RIGHT,B,A,Y,X};
    ui.modal=PADS;ui.octave=4;
    for(int i=0;i<8;i++) {
        reset_transport();reset_master_history();input(keys[i]);
        float peak=0,lr[1024];
        for(int b=0;b<4;b++) {
            render(lr,512);
            for(int j=0;j<1024;j++) peak=fmaxf(peak,fabsf(lr[j]));
        }
        require(peak>.002f,"hardware pad triggers its assigned slice");
    }
    ui.modal=NONE;
    printf("OPEN Factory template: %s, %d BPM, independent empty project, all eight mapped pads audible\n",titles[g],song.bpm);
}
static void stage_sounds(void) {
    const char *const names[]={"Night Motor","Rubber Slide","Felt and Glass"};
    const int engines[]={VECTOR,LADDER,SAMPLE};
    float out[1024];
    require(record_start(),"start instrument demo");
    for(int i=0;i<3;i++) {
        make_setup(&song,(int[]){DNB,BIG_BEAT,LIQUID}[i]);
        int slot=i==2?0:5;
        if(i==0) {
            song.play[slot].width=82;song.sound[slot].unison=4;song.sound[slot].detune=32;
            song.patch[slot].attack=1;song.patch[slot].cutoff=65;
            song.sound[slot].osc[0].frames=2;
            for(int j=0;j<WTSIZE;j++) {
                float phase=(float)j/WTSIZE;
                int16_t hollow=(int16_t)(24000*(1-4*fabsf(phase-.5f)));
                memcpy(song.sound[slot].osc[0].pcm[1][j],&hollow,2);
            }
            song.play[slot].wt_env=85;song.play[slot].wt_decay=51;
        } else if(i==1) {
            song.play[slot].legato=1;song.play[slot].glide=38;
            song.patch[slot].cutoff=56;song.patch[slot].resonance=51;
        } else {
            load_preset(&song,slot,find_preset(SAMPLE,"Dry key"));
            song.play[slot].keymap=1;song.patch[slot].sample_start=0;
            song.sample_opts[slot].end=100;song.sample_opts[slot].reverse=song.sample_opts[slot].loop=0;
            strcpy(song.patch[slot].sample,factory_sources[1]);
            SampleZone *z=&song.play[slot].zone[0];
            z->root=60;z->split=89;
            strcpy(z->wav[0],factory_sources[1]);strcpy(z->wav[1],factory_sources[2]);
            song.patch[slot].attack=1;song.patch[slot].release=32;song.patch[slot].cutoff=82;
        }
        song.track[0].patch=slot;song.track[0].pan=50;song.track[0].level=83;
        song.track[0].aux[0]=song.track[0].aux[1]=song.send_cd[0][0]=song.send_cd[0][1]=0;
        song.track[0].free_mode=0;
        char error[128];require(prepare_project_samples(&song,error,sizeof error),"prepare content");
        reset_transport();reset_master_history();
        require(user_store(&song,slot,names[i],0),"publish instrument preset");
        user_index(engines[i]);require(user_select(engines[i],user_find(names[i])),"reopen preset");
        static const int melody[3][8]={{36,43,38,46,41,43,39,36},{43,46,55,53,48,50,46,43},{60,63,67,70,60,63,67,70}};
        int previous=0;
        for(int n=0;n<8;n++) {
            int note=melody[i][n];midi_note(0,note,i==2?(n<4?69:107):107);
            if(previous && previous!=note) midi_note(0,previous,0);
            for(int block=0;block<42;block++) {
                if(block==32 && (i!=1 || n==3 || n==7)) midi_note(0,note,0);
                render(out,512);capture_block(out,512);
            }
            previous=note;
        }
        midi_note(0,previous,0);
        for(int block=0;block<32;block++) {render(out,512);capture_block(out,512);}
    }
    const char *path=record_stop();require(!record_failed(),"finish instrument demo");
    printf("Three instrument excerpts: %s\n",path);
}
int main(int argc,char **argv) {
    if(argc==4 && !strcmp(argv[1],"--render-user")) return render_user_file(argv[2],argv[3])?0:2;
    require(!SDL_Init(SDL_INIT_TIMER),"initialize timer");
    require(load_factory_sources(),"factory instruments");engine_init();
    if(argc==2 && !strcmp(argv[1],"--stage-sounds")) {
        stage_sounds();decks_close();free_samples();SDL_Quit();return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--check-installed")) {
        for(int g=0;g<GENRES;g++) check_in_browser(g);
        decks_close();free_samples();SDL_Quit();return 0;
    }
    require(argc==1,"unknown option");
    for(int g=0;g<GENRES;g++) {
        mkdir("factory/templates",0755);
        char path[128];snprintf(path,sizeof path,"factory/templates/%s.rlt",titles[g]);
        require(access(path,F_OK)!=0,"template target already exists");
        make_setup(&build,g);
        require(write_file(path,&build) && read_file(path,&loaded),"write and read factory template");
        verify_setup(g);audition(g);
    }
    decks_close();free_samples();SDL_Quit();return 0;
}
