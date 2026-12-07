#include "handheld.h"
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int back_fd=-1, pressed, held;
static Uint32 started;
void ds_back_close(void) {
    if(back_fd>=0) close(back_fd);
    back_fd=-1;
    pressed=held=0;
}
void ds_back_open(void) {
    ds_back_close();
    for(int i=0;i<32;i++) {
        char path[40],name[96]={0};
        snprintf(path,sizeof path,"/dev/input/event%d",i);
        int fd=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
        if(fd<0) continue;
        unsigned char bits[(KEY_MAX+8)/8]={0};
        if(ioctl(fd,EVIOCGNAME(sizeof name),name)>=0 && strstr(name,"adc-keys") &&
           ioctl(fd,EVIOCGBIT(EV_KEY,sizeof bits),bits)>=0 && (bits[BTN_Z/8]&(1u<<(BTN_Z%8)))) {
            back_fd=fd;
            fprintf(stderr,"Relay Back button: %s (%s)\n",name,path);
            return;
        }
        close(fd);
    }
}
int ds_back_poll(Uint32 now) {
    if(back_fd<0) return 0;
    struct input_event events[8];
    ssize_t size;
    int action=0;
    while((size=read(back_fd,events,sizeof events))>0) {
        for(int i=0;i<size/(int)sizeof *events;i++) {
            if(events[i].type!=EV_KEY || events[i].code!=BTN_Z) continue;
            if(events[i].value==1) {pressed=1;held=0;started=now;}
            if(events[i].value==0) {if(pressed && !held) action=1;pressed=0;}
        }
    }
    if(pressed && !held && now-started>=700) {held=1;action=2;}
    return action;
}
