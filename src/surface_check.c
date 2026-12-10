#include "handheld.h"
#include "live_surface.h"
#include "studio.h"
#include "touch_roll.h"
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if(!(test)) {fprintf(stderr,"Surface check line %d: %s (%s)\n",__LINE__,#test,SDL_GetError());return 0;} } while(0)

static void key_event(Uint32 type, SDL_Keycode key) {
    SDL_Event e={.type=type};
    e.key.keysym.sym=key;
    controls_event(e);
}
static int touch(Uint32 type,int id,SDL_Rect r,int x,int y,const SurfaceLayout *layout) {
    return surface_touch(type,7,id,r.x+(r.w-1)*x/100,r.y+(r.h-1)*y/100,layout,surface_page());
}
static int roll_finger(Uint32 type,int x,int y) {
    SDL_TouchFingerEvent f={.type=type,.touchId=7,.fingerId=15};
    return roll_touch_event(&f,x,y,768);
}
static int tap_roll(int x,int y) {
    return roll_finger(SDL_FINGERDOWN,x,y) && roll_finger(SDL_FINGERUP,x,y);
}
static int check_roll(void) {
    studio_shortcut(SESSION);ui.scene_col=0;ui.scene=1;ui.track=3;ui.row=0;
    Clip *clip=&song.clip[ui.scene][ui.track];
    int patch=song.track[ui.track].patch;
    song.patch[patch].type=ANALOG;
    open_roll();
    RollGrid g=roll_grid(768);
    CHECK(g.rows==12 && g.columns==8 && g.length==16);
    int cw=g.grid.w/g.columns,rh=g.grid.h/g.rows,x=g.grid.x+cw/2,y=g.grid.y+rh/2;
    int a=roll_lane_note(&g,0),b=roll_lane_note(&g,1);
    Meter before,after;meters(&before);
    CHECK(roll_finger(SDL_FINGERDOWN,x,y) && !clip->steps[0].note);
    CHECK(roll_finger(SDL_FINGERUP,x+2*cw,y) && clip->steps[0].note==a);
    CHECK(song.lengths[ui.scene][ui.track][0][0]==3);
    CHECK(tap_roll(x,y) && roll_voice(0,a)<0);undo_edit();CHECK(roll_voice(0,a)==0);
    CHECK(tap_roll(x,y+rh) && roll_voice(0,b)==1);
    CHECK(tap_roll(g.velocity.x+g.velocity.w-1,g.velocity.y+25));
    CHECK(roll_note_velocity(0,1)==127 && roll_note_velocity(0,0)==96);
    CHECK(roll_finger(SDL_FINGERDOWN,x,y+rh) && roll_finger(SDL_FINGERUP,x+4*cw,y+rh));
    CHECK(roll_voice(4,b)==0 && roll_voice(0,b)<0 && roll_note_velocity(4,0)==127);
    CHECK(roll_finger(SDL_FINGERDOWN,x+4*cw,y+rh) && roll_finger(SDL_FINGERUP,x,y));
    CHECK(roll_voice(4,b)==0 && roll_voice(0,a)==0);
    CHECK(roll_finger(SDL_FINGERDOWN,x+2*cw+cw/3,y) && roll_finger(SDL_FINGERUP,x+3*cw+cw/3,y));
    CHECK(song.lengths[ui.scene][ui.track][0][0]==4);
    CHECK(roll_finger(SDL_FINGERDOWN,g.commands[4].x+20,135) && roll_voice(0,a)<0);
    CHECK(roll_finger(SDL_FINGERDOWN,g.commands[5].x+20,135) && roll_voice(0,a)==0);
    CHECK(roll_finger(SDL_FINGERDOWN,x+6*cw,y));
    ui.scene++;CHECK(!roll_finger(SDL_FINGERUP,x+6*cw,y));ui.scene--;
    CHECK(!clip->steps[6].note);
    set_pattern_length(64);
    CHECK(roll_finger(SDL_FINGERDOWN,g.zoom.x+18,g.zoom.y+18));
    for(int i=0;i<3;i++) CHECK(roll_finger(SDL_FINGERDOWN,g.commands[1].x+12,135));
    g=roll_grid(768); CHECK(g.first==48 && g.columns==16);
    CHECK(tap_roll(g.grid.x+g.grid.w-3,y) && clip->steps[63].note);
    ui.row=0; song.track[ui.track].free_mode=1;clip->patch=patch;
    int kit=(patch+1)%PATCHES; song.patch[kit].type=KIT;clip->steps[5].patch=kit+1;
    CHECK(roll_finger(SDL_FINGERDOWN,g.grid.x+5*g.grid.w/16+15,y));
    CHECK(ui.row==5 && !clip->steps[5].note);
    g=roll_grid(768);CHECK(g.kit && !g.single && g.rows==9);
    int hit=roll_lane_note(&g,0);CHECK(tap_roll(g.grid.x+5*g.grid.w/16+15,y));
    CHECK(clip->steps[5].note==hit && clip->steps[5].patch==kit+1);
    int lower=g.grid.y+g.grid.h/g.rows*3/2, other=roll_lane_note(&g,1);
    CHECK(tap_roll(g.grid.x+5*g.grid.w/16+15,lower) && roll_voice(5,other)>=0);
    CHECK(tap_roll(g.grid.x+5*g.grid.w/16+15,y) && roll_voice(5,hit)<0);
    CHECK(clip->steps[5].note==other && clip->steps[5].patch==kit+1);
    undo_edit();CHECK(clip->steps[5].note==hit);
    song.patch[kit].type=KICK;g=roll_grid(768);CHECK(g.single && g.rows==1 && roll_lane_note(&g,0)==36);
    CHECK(roll_finger(SDL_FINGERDOWN,g.zoom.x+18,g.zoom.y+18));
    song.track[ui.track].free_mode=0;song.patch[kit].type=ANALOG;
    meters(&after);CHECK(before.running==after.running && before.tick==after.tick);
    return 1;
}
int surface_check(void) {
    CHECK(SDL_Init(SDL_INIT_TIMER)==0);
    CHECK(identify_handheld("TG4040")==BRICK_PRO && identify_handheld("Anbernic RG 40XX H")==RG40XX_H);
    CHECK(identify_handheld("anbernic,rg-cubexx")==RG_CUBEXX && identify_handheld("RG35XX Plus")==RG35XX_PLUS);
    CHECK(identify_handheld("rockchip,rk3568 anbernic,rg-ds-plus")==RG_DS_PLUS && identify_handheld("Anbernic RG DS")==GENERIC_HANDHELD);
    CHECK(identify_handheld("RG35XX+")==RG35XX_PLUS && identify_handheld("RG DS+")==RG_DS_PLUS);
    brick_controls=0;
    engine_init();new_empty_project(&song);reset_transport();
    studio_shortcut(SESSION);ui.library_only=0;
    ui.modal=ROLL;ui.track=4;ui.row=7;
    key_event(SDL_KEYDOWN,SDLK_TAB);key_event(SDL_KEYDOWN,SDLK_F1);
    key_event(SDL_KEYUP,SDLK_F1);key_event(SDL_KEYUP,SDLK_TAB);
    CHECK(ui.modal==APP_SETTINGS);
    key_event(SDL_KEYDOWN,SDLK_ESCAPE);key_event(SDL_KEYUP,SDLK_ESCAPE);
    CHECK(ui.modal==ROLL && ui.track==4 && ui.row==7);
    ui.modal=NONE;ui.track=ui.row=0;
    CHECK(mapped_button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)==RIGHT && mapped_button(SDL_CONTROLLER_BUTTON_B)==A);
    CHECK(mapped_axis(SDL_CONTROLLER_AXIS_RIGHTX)==3 && mapped_axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT)==2);
    int original_track=ui.track;
    key_event(SDL_KEYDOWN,SDLK_e);key_event(SDL_KEYDOWN,SDLK_RIGHT);
    CHECK(quick_punching() && master_mode==1 && master_y>0 && ui.track==original_track);
    key_event(SDL_KEYUP,SDLK_e);key_event(SDL_KEYUP,SDLK_RIGHT);
    CHECK(!quick_punching() && master_y==0 && ui.page==SESSION);
    master_mode=4;master_x=32;master_y=63;
    key_event(SDL_KEYDOWN,SDLK_e);
    for(int i=0;i<2;i++) {
        key_event(SDL_KEYDOWN,SDLK_UP);CHECK(master_mode==0);
        key_event(SDL_KEYUP,SDLK_UP);CHECK(master_mode==4 && master_x==32 && master_y==63);
    }
    key_event(SDL_KEYUP,SDLK_e);
    master_x=50;master_y=0;
    key_event(SDL_KEYDOWN,SDLK_e);key_event(SDL_KEYUP,SDLK_e);CHECK(ui.page==INSTRUMENT && ui.modal==NONE);
    input(L);CHECK(ui.page==SESSION && ui.modal==NONE);
    studio_shortcut(SESSION);
    key_event(SDL_KEYDOWN,SDLK_TAB);key_event(SDL_KEYDOWN,SDLK_e);
    key_event(SDL_KEYUP,SDLK_e);key_event(SDL_KEYUP,SDLK_TAB);
    CHECK(ui.modal==PERFORM && !ui.fx_tab);
    ui.punch=1;
    SurfaceLayout l=surface_layout(768);
    for(int i=0;i<6;i++) {
        CHECK(touch(SDL_FINGERDOWN,100+i,l.pads[i],50,50,&l));
        CHECK(master_mode==i && master_y>0);
        CHECK(touch(SDL_FINGERUP,100+i,l.pads[i],50,50,&l) && master_y==0);
    }
    key_event(SDL_KEYDOWN,SDLK_UP);
    CHECK(touch(SDL_FINGERDOWN,1,l.pads[0],50,50,&l));
    key_event(SDL_KEYUP,SDLK_UP);CHECK(live_held() && master_y>0);
    CHECK(touch(SDL_FINGERDOWN,2,l.xy,84,29,&l) && master_x==84 && master_y==71);
    CHECK(touch(SDL_FINGERDOWN,3,l.pads[4],50,50,&l) && master_mode==4);
    CHECK(touch(SDL_FINGERUP,3,l.pads[4],50,50,&l) && master_mode==0 && master_x==84);
    SDL_Event lost={.type=SDL_WINDOWEVENT};lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    controls_event(lost);CHECK(!surface_pad_held() && !live_held() && master_y==0);
    CHECK(!touch(SDL_FINGERMOTION,2,l.xy,85,80,&l));
    CHECK(!touch(SDL_FINGERDOWN,4,l.fader,70,50,&l));
    static Project incoming;new_empty_project(&incoming);
    CHECK(deck_cue(&incoming,-1));
    finish_deck_warm(1);
    CHECK(deck_state()==1 && !touch(SDL_FINGERDOWN,4,l.fader,70,50,&l));
    CHECK(touch(SDL_FINGERDOWN,4,l.fader,1,50,&l) && deck_state()==1);
    CHECK(touch(SDL_FINGERMOTION,4,l.fader,41,50,&l) && deck_fader_target()==40);
    CHECK(touch(SDL_FINGERUP,4,l.fader,41,50,&l));
    ui.fx_tab=1;
    key_event(SDL_KEYDOWN,SDLK_TAB);key_event(SDL_KEYDOWN,SDLK_RIGHT);
    key_event(SDL_KEYUP,SDLK_RIGHT);key_event(SDL_KEYUP,SDLK_TAB);
    CHECK(deck_fader_target()==41 && !deck_cut_pending());
    deck_cancel();
    studio_shortcut(PROCESS);ui.panel=1;FxSlot *slot=edit_slot();slot->device.type=EQ_DEVICE;
    for(int i=0;i<4;i++) slot->eq[i]=(Band){15+i*24,18,40};
    CHECK(surface_page()==SURFACE_EQ && touch(SDL_FINGERDOWN,5,l.graph,39,50,&l) && ui.band==1);
    CHECK(touch(SDL_FINGERMOTION,5,l.graph,65,75,&l) && slot->eq[1].freq==65 && slot->eq[1].gain==9);
    CHECK(touch(SDL_FINGERDOWN,6,l.slider,72,50,&l) && slot->eq[1].q==72);
    ui.track++;surface_validate();
    CHECK(!touch(SDL_FINGERMOTION,5,l.graph,55,50,&l) && slot->eq[1].freq==65);
    studio_shortcut(INSTRUMENT);ui.instrument_open=EDIT_ENGINE;ui.rack=1;ui.panel=1;
    Knob knobs[64];int n=studio_knobs(knobs),value,lo,hi;
    for(ui.param=0;ui.param<n;ui.param++) if(studio_slider(&value,&lo,&hi,0,0)) break;
    CHECK(ui.param<n && touch(SDL_FINGERDOWN,7,l.slider,100,50,&l));
    CHECK(*knobs[ui.param].value==hi && ui.dirty);
    studio_shortcut(SESSION);surface_validate();
    CHECK(!touch(SDL_FINGERMOTION,7,l.slider,20,50,&l));
    ui.scene_col=0;ui.scene=ui.track=0;song.clip[0][0].length=16;
    key_event(SDL_KEYDOWN,SDLK_TAB);key_event(SDL_KEYDOWN,SDLK_LEFT);
    key_event(SDL_KEYUP,SDLK_LEFT);key_event(SDL_KEYUP,SDLK_TAB);
    CHECK(song.clip_state[0][0]&1);
    key_event(SDL_KEYDOWN,SDLK_TAB);key_event(SDL_KEYDOWN,SDLK_RIGHT);
    key_event(SDL_KEYUP,SDLK_RIGHT);key_event(SDL_KEYUP,SDLK_TAB);
    CHECK(song.clip_state[0][0]==3 && ui.modal==NONE);
    SDL_Event select_event={.type=SDL_KEYDOWN};
    select_event.key.keysym.sym=SDLK_TAB;select_event.common.timestamp=1000;controls_event(select_event);
    select_event.type=SDL_KEYUP;select_event.common.timestamp=1700;controls_event(select_event);
    CHECK(song.clip_state[0][0]==0 && ui.modal==NONE);
    select_event.type=SDL_KEYDOWN;select_event.common.timestamp=2000;controls_event(select_event);
    select_event.type=SDL_KEYUP;select_event.common.timestamp=2050;controls_event(select_event);
    CHECK(ui.modal==HELP);input(B);
    CHECK(check_roll());
    CHECK(surface_render_check(640,480,0));
    CHECK(surface_render_check(720,720,0));
    CHECK(surface_render_check(1024,768,1));
    CHECK(surface_render_check(1024,768,2));
    CHECK(surface_render_check(1024,768,3));
    int original_skin=ui_skin;
    for(int skin=0;skin<=2;skin+=2) {
        ui_skin=skin;CHECK(surface_render_check(640,480,0));CHECK(surface_render_check(1024,768,1));
    }
    ui_skin=original_skin;
    decks_close();SDL_Quit();
    puts("PASS button-only live shortcuts, six touch pads, shared ownership, X/Y, fader pickup, EQ, synth, melodic/polyphonic and drum editing, Free steps, focus loss and 3 viewport sizes.");
    return 1;
}
