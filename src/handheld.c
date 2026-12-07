#include "interface.h"
#include "handheld.h"
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int brick_controls;
static const char *card, *grain;
static int raw_dpad;
static char recordings[512];

enum HandheldModel handheld_model;
enum HandheldModel identify_handheld(const char *text) {
    char key[512];size_t n=0;
    for(const unsigned char *p=(const unsigned char *)text;*p && n+1<sizeof key;p++) {
        if(isalnum(*p)) key[n++]=(char)tolower(*p);
        else if(*p=='+' && n+4<sizeof key) {memcpy(key+n,"plus",4);n+=4;}
    }
    key[n]=0;
    if(strstr(key,"tg4040") || strstr(key,"brickpro")) return BRICK_PRO;
    if(strstr(key,"rg40xxh")) return RG40XX_H;
    if(strstr(key,"rgcubexx")) return RG_CUBEXX;
    if(strstr(key,"rg35xxplus")) return RG35XX_PLUS;
    if(strstr(key,"rgdsplus")) return RG_DS_PLUS;
    return GENERIC_HANDHELD;
}
const char *handheld_name(void) {
    static const char *names[]={"Generic Linux handheld","TRIMUI Brick Pro","Anbernic RG40XX H",
        "Anbernic RG CubeXX","Anbernic RG35XX Plus","Anbernic RG DS Plus"};
    return names[handheld_model];
}
static void read_identity(const char *path,char *buf,size_t cap) {
    FILE *f=fopen(path,"rb");buf[0]=0;
    if(!f) return;
    size_t n=fread(buf,1,cap-1,f);fclose(f);
    for(size_t i=0;i<n;i++) if(!buf[i]) buf[i]=' ';
    buf[n]=0;
}
void handheld_init(void) {
    const char *sources[]={
        "/etc/model","/etc/banana/board","/opt/muos/device/config/board/name","/opt/muos/config/device.txt",
        "/boot/boot/knulli.board","/boot/knulli.board","/userdata/system/knulli.board",
        "/proc/device-tree/model","/sys/firmware/devicetree/base/model","/proc/device-tree/compatible"
    };
    char buf[512];
    handheld_model=GENERIC_HANDHELD;
    for(size_t i=0;i<SDL_arraysize(sources) && !handheld_model;i++) {
        read_identity(sources[i],buf,sizeof buf);handheld_model=identify_handheld(buf);
    }
    const char *launcher_model=getenv("RGXX_MODEL");
    if(!handheld_model && launcher_model) handheld_model=identify_handheld(launcher_model);
    const char *profile=getenv("RELAY_PROFILE");
    if(profile && !strcmp(profile,"brick")) handheld_model=BRICK_PRO;
    else if(profile && !strcmp(profile,"portable")) handheld_model=GENERIC_HANDHELD;
    else if(profile && identify_handheld(profile)) handheld_model=identify_handheld(profile);
    brick_controls=handheld_model==BRICK_PRO;
    const char *axes=getenv("RELAY_DPAD_AXES");
    raw_dpad=axes?!strcmp(axes,"1"):handheld_model==RG35XX_PLUS;
    if(handheld_model==RG_DS_PLUS) {
        read_identity("/etc/os-release",buf,sizeof buf);
        if(strstr(buf,"ID=bananaos") && !getenv("RELAY_PANEL_LAYOUT")) {
            SDL_setenv("SDL_VIDEODRIVER","offscreen",0);
            SDL_setenv("SDL_BANANA_PANELS","stack",0);
            SDL_setenv("RELAY_PANEL_LAYOUT","stack",0);
            SDL_setenv("RELAY_SD_ROOT","/data/roms",0);
        }
    }
    if(handheld_model==RG_DS_PLUS && getenv("SDL_BANANA_PANELS")) {
        // The firmware's window-surface presenter sends each half to a separate KMS framebuffer.
        SDL_SetHintWithPriority(SDL_HINT_FRAMEBUFFER_ACCELERATION,"0",SDL_HINT_OVERRIDE);
    }
    card = getenv("RELAY_SD_ROOT");
    if (!card || !*card) {
        const char *locations[] = {"/mnt/mmc", "/mnt/sdcard", "/roms", "/mnt/SDCARD"};
        card = "/mnt/SDCARD";
        if (!brick_controls)
            for (size_t i = 0; i < sizeof locations / sizeof *locations; i++)
                if (access(locations[i], R_OK | X_OK) == 0) { card = locations[i]; break; }
    }
    grain = getenv("RELAY_GRAIN_ROOT");
    if (!grain) grain = brick_controls ? "/mnt/UDISK/Apps/GrainBrick/samples" : "";
    if (*grain && snprintf(recordings, sizeof recordings, "%s/recordings", grain) >= (int)sizeof recordings)
        recordings[0] = 0;
}
const char *card_root(void) { return card; }
const char *grain_root(int recorded) { return recorded ? recordings : grain; }

