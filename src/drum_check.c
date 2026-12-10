#include "interface.h"
#include "user_presets.h"
#include <fcntl.h>
#include <math.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

/* Play the same notes through the normal mixer in both versions. All sends
   are down, so a long tail or room sound here belongs to the instrument. */
static const int keys[3]={36,50,76};
static float pcm[1024];

static void dry_patch(int track,int id) {
    load_preset(&song,track,id);
    song.track[track].level=72;
    song.track[track].aux[0]=song.track[track].aux[1]=0;
}

static int measure_hit(int engine,int id,int velocity,double *rms) {
    reset_transport();reset_master_history();
    midi_note(0,keys[engine-KICK],velocity);
    double peak=0,energy=0,delta=0,previous=0,windows[200]={0};
    for(int pos=0;pos<SR*2;pos+=480) {
        render(pcm,480);
        for(int i=0;i<480;i++) {
            double x=.5*(pcm[2*i]+pcm[2*i+1]);
            if(!isfinite(x)) return 0;
            windows[pos/480]+=x*x;energy+=x*x;
            delta+=(x-previous)*(x-previous);previous=x;
            peak=fmax(peak,fabs(x));
        }
    }
    double strongest=0;
    for(int i=0;i<200;i++) strongest=fmax(strongest,windows[i]);
    int last=199;
    while(last>0 && windows[last]<strongest*.001) last--;
    *rms=sqrt(strongest/480);
    printf("DRUM %s|%s|%d|%.2f|%.2f|%d|%.4f\n",engines[engine],preset_name(id),
           velocity,20*log10(fmax(peak,1e-12)),20*log10(fmax(*rms,1e-12)),10*(last+1),sqrt(delta/fmax(energy,1e-12)));
    return peak>.0001 && peak<.60;
}

static int groove_reel(void) {
    static const char *const patches[][3]={
        {"Miami Sine Tail","Brush snap","Motorik Pedal"},
        {"Warehouse 909","Gated Arena","Acid Open Hat"},
        {"Electro Knock","Drum Machine Rim","Detroit Ride"}
    };
    if(!record_start()) return 0;
    for(int set=0;set<3;set++) {
        blank(&song);
        for(int t=0;t<3;t++) {
            int id=preset_by_name(patches[set][t]);
            if(id<0) {record_stop();return 0;}
            dry_patch(t,id);
        }
        reset_transport();reset_master_history();
        for(int step=0;step<32;step++) {
            if(step%8==0 || step==10 || step==27) midi_note(0,keys[0],step%8?85:115);
            if(step%8==4 || step==11 || step==23) midi_note(1,keys[1],step%8==4?114:52);
            if(step%2==0 || step==15 || step==29) midi_note(2,keys[2],step%4==0?101:step%2==0?76:49);
            for(int j=0;j<SR/8;) {
                int n=bound(SR/8-j,1,512);render(pcm,n);
                if(step==31) for(int i=0;i<n;i++) {
                    float gain=fminf(1,(SR/8-j-i-1)/480.f);
                    pcm[2*i]*=gain;pcm[2*i+1]*=gain;
                }
                capture_offline(pcm,n);j+=n;
            }
        }
    }
    return !strncmp(record_stop(),"recordings/",11);
}

static double hat_tail(int source,int pedal,int lane) {
    reset_transport();reset_master_history();
    audition_patch(0,source,76);
    double energy=0;
    for(int block=0;block<40;block++) {
        if(block==6 && pedal) audition_patch(lane,1,76);
        render(pcm,512);
        if(block>=24) for(int i=0;i<1024;i++) energy+=(double)pcm[i]*pcm[i];
    }
    return energy;
}

static int pedal_check(void) {
    blank(&song);
    dry_patch(0,preset_by_name("Acid Open Hat"));dry_patch(1,preset_by_name("Motorik Pedal"));
    dry_patch(2,preset_by_name("Detroit Ride"));
    double open=hat_tail(0,0,0),closed=hat_tail(0,1,0),other=hat_tail(0,1,1);
    double ride=hat_tail(2,0,0),ride_pedal=hat_tail(2,1,0);
    return open>0 && closed<open*.01 && other>open*.5 && ride_pedal>ride*.5;
}

