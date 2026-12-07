#include "settings.h"
#include "interface.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;

int relay_language,automatic_updates=1;
static int ready_fd=-1, state,manual_check;
static char offer_tag[64],offer_digest[80];
static pid_t worker;
static int settings_origin=HOME;
enum { IDLE, BUSY, CURRENT, STAGED, NETWORK, FAILED, OTHER_CHECK, ROLLED_BACK, AVAILABLE, DOWNLOADING, STALE };

const char *relay_asset(const char *relative,char *out,size_t cap) {
    const char *root=getenv("RELAY_RUNTIME");
    if(!root || !*root) return relative;
    if(snprintf(out,cap,"%s/%s",root,relative)>=(int)cap) return "";
    return out;
}
void settings_load(void) {
    relay_language=0;automatic_updates=1;
    FILE *theme=fopen("theme.pref","r");
    if(theme) {
        int value;
        if(fscanf(theme,"%d",&value)==1) ui_skin=bound(value,0,2);
        fclose(theme);
    }
    FILE *f=fopen("settings.pref","r");
    if(!f) return;
    char line[64];while(fgets(line,sizeof line,f)) {
        if(!strcmp(line,"language=ru\n")) relay_language=1;
        if(!strcmp(line,"auto=0\n")) automatic_updates=0;
    }
    fclose(f);
}
int settings_change(int key,int next) {
    int theme=key==PREF_THEME;
    if(key<PREF_THEME || key>PREF_AUTO) return 0;
    int value=bound(next,0,theme?2:1);
    if(preference_current(key)==value) return 1;
    const char *path=theme?"theme.pref":"settings.pref";
    char tmp[40];
    snprintf(tmp,sizeof tmp,"%s-XXXXXX",path);
    int fd=mkstemp(tmp);
    if(fd<0) return 0;
    FILE *f=fdopen(fd,"w");if(!f) {close(fd);unlink(tmp);return 0;}
    int lang=key==PREF_LANGUAGE?value:relay_language;
    int aut=key==PREF_AUTO?value:automatic_updates;
    int wrote=theme?fprintf(f,"%d\n",value):fprintf(f,"language=%s\nauto=%d\n",lang?"ru":"en",aut);
    int ok=wrote>0 && fflush(f)==0 && fsync(fd)==0;
    if(fclose(f)) ok=0;
    if(ok) ok=rename(tmp,path)==0;
    if(!ok) {unlink(tmp);return 0;}
    if(theme) ui_skin=value;
    relay_language=lang;automatic_updates=aut;return 1;
}
const char *const preference_names[PREF_COUNT]={"Display theme","Language","Auto-check updates","Check for updates"};
int preference_current(int key) {
    if(key==PREF_THEME) return ui_skin;
    if(key==PREF_LANGUAGE) return relay_language;
    return key==PREF_AUTO && automatic_updates;
}
const char *preference_option(int key,int option) {
    static const char *const themes[]={"Phosphor","Studio / Ivory","Midnight"};
    if(key==PREF_THEME) return themes[bound(option,0,2)];
    if(key==PREF_LANGUAGE) return option?"Русский":"English";
    if(key==PREF_AUTO) return option?"On":"Off";
    return update_status();
}
void settings_open(void) {
    settings_origin=ui.modal==HELP?NONE:ui.modal;
    ui.preference=PREF_THEME;
    ui.modal=APP_SETTINGS;
}
void preference_apply(int key,int option) {
    ui.preference=key;
    SDL_UnlockAudioDevice(device);
    if(key==PREF_CHECK) settings_check(0);
    else if(!settings_change(key,option)) notice("Cannot save settings");
    SDL_LockAudioDevice(device);
}
void settings_input(int k) {
    if(k==B) {ui.modal=settings_origin;return;}
    if((k==L || k==R) && settings_origin==NONE && !ui.library_only) {
        studio_shortcut(k==L?PROJECT:SESSION);
        return;
    }
    if(k==UP || k==DOWN) {ui.preference=bound(ui.preference+(k==DOWN?1:-1),0,PREF_COUNT-1);return;}
    if(k!=A && k!=LEFT && k!=RIGHT) return;
    if(ui.preference==PREF_CHECK) {if(k==A) preference_apply(PREF_CHECK,0);return;}
    int max=ui.preference==PREF_THEME?2:1, old=preference_current(ui.preference);
    preference_apply(ui.preference,k==A?(old+1)%(max+1):bound(old+(k==RIGHT?1:-1),0,max));
}
void settings_boot_init(void) {
    const char *fd=getenv("RELAY_READY_FD");
    if(fd && !strcmp(fd,"3") && fcntl(3,F_SETFD,FD_CLOEXEC)==0) ready_fd=3;
    unsetenv("RELAY_READY_FD");
}
void settings_boot_ready(void) {
    if(ready_fd>=0) {char ack='R';ssize_t n;do{n=write(ready_fd,&ack,1);}while(n<0 && errno==EINTR);close(ready_fd);ready_fd=-1;}
    if(automatic_updates) settings_check(1);
}
const char *offered_version(void){return offer_tag;}
static void start_worker(const char *verb,char *arg,char *extra,int busy_state) {
    char path[4096];const char *exe=relay_asset("relay-update",path,sizeof path);
    char *args[]={(char *)exe,(char *)verb,arg,extra,NULL};
    pid_t pid;
    if(posix_spawn(&pid,exe,NULL,NULL,args,environ)!=0) {state=FAILED;return;}
    worker=pid;state=busy_state;
}
void settings_check(int automatic) {
    if(worker>0) {if(!automatic && state==BUSY) manual_check=1;return;}
    if(state==STAGED) return;
    if(!automatic && state==AVAILABLE) {ui.modal=UPDATE_PROMPT;return;}
    manual_check=!automatic;
    start_worker("check",automatic?"auto":"manual",NULL,BUSY);
}
void settings_accept(void) {
    if(worker<=0 && state==AVAILABLE && offer_tag[0]){
        manual_check=0;
        start_worker("install",offer_tag,offer_digest,DOWNLOADING);
    }
}
int settings_poll(void) {
    if(worker<=0) return 0;
    int status;pid_t done=waitpid(worker,&status,WNOHANG);
    if(!done || (done<0 && errno==EINTR)) return 0;
    worker=0;int code=done>0 && WIFEXITED(status)?WEXITSTATUS(status):-1;
    switch(code){
    case 0:state=CURRENT;break;case 10:state=STAGED;break;case 11:state=NETWORK;break;
    case 16: {
        FILE *f=fopen(".relay-updates/offer","r");char platform[24];
        int ok=f && fscanf(f,"%63s %79s %23s",offer_tag,offer_digest,platform)==3;
        if(f) fclose(f);state=ok?AVAILABLE:FAILED;
        if(ok && manual_check && ui.modal==APP_SETTINGS && ui.preference==PREF_CHECK) ui.modal=UPDATE_PROMPT;
        else if(ok) notice("Update available in Settings");
        break;
    }
    case 17:state=STALE;break;
    case 13:state=OTHER_CHECK;break;
    case 14:
        if(manual_check) settings_check(0);
        else state=CURRENT;
        break;
    case 15:state=ROLLED_BACK;break;
    default:state=FAILED;break;
    }
    return 1;
}
void settings_stop(void) {
    if(worker<=0) return;
    kill(worker,SIGTERM);
    while(waitpid(worker,NULL,0)<0 && errno==EINTR){}
    worker=0;
}
const char *update_status(void) {
    static const char *const names[]={"Check now","Checking GitHub...","Up to date","Ready on next start","GitHub unavailable","Update failed","Check in progress","Previous build restored","Update available","Downloading...","Check again"};
    return names[state];
}
