#include "library.h"
#include "touch_roll.h"
#include "live_surface.h"
#include "studio.h"
#include <stdlib.h>
#include <string.h>

SurfaceLayout surface_layout(int h) {
    SurfaceLayout l = {0};
    int pad_h = h >= 900 ? 144 : 102;
    for (int i = 0; i < 6; i++)
        l.pads[i] = (SDL_Rect){24 + i % 3 * 328, 102 + i / 3 * (pad_h + 8), 320, pad_h};
    int y = l.pads[5].y + pad_h + 18;
    l.xy = (SDL_Rect){24, y, 976, h - 174 - y};
    l.fader = (SDL_Rect){24, h - 144, 976, 76};
    l.mode = (SDL_Rect){746, 16, 254, 68};
    l.graph = (SDL_Rect){48, 155, 928, h - 345};
    l.slider = (SDL_Rect){48, h - 148, 928, 82};
    l.prev = (SDL_Rect){48, 167, 130, 88};
    l.next = (SDL_Rect){846, 167, 130, 88};
    for(int i=0;i<3;i++) l.banks[i]=(SDL_Rect){466+i*180,16,170,76};
    for(int i=0;i<6;i++) l.strips[i]=(SDL_Rect){291,116+i*(h-250)/6,665,(h-250)/6-10};
    l.mute=(SDL_Rect){32,h-115,205,83};l.solo=(SDL_Rect){249,h-115,205,83};
    l.reset_mix=(SDL_Rect){466,h-115,246,83};l.all_sends=(SDL_Rect){724,h-115,267,83};
    l.envelope=(SDL_Rect){70,302,884,h-440};
    l.grain_wave=(SDL_Rect){32,108,960,h-503};
    for(int i=0;i<3;i++) l.grain_sliders[i]=(SDL_Rect){300,h-378+i*82,680,68};
    for(int i=0;i<5;i++) l.grain_buttons[i]=(SDL_Rect){30+194*i,h-116,185,88};
    for(int i=0;i<2;i++) l.take[i]=(SDL_Rect){36+i*486,h/2-85,465,170};
    return l;
}
static int show_notes=1;
void surface_show_notes(int enabled) {surface_cancel();show_notes=enabled;}
static Project *pinned_project;
static SurfaceEq pinned_eq;
int surface_is_pinned(void) {
    return pinned_project && pinned_project==&song && song.rack[pinned_eq.channel][pinned_eq.slot].device.type==EQ_DEVICE;
}
SurfaceEq surface_eq(void) {
    return surface_is_pinned()?pinned_eq:(SurfaceEq){ui.page==MASTER?TRACKS:ui.track,ui.rack,ui.band};
}
void surface_unpin(void) { surface_cancel();pinned_project=NULL; }
void surface_replace_slot(FxSlot *slot) {
    if(pinned_project && slot==&pinned_project->rack[pinned_eq.channel][pinned_eq.slot]) surface_unpin();
}
SurfaceFx surface_fx(void) {
    if(ui.page==SENDS) return (SurfaceFx){&song.returns[ui.rack],&song.bus_model[ui.rack],
        &song.return_character[ui.rack],&song.bus_creative[ui.rack]};
    int channel=ui.page==MASTER?TRACKS:ui.track;
    FxSlot *slot=edit_slot();
    return (SurfaceFx){&slot->device,&song.rack_model[channel][ui.rack],&slot->character,&song.rack_creative[channel][ui.rack]};
}
uint8_t *surface_dx_envelope(void) {
    Knob k[64];int n=studio_knobs(k);
    const char *label=n?k[bound(ui.param,0,n-1)].label:"";
    uint8_t *data=song.sound[selected_patch()].dx;
    if(!strncmp(label,"Pitch ",6)) return data+126;
    if(!strncmp(label,"Rate ",5) || !strncmp(label,"Level ",6) || !strcmp(label,"Operator")) return data+(5-ui.op)*21;
    return NULL;
}
void dx_points(SDL_Rect r,const uint8_t *eg,SDL_Point pt[5]) {
    int w=r.w/4;
    pt[0]=(SDL_Point){r.x,r.y+r.h-eg[7]*r.h/99};
    for(int i=0;i<4;i++) pt[i+1]=(SDL_Point){r.x+i*w+12+(99-eg[i])*(w-24)/99,r.y+r.h-eg[i+4]*r.h/99};
}
int surface_page(void) {
    if (ui.library_only) return SURFACE_IDLE;
    if (ui.modal==NONE && surface_is_pinned()) return SURFACE_EQ;
    int dual=companion_active();
    if(dual && (ui.modal==SAMPLE_TAKE || ui.modal==RESAMPLE_TAKE)) return SURFACE_CAPTURE;
    if(dual && ui.modal==NONE && ui.page==MIXER) return SURFACE_MIXER;
    if(dual && ui.modal==NONE && ui.panel<=1) {
        if(ui.page==INSTRUMENT && ui.instrument_open==EDIT_ENGINE && ui.rack>0) {
            if(song.patch[selected_patch()].type==GRANULAR && (instrument_section()==6 || instrument_section()==2))
                return SURFACE_GRAIN;
            if(instrument_section()==3) {
                if(song.patch[selected_patch()].type==DX && surface_dx_envelope()) return SURFACE_DX_ENV;
                Knob k[64];int n=studio_knobs(k);
                Patch *p=&song.patch[selected_patch()];
                void *v=n?k[bound(ui.param,0,n-1)].value:NULL;
                if(!ui.panel || v==&p->attack || v==&p->decay || v==&p->sustain || v==&p->release) return SURFACE_ENVELOPE;
            }
            return SURFACE_PARAMETER;
        }
        if(((ui.page==PROCESS || ui.page==MASTER) && ui.rack<RACK_SLOTS) || (ui.page==SENDS && ui.rack<SEND_COUNT)) {
            int type=surface_fx().device->type;
            if(type==EQ_DEVICE && ui.page!=SENDS) return SURFACE_EQ;
            if(type==DRIVE) return SURFACE_DRIVE;
            if(type==SHAPER_DEVICE) return SURFACE_CURVE;
            if(type) return SURFACE_PARAMETER;
        }
    }
    if(ui.modal==ROLL) return show_notes || !companion_active()?SURFACE_ROLL:SURFACE_LIVE;
    if(companion_active() && show_notes && ui.modal==NONE && ui.page==SESSION && !ui.scene_col) return SURFACE_ROLL;
    if (ui.modal == NONE && ui.panel == 1) {
        if ((ui.page == PROCESS || ui.page == MASTER) && ui.rack < RACK_SLOTS &&
            edit_slot()->device.type == EQ_DEVICE) return SURFACE_EQ;
        if ((ui.page == INSTRUMENT && ui.instrument_open == EDIT_ENGINE && ui.rack > 0) ||
            ui.page == PROCESS || ui.page == SENDS || ui.page == MASTER) return SURFACE_PARAMETER;
    }
    if(companion_active() && ui.modal==TRACKER) return show_notes?SURFACE_ROLL:SURFACE_LIVE;
    if(companion_active() && ((ui.modal==NONE && !(ui.page==SESSION && !ui.scene_col && !show_notes)) ||
       (ui.modal==HOME && ui.cue_library))) return SURFACE_CONTEXT;
    if (ui.modal == NONE || ui.modal == PERFORM || (ui.modal == HOME && ui.cue_library))
        return SURFACE_LIVE;
    return SURFACE_IDLE;
}

