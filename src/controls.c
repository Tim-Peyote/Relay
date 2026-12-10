#include "handheld.h"
#include "live_surface.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static HandheldPad pad={.id=-1};
static int hat_key=-1, shift_fx, shift_used, shift_key=-1, jog;
static int held=-1, selectdown, selectused, axisengaged[6], trigger_down[2];
static Uint32 last_jog, repeat_at, select_pressed_at;
static int select_mix_page;
static int had_jog;
static int digital_axes[2];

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
static int rawbutton(int b) {
    if(brick_controls && b>=9 && b<=12) return (int[]){QUICK_ENGINE,QUICK_LIVE,QUICK_MIX,QUICK_SEND}[b-9];
    if(handheld_model==RG_DS_PLUS) {
        const int ds[]={B,A,X,Y,L,R,PREV_TRACK,NEXT_TRACK,SELECT,START,MENU,QUICK_ENGINE,QUICK_LIVE,UP,DOWN,LEFT,RIGHT};
        return b>=0 && b<(int)SDL_arraysize(ds)?ds[b]:-1;
    }
    const int btn[] = {B, A, Y, X, L, R, SELECT, START, MENU};
    return b >= 0 && b < 9 ? btn[b] : -1;
}
void controls_open(void) {
    if(handheld_model==RG_DS_PLUS) ds_back_open();
    const char *map_file=getenv("RELAY_CONTROLLER_DB");
    if(map_file && *map_file && SDL_GameControllerAddMappingsFromFile(map_file)<0)
        fprintf(stderr,"Controller mappings: %s\n",SDL_GetError());
    open_handheld_pad(&pad);
    last_jog=SDL_GetTicks();
}
void controls_close(void) { ds_back_close(); close_handheld_pad(&pad); }

