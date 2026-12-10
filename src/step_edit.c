#include "interface.h"
#include "settings.h"
#include "touch_roll.h"
#include <stdio.h>
#include <string.h>

enum { VELOCITY, GATE, CHANCE, RATCHET, DELAY_STEP, STEP_PATCH, MOVE_STEP, ACID_ACCENT, ACID_SLIDE, STEP_FIELDS };
const char *const step_controls[] = {
    "Velocity", "Gate", "Chance", "Ratchet", "Microtiming", "Step instrument", "Move step", "Accent", "Slide to next"
};
typedef struct {
    Step hit;
    uint8_t notes[3], velocities[3], lengths[4], timing;
} Event;
int step_pitch(int row, int voice) {
    return voice ? song.chord[ui.scene][ui.track][row][voice-1] : song.clip[ui.scene][ui.track].steps[row].note;
}
int tracker_voice(int row) {
    if (row==ui.row && ui.rollnote)
        for (int v=1; v<4; v++) if (step_pitch(row,v)==ui.rollnote) return v;
    return 0;
}
int tracker_next_voice(void) {
    int selected=tracker_voice(ui.row);
    for (int offset=1; offset<4; offset++) {
        int next=(selected+offset)%4;
        if (step_pitch(ui.row,next)) return next;
    }
    return selected;
}
static int sliced(int patch) {
    if (song.patch[patch].type!=SAMPLE || song.sample_edit[patch].mode!=SAMPLE_SLICES) return 0;
    return !sampler_has_zones(patch);
}
const char *tracker_event_label(int patch) {
    if (song.patch[patch].type==KIT) return "Pad";
    if (sliced(patch)) return "Slice";
    return "Note";
}
int tracker_uses_repeat(int patch) {
    int type=song.patch[patch].type;
    return type==KIT || (type>=KICK && type<=HAT) ||
           (type==SAMPLE && (sliced(patch) || (song.sample_edit[patch].mode==SAMPLE_SHOT && !sampler_has_zones(patch))));
}
/* A zero note requests the instrument's initial trigger. Keep unassigned
   legacy notes intact until the musician explicitly changes their pitch. */
int tracker_note(int patch, int note, int delta, int coarse) {
    int type=song.patch[patch].type;
    if (coarse) delta*=type==KIT || sliced(patch) ? 4 : 12;
    if (type==KIT) {
        int kit=song.kit[patch];
        int row=note?kit_note_row(kit,note):0;
        if (!note && kit==USER_KIT) {
            for (int pad=0;pad<SAMPLE_ZONES;pad++) {
                const SampleZone *zone=&song.play[patch].zone[pad];
                if (zone->wav[0][0] || zone->wav[1][0]) {row=pad;break;}
            }
        }
        return kit_row_note(kit,bound(row+delta,0,kit_rows(kit)-1));
    }
    int root=song.sample_opts[patch].root;
    if (sliced(patch))
        return bound((note?note:bound(root,1,120))+delta,bound(root,1,120),bound(root+(2<<song.sample_edit[patch].slices)-1,1,120));
    int initial=type==SAMPLE || type==GRANULAR ? root : instrument_key(type);
    return bound((note?note:initial)+delta,1,120);
}
void tracker_note_text(int patch, int note, char *out, int size) {
    if (!note) {snprintf(out,size,"---");return;}
    if (song.patch[patch].type==KIT) {
        int kit=song.kit[patch],row=kit_note_row(kit,note);
        if (kit_row_note(kit,row)==note) {
            snprintf(out,size,"%s",tr(kit_row_name(kit,row)));
            return;
        }
    }
    if (sliced(patch)) {
        int index=note-song.sample_opts[patch].root;
        if (index>=0 && index<(2<<song.sample_edit[patch].slices))
            snprintf(out,size,tr("Slice %02d"),index+1);
        else snprintf(out,size,tr("Unmapped %d"),note);
        return;
    }
    note_name(note,out);
}
int step_field_count(void) {
    int patch=pattern_patch(&song,ui.track,ui.scene,ui.row);
    return ladder_model(song.patch[patch].type) && song.articulation[patch].acid_wave?STEP_FIELDS:ACID_ACCENT;
}
static Event clipboard;
static int copied;

