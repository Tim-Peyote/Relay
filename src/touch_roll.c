#include "touch_roll.h"
#include "live_surface.h"
#include <stdlib.h>

int iskit(void);
int single_drum(void);
static int columns=8,base_pitch=55,kit_base;
enum { WRITE_NOTE=1, SET_VELOCITY, MOVE_NOTE };
static struct {
    SDL_FingerID finger;
    SDL_TouchID device;
    Project *project;
    int action,track,scene,deck,length,type,kit,step,pitch,duration,value,start_x,start_y,hit_step,to,target,moved;
    Uint32 pressed;
    int occupied;
    RollGrid view;
} drag;

RollGrid roll_grid(int h) {
    RollGrid g={.grid={158,202,842,h-358},.velocity={158,h-90,842,61},
        .zoom={481,17,217,66},.live={746,17,254,66},
        .details={640,h-150,184,52},.tracker={832,h-150,168,52}};
    for(int i=0;i<6;i++) g.commands[i]=(SDL_Rect){24+i*164,110,156,62};
    Clip *c=&song.clip[ui.scene][ui.track];
    g.length=c->length?c->length:16;g.columns=columns;
    g.first=bound(ui.row,0,g.length-1)/columns*columns;
    g.kit=iskit();g.single=single_drum();g.model=song.kit[selected_patch()];
    g.rows=g.single?1:g.kit?9:12;
    static Project *last_project;
    static int track=-1,scene=-1,model=-1,cursor=-1,type=-1;
    int engine=song.patch[selected_patch()].type;
    if(last_project!=&song || track!=ui.track || scene!=ui.scene || model!=g.model || type!=engine) {
        track=ui.track;scene=ui.scene;model=g.model;type=engine;last_project=&song;cursor=-1;
        int n=c->steps[bound(ui.row,0,g.length-1)].note;
        if(!n) for(int i=0;i<g.length && !n;i++) n=c->steps[i].note;
        if(!n) n=ui.rollnote?ui.rollnote:60;
        base_pitch=bound(n-5,1,109);
        if(!g.kit) {
            int low=n,high=n;
            for(int j=g.first;j<g.first+columns && j<g.length;j++) {
                if(!roll_same_lanes(j) || !c->steps[j].note) continue;
                for(int v=0;v<4;v++) {
                    int pitch=v?song.chord[ui.scene][ui.track][j][v-1]:c->steps[j].note;
                    if(pitch && pitch<low) low=pitch;
                    if(pitch>high) high=pitch;
                }
            }
            if(high-low<g.rows) base_pitch=bound((low+high-(g.rows-1))/2,1,121-g.rows);
        }
        kit_base=g.kit?bound(kit_note_row(g.model,n)-4,0,kit_rows(g.model)-g.rows):0;
    } else if(cursor!=ui.rollnote) {
        if(!g.kit && (ui.rollnote<base_pitch || ui.rollnote>=base_pitch+g.rows)) base_pitch=bound(ui.rollnote-5,1,109);
        if(g.kit) {int lane=kit_note_row(g.model,ui.rollnote);if(lane<kit_base || lane>=kit_base+g.rows) kit_base=lane;}
    }
    cursor=ui.rollnote;
    g.base=g.kit?bound(kit_base,0,kit_rows(g.model)-g.rows):bound(base_pitch,1,121-g.rows);
    return g;
}
int roll_lane_note(const RollGrid *g,int lane) {
    if(g->single) {
        int type=song.patch[selected_patch()].type;
        return type==KICK?36:type==SNARE?50:77;
    }
    int row=g->base+g->rows-1-lane;
    return g->kit?kit_row_note(g->model,row):row;
}
static int inside(SDL_Rect r,int x,int y) { return x>=r.x && y>=r.y && x<r.x+r.w && y<r.y+r.h; }
static int lane_family(int type) {
    return type==KIT || type==KICK || type==SNARE || type==HAT?type+1:0;
}
int roll_same_lanes(int step) {
    if(!song.track[ui.track].free_mode) return 1;
    Clip *c=&song.clip[ui.scene][ui.track];
    int id=c->steps[step].patch?c->steps[step].patch-1:c->patch;
    int current=selected_patch(),family=lane_family(song.patch[id].type);
    return family==lane_family(song.patch[current].type) && (song.patch[id].type!=KIT || song.kit[id]==song.kit[current]);
}
int roll_gesture_active(void) {return drag.action!=0;}
void roll_cancel_gesture(void) { drag.action=0; }
void roll_validate_gesture(void) {
    if(!drag.action) return;
    if(drag.project!=&song || drag.deck!=deck_id() || drag.scene!=ui.scene || drag.track!=ui.track ||
       surface_page()!=SURFACE_ROLL || drag.length!=song.clip[ui.scene][ui.track].length ||
       drag.type!=song.patch[selected_patch()].type || drag.kit!=song.kit[selected_patch()])
        roll_cancel_gesture();
}
int roll_display_velocity(int row,int voice) {
    return drag.action==SET_VELOCITY && row==drag.step?drag.value:roll_note_velocity(row,voice);
}
int roll_gesture_length(int *row,int *note) {
    if(!drag.moved || (drag.action!=WRITE_NOTE && drag.action!=MOVE_NOTE)) return 0;
    *row=drag.action==MOVE_NOTE?drag.to:drag.step;
    *note=drag.action==MOVE_NOTE?drag.target:drag.pitch;
    return drag.duration;
}
static void move_drag(int x,int y) {
    if(drag.action==SET_VELOCITY) {
        SDL_Rect r=drag.view.velocity;
        drag.value=1+bound(x-r.x,0,r.w-1)*126/(r.w-1);
    } else if(drag.action==MOVE_NOTE && (abs(x-drag.start_x)>8 || abs(y-drag.start_y)>8)) {
        RollGrid *g=&drag.view;
        int cell=bound(x-g->grid.x,0,g->grid.w-1)*g->columns/g->grid.w;
        int lane=bound(y-g->grid.y,0,g->grid.h-1)*g->rows/g->grid.h;
        drag.to=bound(drag.step+(g->first+cell-drag.hit_step),0,g->length-1);
        drag.target=roll_lane_note(g,lane);drag.moved=1;
    } else if(drag.action==WRITE_NOTE && abs(x-drag.start_x)>8 && !drag.view.kit) {
        int cell=bound(x-drag.view.grid.x,0,drag.view.grid.w-1)*drag.view.columns/drag.view.grid.w;
        int delta=drag.view.first+cell-drag.hit_step;
        drag.moved=1;drag.duration=bound(1+drag.hit_step-drag.step+delta,1,drag.view.length-drag.step);
    }
}
int roll_touch_event(const SDL_TouchFingerEvent *f,int x,int y,int h) {
    roll_validate_gesture();
    if(drag.action) {
        if(f->fingerId!=drag.finger || f->touchId!=drag.device) return 0;
        if(f->type==SDL_FINGERMOTION || f->type==SDL_FINGERUP) move_drag(x,y);
        if(f->type==SDL_FINGERUP) {
            if(drag.action==SET_VELOCITY) roll_set_velocity(drag.step,drag.pitch,drag.value);
            else if(drag.action==MOVE_NOTE && drag.moved) {
                if(roll_same_lanes(drag.to)) roll_move_note(drag.step,drag.pitch,drag.to,drag.target);
                else notice("Different instrument on destination step");
            }
            else {
                int erase=drag.occupied && !drag.moved && f->timestamp-drag.pressed<420;
                roll_set_note(drag.step,drag.pitch,drag.moved?drag.duration:0,erase);
            }
            roll_cancel_gesture();
        }
        return 1;
    }
    if(f->type!=SDL_FINGERDOWN) return 0;
    RollGrid g=roll_grid(h);
    if(x>=24 && x<460 && y>=16 && y<103) {open_length();return 1;}
    if(inside(g.details,x,y)) {open_step_controls();return 1;}
    if(inside(g.tracker,x,y)) {
        if(ui.modal==TRACKER) {ui.editing=0;input(B);}
        else open_tracker();
        return 1;
    }
    if(inside(g.zoom,x,y)) {columns=columns==8?16:8;return 1;}
    if(inside(g.live,x,y)) {
        surface_show_notes(0);
        if(!companion_active()) {ui.modal=PERFORM;ui.fx_tab=ui.xy=0;}
        return 1;
    }
    for(int i=0;i<6;i++) if(inside(g.commands[i],x,y)) {
        if(i<2) ui.row=bound(g.first+(i?g.columns:-g.columns),0,g.length-1);
        else if(i<4) {
            int dir=i==3?1:-1;
            if(g.kit) kit_base=bound(g.base+dir*9,0,kit_rows(g.model)-g.rows);
            else base_pitch=bound(g.base+dir*12,1,121-g.rows);
        } else if(i==4) roll_set_note(ui.row,ui.rollnote,0,1);
        else undo_edit();
        return 1;
    }
    int action=0,step=ui.row,hit=ui.row,note=ui.rollnote,duration=1;
    if(inside(g.grid,x,y)) {
        step=g.first+(x-g.grid.x)*g.columns/g.grid.w;
        if(step>=g.length) return 0;
        if(!roll_same_lanes(step)) {
            ui.row=step;
            int n=song.clip[ui.scene][ui.track].steps[step].note;
            ui.rollnote=n?n:60;
            return 1;
        }
        note=roll_lane_note(&g,(y-g.grid.y)*g.rows/g.grid.h);
        hit=step;
        for(int start=hit;start>=0;start--) {
            if(!roll_same_lanes(start)) continue;
            int v=roll_voice(start,note);
            if(v<0) {if(g.kit) break;continue;}
            int d=g.kit?1:bound(song.lengths[ui.scene][ui.track][start][v],1,STEPS);
            if(start+d<=hit) break;
            step=start;duration=d;
            int within=(x-g.grid.x)*g.columns%g.grid.w;
            int end_handle=!g.kit && hit==start+d-1 && within>g.grid.w*2/3;
            action=end_handle?WRITE_NOTE:MOVE_NOTE;
            break;
        }
        if(!action) action=WRITE_NOTE;
    } else if(inside(g.velocity,x,y) && roll_voice(step,note)>=0) action=SET_VELOCITY;
    if(!action) return 0;
    drag.finger=f->fingerId;drag.device=f->touchId;drag.project=&song;drag.deck=deck_id();
    drag.action=action;drag.track=ui.track;drag.scene=ui.scene;drag.length=song.clip[ui.scene][ui.track].length;
    drag.type=song.patch[selected_patch()].type;drag.kit=g.model;drag.step=step;drag.pitch=note;
    drag.duration=duration;drag.hit_step=hit;drag.to=step;drag.target=note;
    drag.occupied=roll_voice(step,note)>=0;drag.pressed=f->timestamp;
    drag.start_x=x;drag.start_y=y;drag.moved=0;drag.view=g;move_drag(x,y);
    return 1;
}