int drum_check(void) {
    blank(&song);engine_init();
    int count=0,ok=1;
    for(int engine=KICK;engine<=HAT;engine++) {
        int ids[128],total=engine_presets(engine,ids);
        for(int i=0;i<total;i++) {
            blank(&song);dry_patch(0,ids[i]);
            if(!song.percussion[0].model) ok=0;
            double prior=0;
            for(int j=0;j<3;j++) {
                double rms=0;
                if(!measure_hit(engine,ids[i],(int[]){48,88,120}[j],&rms) || rms<=prior) ok=0;
                prior=rms;
            }
            count++;
        }
    }
    if(!count || !pedal_check()) ok=0;
    printf("%d drum programs, three velocities.\n",count);
    ok=groove_reel() && ok;decks_close();return ok;
}

static int file_tag(const char *path,const char *expected) {
    char tag[8];
    FILE *f=fopen(path,"rb");
    if(!f) return 0;
    int ok=fread(tag,1,sizeof tag,f)==sizeof tag && !memcmp(tag,expected,sizeof tag);
    fclose(f);return ok;
}

int drum_storage_check(void) {
    char folder[]="/tmp/relay-drum-XXXXXX";
    int cwd=open(".",O_RDONLY);
    if(cwd<0) return 0;
    if(!mkdtemp(folder)) {close(cwd);return 0;}
    if(chdir(folder)) {rmdir(folder);close(cwd);return 0;}
    static Project restored;
    char dir[32],patch_path[80];
    snprintf(dir,sizeof dir,"presets/%02d",SNARE);
    snprintf(patch_path,sizeof patch_path,"%s/Test rim.rps",dir);
    int ok=1;
    for(int version=0;version<3;version++) {
        new_empty_project(&song);
        if(version==0) {load_preset(&song,0,preset_by_name("Tape rim"));song.percussion[0]=DRUM_VOICE_DEFAULT;}
        else if(version==1) load_preset(&song,0,255);
        else {
            load_preset(&song,0,preset_by_name("Drum Machine Rim"));
            song.percussion[0]=(DrumVoice){3,31,42,66};
            mark_preset_edit(&song,0);
        }
        const char *tag=version==2?"RELAY021":version==1?"RELAY020":"RELAY019";
        if(!write_file("test.rly",&song) || !file_tag("test.rly",tag) || !read_file("test.rly",&restored) ||
            memcmp(&song.percussion[0],&restored.percussion[0],sizeof(DrumVoice)) ||
            patch_preset(&song,0)!=patch_preset(&restored,0)) ok=0;
        if(version==1) continue;
        if(!user_store(&song,0,"Test rim",0) || !file_tag(patch_path,version?"RELAYPS7":"RELAYPS6")) ok=0;
        user_index(SNARE);
        if(!user_select(SNARE,user_find("Test rim")) ||
           memcmp(&user_model()->percussion[0],&song.percussion[0],sizeof(DrumVoice))) ok=0;
        if(!user_remove(SNARE,"Test rim")) ok=0;
    }
    new_empty_project(&song);
    song.kit[0]=USER_KIT;song.patch[0].type=KIT;
    song.rack[TRACKS][11].device=(Insert){ECHO,43,61};
    song.rack_time[TRACKS][11]=(TimeModel){.echo=3,.echo_free=1,.free_time=42};
    song.rack[2][6].device=(Insert){COMP,66,100};
    song.rack_model[2][6]=2;song.rack_dynamics[2][6].key=4;
    if(!write_file("test.rly",&song) || !file_tag("test.rly","RELAY022") ||
       !read_file("test.rly",&restored) || memcmp(&song,&restored,sizeof song)) ok=0;
    unlink("test.rly");unlink(patch_path);rmdir(dir);rmdir("presets");
    if(fchdir(cwd) || rmdir(folder)) ok=0;
    close(cwd);
    printf("%s drum project and user-preset round trips.\n",ok?"PASS":"FAIL");
    return ok;
}