static Event read_event(int r) {
    int s = ui.scene, t = ui.track;
    Event e = {.hit = song.clip[s][t].steps[r], .timing = song.timing[s][t][r]};
    memcpy(e.notes, song.chord[s][t][r], sizeof e.notes);
    memcpy(e.velocities, song.chord_velocity[s][t][r], sizeof e.velocities);
    memcpy(e.lengths, song.lengths[s][t][r], sizeof e.lengths);
    return e;
}
static void write_event(int r, Event e) {
    int s = ui.scene, t = ui.track;
    song.clip[s][t].steps[r] = e.hit;
    song.timing[s][t][r] = e.timing;
    memcpy(song.chord[s][t][r], e.notes, sizeof e.notes);
    memcpy(song.chord_velocity[s][t][r], e.velocities, sizeof e.velocities);
    memcpy(song.lengths[s][t][r], e.lengths, sizeof e.lengths);
}
void step_value(int f, char *buf, int cap) {
    Event e = read_event(ui.row);
    if (f == MOVE_STEP) snprintf(buf, cap, "%02d", ui.row + 1);
    else if (!e.hit.note) snprintf(buf, cap, "--");
    else if(f==ACID_ACCENT || f==ACID_SLIDE)
        snprintf(buf,cap,"%s",(f==ACID_ACCENT?e.hit.vel>=104:e.hit.gate==100)?"On":"Off");
    else if (f == DELAY_STEP) snprintf(buf, cap, "+%d / 24", e.timing);
    else if (f == STEP_PATCH) {
        if (!song.track[ui.track].free_mode) snprintf(buf, cap, "Track mode");
        else if (e.hit.patch) snprintf(buf, cap, "Patch %02d", e.hit.patch);
        else snprintf(buf, cap, "Follow clip");
    } else {
        int vel=roll_note_velocity(ui.row,tracker_voice(ui.row));
        int val[] = {vel, e.hit.gate, e.hit.chance, e.hit.repeat};
        snprintf(buf, cap, "%d%s", val[f], f == GATE || f == CHANCE ? "%" : f == RATCHET ? "x" : "");
    }
}
static void edit_value(Clip *clip, int delta) {
    int r = ui.row, f = ui.step_field;
    Event e = read_event(r);
    if (f == MOVE_STEP) {
        int dest = bound(r + delta, 0, clip->length ? clip->length - 1 : 0);
        if (dest == r) return;
        remember_edit();
        write_event(r, read_event(dest));
        write_event(dest, e);
        ui.row = dest;
    } else {
        if (!e.hit.note) { notice("Add or paste a note first"); return; }
        if (f==VELOCITY) {
            int voice=tracker_voice(r),old=roll_note_velocity(r,voice),next=bound(old+delta,1,127);
            if (next!=old) {remember_edit();set_voice_velocity(r,voice,next);}
            return;
        }
        if(f==ACID_ACCENT || f==ACID_SLIDE) {
            uint8_t *value=f==ACID_ACCENT?&e.hit.vel:&e.hit.gate;
            int on=f==ACID_ACCENT?*value>=104:*value==100;
            if(on==(delta>0)) return;
            remember_edit();*value=f==ACID_ACCENT?(delta>0?116:88):(delta>0?100:75);
            write_event(r,e);ui.dirty=1;return;
        }
        if (f == STEP_PATCH && !song.track[ui.track].free_mode) {
            notice("Enable Free in Track / clip"); return;
        }
        uint8_t *values[] = {&e.hit.vel, &e.hit.gate, &e.hit.chance, &e.hit.repeat, &e.timing, &e.hit.patch};
        const int lo[] = {1,1,0,1,0,0}, hi[] = {127,100,100,4,23,PATCHES};
        int next = bound(*values[f] + delta, lo[f], hi[f]);
        if (next == *values[f]) return;
        remember_edit();
        *values[f] = next;
        write_event(r, e);
    }
    ui.dirty = 1;
}
static void apply_tool(Clip *clip) {
    int n = clip->length, delta = ui.tool_amount;
    if (!n) { notice("Clip is empty"); return; }
    Event events[STEPS];
    for (int i=0; i<n; i++) events[i] = read_event(i);
    if (ui.tool_field == 2) {
        if (n > STEPS/2) { notice("Maximum length is 128 steps"); return; }
        for (int i=n; i<2*n; i++) {
            if (clip->steps[i].note) { notice("Extend length to reveal existing notes first"); return; }
        }
        remember_edit();
        for (int i=0; i<n; i++) write_event(n+i, events[i]);
        clip->length = n*2;
        ui.length_draft = clip->length;
        notice("Pattern doubled");
    } else if (ui.tool_field == 0) {
        int shift = (delta % n + n) % n;
        if (!shift) return;
        remember_edit();
        for (int i=0; i<n; i++) write_event((i+shift)%n, events[i]);
        ui.row = (ui.row+shift)%n;
        notice("Pattern rotated");
    } else {
        if (!delta) return;
        for (int i=0; i<n; i++) {
            uint8_t *notes[] = {&events[i].hit.note, &events[i].notes[0], &events[i].notes[1], &events[i].notes[2]};
            for (int j=0; j<4; j++) {
                if (!*notes[j]) continue;
                int pitch = *notes[j] + delta;
                if (pitch<1 || pitch>120) { notice("Outside MIDI note range"); return; }
                *notes[j] = pitch;
            }
        }
        remember_edit();
        for (int i=0; i<n; i++) write_event(i, events[i]);
        if (ui.length_return == ROLL) ui.rollnote = bound(ui.rollnote+delta,1,120);
        notice("Pattern transposed");
    }
    ui.dirty = 1;
}
void step_input(int k) {
    Clip *clip = &song.clip[ui.scene][ui.track];
    int last = clip->length ? clip->length-1 : 15;
    ui.row = bound(ui.row,0,last);
    if (k==MENU && ui.modal==STEP_DETAIL) {ui.modal=PATTERN_LENGTH;return;}
    if (k == B || k == MENU) { ui.modal = ui.length_return; return; }
    if (k == START) { transport(); return; }
    int delta = k == LEFT ? -1 : k == RIGHT ? 1 : 0;
    if (ui.modal == PATTERN_TOOLS) {
        if (k == X) ui.modal = PATTERN_LENGTH;
        if (k == UP || k == DOWN) ui.tool_field = bound(ui.tool_field + (k == UP ? -1 : 1),0,2);
        if (delta && ui.tool_field != 2) ui.tool_amount = bound(ui.tool_amount + delta,1-STEPS,STEPS-1);
        if (k == A) apply_tool(clip);
        return;
    }
    ui.step_field=bound(ui.step_field,0,step_field_count()-1);
    if (k == X) { ui.tool_amount = 1; ui.tool_field = 0; ui.modal = PATTERN_TOOLS; return; }
    if (k == UP || k == DOWN) ui.step_field = bound(ui.step_field + (k == UP ? -1 : 1),0,step_field_count()-1);
    if (k == L || k == R) ui.row = bound(ui.row + (k == L ? -1 : 1),0,last);
    if (delta) edit_value(clip, delta);
    if (k == A) {
        if (!clip->steps[ui.row].note) {
            remember_edit();
            ensure_pattern();
            int n = ui.length_return == ROLL ? ui.rollnote : tracker_note(selected_patch(),0,0,0);
            clip->steps[ui.row] = (Step){n,96,90,100,1,clip->steps[ui.row].patch};
            ui.dirty = 1;
        }
        preview(ui.track, ui.scene, ui.row);
    }
    if (k == Y) { clipboard = read_event(ui.row); copied = 1; notice("Step copied"); }
    if (k == SELECT) {
        if (!copied) { notice("Copy a step with Y first"); return; }
        remember_edit();
        ensure_pattern();
        write_event(ui.row,clipboard);
        ui.dirty = 1;
        notice("Step pasted");
    }
}