int controls_event(SDL_Event e) {
    int redraw=0;
    int modal=ui.modal, fx_tab=ui.fx_tab, xy=ui.xy, punch=ui.punch;
    int k = -1;
    if (e.type == SDL_QUIT) {
        request_exit();
        redraw = 1;
    }
    int removed=e.type==SDL_JOYDEVICEREMOVED && e.jdevice.which==pad.id;
    int lost_focus=e.type==SDL_WINDOWEVENT && ((e.window.event==SDL_WINDOWEVENT_FOCUS_LOST && !internal_display_focus(e.window.windowID)) ||
                   e.window.event==SDL_WINDOWEVENT_MINIMIZED);
    if(removed || lost_focus || e.type==SDL_APP_WILLENTERBACKGROUND) {
        SDL_LockAudioDevice(device);
        surface_cancel();quick_punch_release();live_clear();
        SDL_UnlockAudioDevice(device);
        shift_fx=shift_used=selectdown=selectused=jog=0;
        shift_key=held=hat_key=-1;
        memset(digital_axes,0,sizeof digital_axes);memset(axisengaged,0,sizeof axisengaged);memset(trigger_down,0,sizeof trigger_down);
        if(removed) {close_handheld_pad(&pad);open_handheld_pad(&pad);}
        redraw=1;return redraw;
    }
    if(e.type==SDL_JOYDEVICEADDED) open_handheld_pad(&pad);
    if(e.type==SDL_FINGERDOWN || e.type==SDL_FINGERUP || e.type==SDL_FINGERMOTION) {
        SDL_LockAudioDevice(device);
        deck_sync();redraw |= handle_surface_event(&e.tfinger);
        SDL_UnlockAudioDevice(device);
        return redraw;
    }
    int press=-1,release=-1,axis=-1,axis_value=0;
    if(e.type==SDL_KEYDOWN && !e.key.repeat) press=key(e.key.keysym.sym);
    if(e.type==SDL_KEYUP) release=key(e.key.keysym.sym);
    if(!pad.mapped && e.jbutton.which==pad.id) {
        if(e.type==SDL_JOYBUTTONDOWN) press=rawbutton(e.jbutton.button);
        if(e.type==SDL_JOYBUTTONUP) release=rawbutton(e.jbutton.button);
    }
    if(pad.mapped && e.cbutton.which==pad.id) {
        if(e.type==SDL_CONTROLLERBUTTONDOWN) press=mapped_button(e.cbutton.button);
        if(e.type==SDL_CONTROLLERBUTTONUP) release=mapped_button(e.cbutton.button);
    }
    if(e.type==SDL_CONTROLLERAXISMOTION && pad.mapped && e.caxis.which==pad.id) {
        axis=mapped_axis(e.caxis.axis);axis_value=e.caxis.value;
    } else if(e.type==SDL_JOYAXISMOTION && !pad.mapped && e.jaxis.which==pad.id) {
        /* Raw axis 2 may be a trigger. Only the known Brick map uses raw right axes. */
        if(brick_controls || e.jaxis.axis<2) axis=e.jaxis.axis;
        axis_value=e.jaxis.value;
    }
    if(pad.dpad_axes && axis>=0 && axis<2) {
        digital_axes[axis]=axis_value>16000?1:axis_value< -16000?-1:0;
        int dir=digital_axes[1]<0?UP:digital_axes[1]>0?DOWN:digital_axes[0]<0?LEFT:digital_axes[0]>0?RIGHT:-1;
        if(dir!=hat_key) {release=hat_key;press=dir;hat_key=dir;}
        axis=-1;
    }
    if(e.type==SDL_JOYHATMOTION && !pad.mapped && e.jhat.which==pad.id && !e.jhat.hat) {
        int h=e.jhat.value;
        int dir=h&SDL_HAT_UP?UP:h&SDL_HAT_DOWN?DOWN:h&SDL_HAT_LEFT?LEFT:h&SDL_HAT_RIGHT?RIGHT:-1;
        if(dir!=hat_key) {release=hat_key;press=dir;hat_key=dir;}
    }
    if(release>=0) {
        if(held==release) held=-1;
        if(ui.punch || shift_fx) {
            SDL_LockAudioDevice(device);live_release(release);SDL_UnlockAudioDevice(device);redraw=1;
        }
        if(shift_fx && release==shift_key) {
            SDL_LockAudioDevice(device);quick_punch_release();SDL_UnlockAudioDevice(device);
            if(!shift_used) k=shift_key;
            shift_key=-1;shift_fx=0;redraw=1;
        }
        if(release==SELECT) {
            if(selectdown && !selectused) {
                Uint32 now=e.common.timestamp ? e.common.timestamp : SDL_GetTicks();
                int reset=select_mix_page==ui.page && ui.modal==NONE && !ui.library_only &&
                          now-select_pressed_at>=650;
                k=reset?RESET_MIX_SWITCHES:SELECT;
            }
            selectdown=0;
        }
    }
    if(press>=0) {
        k=press;
        if(k>=LEFT && k<=DOWN) {
            held=(ui.modal==PERFORM && !ui.fx_tab && !ui.xy)?-1:k;
            repeat_at=SDL_GetTicks()+300;
        }
        int shoulder_layer=!brick_controls && k==R &&
            ((ui.modal==NONE && ui.page==SESSION) || (ui.modal==PERFORM && ui.fx_tab) || ui.modal==HOME || ui.modal==FILES);
        if(!shift_fx && !ui.library_only && !selectdown && (shoulder_layer || k==QUICK_LIVE) &&
            (ui.modal==NONE || ui.modal==PERFORM || ui.modal==HOME || ui.modal==FILES)) {
            shift_key=k;shift_fx=1;shift_used=0;k=-1;held=-1;
        } else if (k == SELECT) {
            select_mix_page=ui.modal==NONE && !ui.library_only && (ui.page==SESSION || ui.page==MIXER)?ui.page:-1;
            select_pressed_at=e.common.timestamp ? e.common.timestamp : SDL_GetTicks();
            selectdown = 1;
            selectused = 0;
            k = -1;
        } else if (selectdown && k == START) {
            selectused = 1;
            request_exit();
            k = -1;
            redraw = 1;
        } else if(selectdown && k==MENU) {
            selectused=1;held=-1;k=OPEN_SETTINGS;
        } else if(handheld_model==RG_DS_PLUS && k==MENU) {
            request_exit();k=-1;redraw=1;
        } else if(selectdown && ui.modal==PERFORM && !cue_loading() && (ui.fx_tab || ui.xy) &&
                  (k==LEFT || k==RIGHT || (!ui.fx_tab && (k==UP || k==DOWN)))) {
            int dx=(k==RIGHT)-(k==LEFT),dy=(k==UP)-(k==DOWN);
            SDL_LockAudioDevice(device);
            if(ui.fx_tab && deck_state()) {
                ui.manualfade=bound(deck_fader_target()+dx,0,100);
                deck_manual(ui.manualfade);
            } else if(!ui.fx_tab) {
                master_x=bound(master_x+dx,0,100);master_y=bound(master_y+dy,0,100);
            }
            SDL_UnlockAudioDevice(device);
            selectused=1;held=-1;k=-1;redraw=1;
        } else if(!brick_controls && selectdown && k==UP && !ui.library_only && !cue_loading()) {
            selectused=1;held=-1;k=MENU;
        } else if(selectdown && ui.library_only && k!=START) {selectused=1;k=-1;} else if(selectdown && cue_loading()) {selectused=1;k=-1;} else if (selectdown && ui.modal != NONE && ui.modal != HOME &&
                   ui.modal != PERFORM && ui.modal != ROLL && ui.modal != TRACKER &&
                   !(k == X && (ui.modal == STEP_DETAIL || ui.modal == PATTERN_TOOLS || ui.modal == PATTERN_LENGTH))) {
            selectused = 1;
            k = -1;
        } else if(!shift_fx && selectdown && !ui.library_only && ui.modal==NONE && ui.page==SESSION &&
                  (k==LEFT || k==RIGHT || k==DOWN)) {
            SDL_LockAudioDevice(device);deck_sync();
            if(k==DOWN) session_stop_clip();
            else if(ui.scene_col) notice("Right: select a track");
            else session_clip_switch(k==LEFT?1:2);
            SDL_UnlockAudioDevice(device);
            selectused=1;held=-1;k=-1;redraw=1;
        } else if (selectdown && k == X) {
            selectused = 1;
            SDL_LockAudioDevice(device);
            surface_cancel();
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
    if(axis==2 || axis==5) {
        int side=axis==5;
        if(axis_value>18000 && !trigger_down[side]) {k=side?NEXT_TRACK:PREV_TRACK;trigger_down[side]=1;}
        if(axis_value<8000) trigger_down[side]=0;
    } else if(axis>=0 && axis<6 && (ui.modal==PERFORM || quick_punching()) &&
              (axisengaged[axis] || abs(axis_value)>5500)) {
        axisengaged[axis]=abs(axis_value)>3500;
        if(quick_punching() || !ui.fx_tab) {
            SDL_LockAudioDevice(device);live_axis(axis,(axis_value+32768)*100/65535);SDL_UnlockAudioDevice(device);
        } else if(axis==0) jog=axis_value;
        redraw=1;
    }
    if(!ui.library_only && shift_fx && k>=0) {
        SDL_LockAudioDevice(device);
        int played=quick_punch_key(k);
        SDL_UnlockAudioDevice(device);
        if(played) {shift_used=1;held=-1;k=-1;redraw=1;}
    }
    if (k >= 0) {
        dispatch(k);
        if(surface_has_contacts()) {
            SDL_LockAudioDevice(device);
            if(modal!=ui.modal || fx_tab!=ui.fx_tab || xy!=ui.xy || punch!=ui.punch || !surface_available()) surface_cancel();
            else surface_validate();
            SDL_UnlockAudioDevice(device);
        }
        redraw = 1;
    }
    return redraw;
}
int controls_tick(Uint32 now) {
    int back=ds_back_poll(now),redraw=back!=0;
    if(back==1) dispatch(B);
    if(back==2) request_exit();
    if(ui.modal!=PERFORM || !ui.fx_tab || shift_fx) jog=0;
    int moving=abs(jog)>=5500;
    int contacts=surface_has_contacts();
    if(contacts || moving || had_jog) {
        SDL_LockAudioDevice(device);
        if(contacts){if(surface_available()) surface_validate();else surface_cancel();}
        if(moving || had_jog) deck_stick(jog,(int)(now-last_jog));
        SDL_UnlockAudioDevice(device);
    }
    had_jog=moving;
    last_jog=now;
    if (ui.modal != PADS && held >= 0 && (int32_t)(now - repeat_at) >= 0) {
        dispatch(held);
        repeat_at = now + 85;
        redraw = 1;
    }
    return redraw;
}