typedef struct {
    int control, page, deck, track, rack, ui_page, parameter, band, selected_patch, engine, op, osc, drum;
    SurfaceEq eq;
    void *binding;
    int fader_offset, fx_type;
    SDL_TouchID device;
    SDL_FingerID finger;
} Contact;
static Contact contacts[10];
static int contains(SDL_Rect r, int x, int y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}
static int position(int p, int start, int span, int max) {
    return (bound(p - start, 0, span - 1) * max + (span - 1) / 2) / (span - 1);
}
static int is_pad(int c) { return c >= PAD_FIRST && c <= PAD_LAST; }
int surface_pad_held(void) {
    for (size_t i = 0; i < SDL_arraysize(contacts); i++)
        if (is_pad(contacts[i].control)) return 1;
    return 0;
}
int surface_has_contacts(void) {
    if(roll_gesture_active()) return 1;
    for(size_t i=0;i<SDL_arraysize(contacts);i++) if(contacts[i].control) return 1;
    return 0;
}
static void release(Contact *c) {
    if (is_pad(c->control)) live_pad_up(live_keys[c->control - PAD_FIRST], 2);
    c->control = 0;
}
void surface_cancel(void) {
    roll_cancel_gesture();
    for (size_t i = 0; i < SDL_arraysize(contacts); i++) release(&contacts[i]);
}
static void *parameter_binding(void) {
    Knob k[64];
    int n = studio_knobs(k);
    return ui.param >= 0 && ui.param < n ? k[ui.param].value : NULL;
}
/* Noncontinuous fields retain their normal hardware action. */
int surface_parameter_action(Knob k) {
    if(k.format==K_EFFECT || k.format==K_TIME_MODEL || k.format==K_REMOVE_EFFECT ||
       k.format==K_INPUT || (k.format==K_SEND && k.index<0) || (k.format==K_FIELD && !k.max)) return A;
    return RIGHT;
}
void surface_validate(void) {
    roll_validate_gesture();
    for (size_t i = 0; i < SDL_arraysize(contacts); i++) {
        Contact *c = &contacts[i];
        if (!c->control) continue;
        int valid = c->deck == deck_id() && c->page == surface_page();
        if (valid && c->control == LIVE_FADER && !deck_state()) valid=0;
        if(valid && (c->page==SURFACE_MIXER || c->page==SURFACE_ENVELOPE)) {
            valid=c->track==ui.track && (c->page==SURFACE_MIXER || c->selected_patch==selected_patch());
        }
        if(valid && (c->page==SURFACE_DRIVE || c->page==SURFACE_CURVE)) {
            valid=c->ui_page==ui.page && c->track==ui.track && c->rack==ui.rack && c->fx_type==surface_fx().device->type;
        }
        if(valid && c->page==SURFACE_GRAIN)
            valid=c->track==ui.track && c->rack==ui.rack && c->selected_patch==selected_patch();
        if(valid && c->page==SURFACE_DX_ENV) valid=c->track==ui.track && c->selected_patch==selected_patch() && c->binding==surface_dx_envelope();
        if(valid && c->page==SURFACE_EQ) {
            SurfaceEq eq=surface_eq();
            valid=c->eq.channel==eq.channel && c->eq.slot==eq.slot && c->eq.band==eq.band;
        }
        if (valid && c->page == SURFACE_PARAMETER) {
            valid = c->track == ui.track && c->ui_page == ui.page && c->rack == ui.rack && c->band == ui.band;
            if (valid && c->page == SURFACE_PARAMETER) {
                int patch = selected_patch();
                valid = c->parameter == ui.param && c->selected_patch == patch && c->engine == song.patch[patch].type &&
                        c->op == ui.op && c->osc == ui.osc && c->drum == ui.drum && c->binding == parameter_binding();
            }
        }
        if (!valid) release(c);
    }
}
void envelope_points(SDL_Rect r,const Patch *p,SDL_Point pt[5]) {
    int w=r.w/3-14,base=r.y+r.h;
    pt[0]=(SDL_Point){r.x,base};
    pt[1]=(SDL_Point){r.x+p->attack*w/100,r.y};
    pt[2]=(SDL_Point){r.x+r.w/3+p->decay*w/100,base-p->sustain*r.h/100};
    pt[3]=(SDL_Point){r.x+2*r.w/3,pt[2].y};
    pt[4]=(SDL_Point){pt[3].x+14+p->release*w/100,base};
}
static uint8_t *mix_value(int track,int ctl){
    if(ctl==MIX_LEVEL)return &song.track[track].level;
    if(ctl==MIX_PAN)return &song.track[track].pan;
    return send_amount(track,ui.mix_bank*4+ctl-MIX_SEND_A);
}
static int control_at(int page, const SurfaceLayout *l, int x, int y) {
    if(page==SURFACE_CAPTURE) {
        for(int i=0;i<2;i++) if(contains(l->take[i],x,y))return TAKE_KEEP+i;
        return 0;
    }
    if(page==SURFACE_GRAIN) {
        if(contains(l->mode,x,y)) return OPEN_BANKS;
        if(contains(l->grain_wave,x,y))return GRAIN_SEEK;
        for(int i=0;i<3;i++) if(contains(l->grain_sliders[i],x,y))return GRAIN_SIZE+i;
        for(int i=0;i<5;i++) if(contains(l->grain_buttons[i],x,y))return GRAIN_WAV+i;
        return 0;
    }
    if(page==SURFACE_MIXER){
        for(int i=0;i<3;i++) if(contains(l->banks[i],x,y))return MIX_BANK_A+i;
        for(int i=0;i<6;i++) if(contains(l->strips[i],x,y)) {
            if(i>=2 && !song.returns[ui.mix_bank*4+i-2].type) return 0;
            return MIX_LEVEL+i;
        }
        if(contains(l->mute,x,y))return MIX_MUTE;
        if(contains(l->solo,x,y))return MIX_SOLO;
        if(contains(l->reset_mix,x,y))return MIX_RESET;
        if(contains(l->all_sends,x,y))return MIX_ALL_SENDS;
    }
    if(ui.page==INSTRUMENT && ui.instrument_open==EDIT_ENGINE &&
       (page==SURFACE_ENVELOPE || page==SURFACE_DX_ENV || page==SURFACE_PARAMETER) && contains(l->mode,x,y)) return OPEN_BANKS;
    if(page==SURFACE_DRIVE || page==SURFACE_CURVE) {
        if(contains(l->graph,x,y)) return FX_GRAPH;
        if(contains(l->slider,x,y)) return FX_AMOUNT;
    }
    if(page==SURFACE_ENVELOPE || page==SURFACE_DX_ENV){
        if(contains(l->prev,x,y))return PARAM_PREV;
        if(contains(l->next,x,y))return PARAM_NEXT;
        SDL_Rect r=l->envelope;r.x-=35;r.y-=35;r.w+=70;r.h+=70;
        if(contains(r,x,y))return ENV_HANDLE;
    }
    if (page == SURFACE_LIVE) {
        for (int i = 0; i < 6; i++) if (contains(l->pads[i], x, y)) return PAD_FIRST + i;
        if (contains(l->xy, x, y)) return LIVE_XY;
        if (contains(l->fader, x, y) && deck_state()) return LIVE_FADER;
        if (contains(l->mode, x, y)) return LIVE_MODE;
        if(companion_active() && (ui.modal==ROLL || ui.modal==TRACKER || (ui.modal==NONE && ui.page==SESSION && !ui.scene_col)) &&
           contains((SDL_Rect){481,17,217,66},x,y)) return SHOW_NOTES;
    } else if (page == SURFACE_EQ) {
        if (companion_active() && contains(l->mode,x,y)) return EQ_PIN;
        if (contains(l->graph, x, y)) return EQ_GRAPH;
        if (contains(l->slider, x, y)) return EQ_Q;
    } else if (page == SURFACE_PARAMETER) {
        if (contains(l->slider, x, y)) return PARAM_SLIDER;
        if (contains(l->prev, x, y)) return PARAM_PREV;
        if (contains(l->next, x, y)) return PARAM_NEXT;
    }
    return 0;
}
static void move(Contact *c, const SurfaceLayout *l, int x, int y) {
    if(c->control>=GRAIN_SEEK && c->control<=GRAIN_SCATTER) {
        int id=c->selected_patch;
        int seek=c->control==GRAIN_SEEK;
        SDL_Rect r=seek?l->grain_wave:l->grain_sliders[c->control-GRAIN_SIZE];
        uint8_t *values[]={&song.articulation[id].grain_position,&song.patch[id].tone,
                           &song.sound[id].lfo_rate,&song.patch[id].shape};
        int v=position(x,r.x,r.w,100);
        if(seek && song.sample_opts[id].reverse) v=100-v;
        uint8_t *target=values[c->control-GRAIN_SEEK];
        if(*target!=v) {*target=v;mark_preset_edit(&song,id);ui.dirty=1;}
        return;
    }
    if(c->control>=MIX_LEVEL && c->control<=MIX_SEND_D){
        SDL_Rect r=l->strips[c->control-MIX_LEVEL];
        int raw=position(x,r.x,r.w,100);
        int v=raw==0||raw==100?raw:bound(raw+c->fader_offset,0,100);
        uint8_t *dst=mix_value(c->track,c->control);
        if(*dst!=v){*dst=v;ui.dirty=1;}return;
    }
    if(c->control==FX_GRAPH || c->control==FX_AMOUNT) {
        SurfaceFx fx=surface_fx();uint8_t *primary;int value,second=-1;
        if(c->control==FX_AMOUNT) {
            primary=c->page==SURFACE_DRIVE?&fx.device->mix:&fx.curve->depth;
            value=position(x,l->slider.x,l->slider.w,100);
        } else if(c->page==SURFACE_DRIVE) {
            primary=&fx.device->amount;value=position(x,l->graph.x,l->graph.w,100);
            second=100-position(y,l->graph.y,l->graph.h,100);
        } else {
            primary=&fx.curve->points[c->band];value=100-position(y,l->graph.y,l->graph.h,100);
        }
        if(*primary!=value) {*primary=value;ui.dirty=1;}
        if(second>=0 && *fx.bias!=second) {*fx.bias=second;ui.dirty=1;}
        return;
    }
    if(c->control==ENV_HANDLE && c->page==SURFACE_DX_ENV) {
        uint8_t *eg=c->binding;int i=c->band-1;
        SDL_Rect r=l->envelope;int w=r.w/4;
        int rate=99-position(x,r.x+i*w+12,w-23,99),level=99-position(y,r.y,r.h+1,99);
        if(eg[i]!=rate || eg[4+i]!=level) {
            eg[i]=rate;eg[4+i]=level;mark_preset_edit(&song,c->selected_patch);ui.dirty=1;
        }
        return;
    }
    if(c->control==ENV_HANDLE){
        Patch *p=&song.patch[c->selected_patch];Patch before=*p;SDL_Rect r=l->envelope;int w=r.w/3-14;
        if(c->band==1)p->attack=position(x,r.x,w+1,100);
        if(c->band==2){p->decay=position(x,r.x+r.w/3,w+1,100);p->sustain=100-position(y,r.y,r.h+1,100);}
        if(c->band==4)p->release=position(x,r.x+2*r.w/3+14,w+1,100);
        if(before.attack!=p->attack || before.decay!=p->decay || before.sustain!=p->sustain || before.release!=p->release) {
            mark_preset_edit(&song,c->selected_patch);ui.dirty=1;
        }
        return;
    }
    switch (c->control) {
    case LIVE_XY:
        if (((ui.punch && !ui.xy) || quick_punching()) && !live_held()) break;
        master_x = position(x, l->xy.x, l->xy.w, 100);
        master_y = 100 - position(y, l->xy.y, l->xy.h, 100);
        break;
    case LIVE_FADER:
        if (deck_state()) {
            ui.manualfade = bound(position(x, l->fader.x, l->fader.w, 100)+c->fader_offset,0,100);
            deck_manual(ui.manualfade);
        }
        break;
    case EQ_GRAPH: case EQ_Q: {
        Band *b = &song.rack[c->eq.channel][c->eq.slot].eq[c->eq.band];
        Band before = *b;
        if (c->control == EQ_Q) b->q = position(x, l->slider.x, l->slider.w, 100);
        else {
            b->freq = position(x, l->graph.x, l->graph.w, 100);
            b->gain = 36 - position(y, l->graph.y, l->graph.h, 36);
        }
        if (b->freq != before.freq || b->gain != before.gain || b->q != before.q) ui.dirty = 1;
        break;
    }
    case PARAM_SLIDER: {
        int value, low, high;
        if (studio_slider(&value, &low, &high, 0, 0))
            studio_slider(&value, &low, &high, 1, low + position(x, l->slider.x, l->slider.w, high-low));
        break;
    }
    }
}
int surface_touch(Uint32 type, SDL_TouchID device_id, SDL_FingerID finger,
                  int x, int y, const SurfaceLayout *l, int page) {
    surface_validate();
    Contact *empty = NULL;
    for (size_t i = 0; i < SDL_arraysize(contacts); i++) {
        Contact *c = &contacts[i];
        if (!c->control) { if (!empty) empty = c; continue; }
        if (device_id != c->device || finger != c->finger) continue;
        if (type == SDL_FINGERUP) release(c);
        else if (type == SDL_FINGERMOTION) move(c, l, x, y);
        return 1;
    }
    if (type != SDL_FINGERDOWN || !empty) return 0;
    int ctl = control_at(page, l, x, y);
    if (!ctl) return 0;
    for (size_t i = 0; i < SDL_arraysize(contacts); i++)
        if (contacts[i].control == ctl) return 0;
    if(ctl==TAKE_KEEP || ctl==TAKE_CANCEL) {
        surface_cancel();stage_input(ctl==TAKE_KEEP?A:B);return 1;
    }
    if(ctl>=GRAIN_WAV && ctl<=GRAIN_PLAY) {
        int id=selected_patch();
        if(ctl==GRAIN_FREEZE) {
            song.articulation[id].grain_freeze^=1;mark_preset_edit(&song,id);ui.dirty=1;
        } else if(ctl==GRAIN_PLAY) studio_input(X);
        else {
            surface_cancel();
            if(ctl==GRAIN_WAV) open_files(BROWSE_SAMPLE);
            if(ctl==GRAIN_MIC) sample_capture();
            if(ctl==GRAIN_RECORD) sample_resample();
        }
        return 1;
    }
    if(ctl==OPEN_BANKS) {surface_cancel();studio_input(Y);return 1;}
    if (ctl==SHOW_NOTES) {surface_show_notes(1);return 1;}
    if (ctl == LIVE_MODE) {
        surface_cancel();quick_punch_release();live_clear();master_x=50;master_y=0;ui.punch^=1;
        return 1;
    }
    if(ctl==PARAM_SLIDER && page==SURFACE_PARAMETER) {
        Knob fields[64];int n=studio_knobs(fields);
        int value,low,high;
        if(ui.param>=0 && ui.param<n && !studio_slider(&value,&low,&high,0,0)) {
            int key=surface_parameter_action(fields[ui.param]);
            if(key==RIGHT && x<l->slider.x+l->slider.w/2) key=LEFT;
            ui.panel=1;studio_input(key);return 1;
        }
    }
    if (ctl == PARAM_NEXT || ctl == PARAM_PREV) {
        ui.panel=1;studio_input(ctl == PARAM_PREV ? UP : DOWN);
        surface_validate();
        return 1;
    }
    if (ctl==EQ_PIN) {
        SurfaceEq eq=surface_eq();
        if(surface_is_pinned()) surface_unpin();
        else {surface_cancel();pinned_eq=eq;pinned_project=&song;}
        return 1;
    }
    SurfaceEq eq={0};
    if(page==SURFACE_EQ) eq=surface_eq();
    if (ctl == EQ_GRAPH) {
        Band *bands = song.rack[eq.channel][eq.slot].eq;
        int nearest = 0, best = 0x7fffffff;
        for (int i = 0; i < 4; i++) {
            int dx = x - (l->graph.x + bands[i].freq * (l->graph.w-1) / 100);
            int dy = y - (l->graph.y + (36-bands[i].gain) * (l->graph.h-1) / 36);
            int d = dx*dx + dy*dy;
            if (d < best) {best=d;nearest=i;}
        }
        eq.band=nearest;
        if(surface_is_pinned()) pinned_eq.band=nearest;
        if(ui.modal==NONE && (ui.page==MASTER || ui.page==PROCESS) &&
           (ui.page==MASTER?TRACKS:ui.track)==eq.channel && ui.rack==eq.slot) {ui.band=nearest;ui.param=2;}
    }
    if(ctl>=MIX_BANK_A && ctl<=MIX_BANK_I) {
        surface_cancel();
        ui.mix_bank=ctl-MIX_BANK_A;
        if(ui.mix_lane>=2 && (ui.mix_lane-2)/4!=ui.mix_bank) ui.mix_lane=0;
        return 1;
    }
    if(ctl==MIX_RESET){reset_mix_switches();return 1;}
    if(ctl==MIX_ALL_SENDS){studio_shortcut(PROCESS);ui.rack=RACK_SLOTS;ui.panel=1;return 1;}
    if(ctl==MIX_MUTE || ctl==MIX_SOLO){studio_input(ctl==MIX_MUTE?X:Y);return 1;}
    int offset=0,handle=ui.band;
    if(ctl>=MIX_LEVEL && ctl<=MIX_SEND_D){
        SDL_Rect r=l->strips[ctl-MIX_LEVEL];
        offset=*mix_value(ui.track,ctl)-position(x,r.x,r.w,100);
        if(abs(offset)>8)return 0;
    }
    if(ctl==FX_GRAPH && page==SURFACE_CURVE) {
        handle=bound((8*(x-l->graph.x)+l->graph.w/2)/l->graph.w,0,7);ui.curve_point=handle;
    }
    if(ctl==ENV_HANDLE){
        SDL_Point points[5];
        if(page==SURFACE_DX_ENV) dx_points(l->envelope,surface_dx_envelope(),points);
        else envelope_points(l->envelope,&song.patch[selected_patch()],points);
        int best=40*40;handle=0;
        for(int i=1;i<=4;i++){if(i==3 && page!=SURFACE_DX_ENV)continue;int dx=x-points[i].x,dy=y-points[i].y,d=dx*dx+dy*dy;if(d<best){best=d;handle=i;}}
        if(!handle)return 0;
    }
    if (ctl==LIVE_FADER) {
        offset=deck_fader_target()-position(x,l->fader.x,l->fader.w,100);
        if (abs(offset)>5) return 0;
    }
    int patch=selected_patch();
    *empty=(Contact){.control=ctl,.page=page,.deck=deck_id(),.track=ui.track,.ui_page=ui.page,.rack=ui.rack,
        .eq=eq,.band=handle,.parameter=ui.param,.selected_patch=patch,.engine=song.patch[patch].type,
        .op=ui.op,.osc=ui.osc,.drum=ui.drum,.binding=page==SURFACE_PARAMETER?parameter_binding():page==SURFACE_DX_ENV?surface_dx_envelope():NULL,
        .fx_type=(page==SURFACE_CURVE || page==SURFACE_DRIVE)?surface_fx().device->type:0,
        .fader_offset=offset,.device=device_id,.finger=finger};
    if (is_pad(ctl)) live_pad_down(live_keys[ctl-PAD_FIRST],2);
    else if(ctl!=LIVE_FADER && ctl!=ENV_HANDLE && (ctl<MIX_LEVEL || ctl>MIX_SEND_D)) move(empty,l,x,y);
    return 1;
}