/* Launch profiles name physical panels after the firmware reports their order. */
static int display_index(const char *variable,int fallback) {
    const char *value=getenv(variable);
    if(!value || !*value) return fallback;
    char *end;
    long idx=strtol(value,&end,10);
    return !*end && idx>=0 && idx<SDL_GetNumVideoDisplays() ? (int)idx : fallback;
}
static int named_display(const char *name,int fallback) {
    if(handheld_model==RG_DS_PLUS && SDL_GetNumVideoDisplays()==2) {
        for(int i=0;i<2;i++) {
            const char *display=SDL_GetDisplayName(i);
            if(display && strstr(display,name)) return i;
        }
    }
    return fallback;
}
int main_display_index(void) { return display_index("RELAY_MAIN_DISPLAY",named_display("DSI-2",0)); }
int touch_display_index(void) {
    int fallback=handheld_model==RG_DS_PLUS && SDL_GetNumVideoDisplays()==2 ? named_display("DSI-1",1-main_display_index()) : -1;
    int index=display_index("RELAY_TOUCH_DISPLAY",fallback);
    return index==main_display_index()?-1:index;
}
int mapped_button(int button) {
    switch (button) {
    case SDL_CONTROLLER_BUTTON_A: return B; /* SDL south, east is Relay confirm */
    case SDL_CONTROLLER_BUTTON_B: return A;
    case SDL_CONTROLLER_BUTTON_X: return Y;
    case SDL_CONTROLLER_BUTTON_Y: return X;
    case SDL_CONTROLLER_BUTTON_BACK: return SELECT;
    case SDL_CONTROLLER_BUTTON_START: return START;
    case SDL_CONTROLLER_BUTTON_GUIDE: return MENU;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return L;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return R;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return QUICK_ENGINE;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return QUICK_LIVE;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return RIGHT;
    default: return -1;
    }
}
int mapped_axis(int axis) {
    switch (axis) {
    case SDL_CONTROLLER_AXIS_LEFTX: return 0;
    case SDL_CONTROLLER_AXIS_LEFTY: return 1;
    case SDL_CONTROLLER_AXIS_RIGHTX: return 3;
    case SDL_CONTROLLER_AXIS_RIGHTY: return 4;
    case SDL_CONTROLLER_AXIS_TRIGGERLEFT: return 2;
    case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: return 5;
    default: return -1;
    }
}

void open_handheld_pad(HandheldPad *pad) {
    if (pad->joy) return;
    if(handheld_model==RG_DS_PLUS) {
        for(int i=0;i<SDL_NumJoysticks();i++) {
            const char *name=SDL_JoystickNameForIndex(i);
            if(!name || !strstr(name,"retrogame_joypad")) continue;
            char guid[40],mapping[420];
            SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i),guid,sizeof guid);
            // SDL positions are south/east/west/north. Relay labels them B/A/Y/X.
            snprintf(mapping,sizeof mapping,"%s,RG DS Plus,a:b0,b:b1,x:b3,y:b2,"
                "leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,"
                "back:b8,start:b9,guide:b10,leftstick:b11,rightstick:b12,"
                "dpup:b13,dpdown:b14,dpleft:b15,dpright:b16,leftx:a0,lefty:a1,platform:Linux,",guid);
            SDL_GameControllerAddMapping(mapping);
            pad->mapped=SDL_GameControllerOpen(i);
            break;
        }
    }
    if (!brick_controls) {
        for (int i = 0; i < SDL_NumJoysticks() && !pad->mapped; i++)
            if (SDL_IsGameController(i)) pad->mapped = SDL_GameControllerOpen(i);
    }
    pad->joy = pad->mapped ? SDL_GameControllerGetJoystick(pad->mapped) :
               SDL_NumJoysticks() > 0 ? SDL_JoystickOpen(0) : NULL;
    pad->dpad_axes=pad->joy && !pad->mapped && !brick_controls && raw_dpad &&
                   !SDL_JoystickNumHats(pad->joy) && SDL_JoystickNumAxes(pad->joy)>=2;
    pad->id = pad->joy ? SDL_JoystickInstanceID(pad->joy) : -1;
}
void close_handheld_pad(HandheldPad *pad) {
    if (pad->mapped) SDL_GameControllerClose(pad->mapped);
    else if (pad->joy) SDL_JoystickClose(pad->joy);
    *pad = (HandheldPad){.id = -1};
}
