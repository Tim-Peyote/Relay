#include "native_instruments.h"
#include "studio.h"
#include "touch_roll.h"
#include "settings.h"
#include "interface.h"
#include "live_surface.h"
#include "library.h"
#include "factory_cues.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
static int overwrite_guard;
static int home_return = SESSION;
static Project prepared;
static struct {
    Project project;
    char path[512],error[104];
    int slot,discard,demo;
    SDL_atomic_t done;
    SDL_Thread *thread;
} cue_job;
int cue_loading(void) {return cue_job.thread!=NULL || deck_warming();}
static int read_cue(void *unused) {
    (void)unused;
    int ok=cue_job.demo>=0 ? read_file(cue_job.path,&cue_job.project) : cue_job.slot>=0 ? read_slot(cue_job.slot,&cue_job.project) : read_pack(cue_job.path,&cue_job.project);
    if(!ok) snprintf(cue_job.error,sizeof cue_job.error,"Cannot read project");
    else ok=prepare_project_samples(&cue_job.project,cue_job.error,sizeof cue_job.error);
    SDL_AtomicSet(&cue_job.done,1);
    return ok;
}
/* UI stays on performance controls while this worker owns sample-library edits. */
static void start_cue_load(int slot,const char *path,int demo) {
    if(cue_loading()) {notice("Deck preparation in progress");return;}
    cue_job.slot=slot;cue_job.demo=demo;cue_job.discard=0;
    char resolved[4096];
    if(demo>=0) path=library_demo_path(demo,resolved,sizeof resolved);
    if((demo>=0 && !path) || snprintf(cue_job.path,sizeof cue_job.path,"%s",path?path:"")>=(int)sizeof cue_job.path) {notice("Cannot read project");return;}
    SDL_AtomicSet(&cue_job.done,0);
    cue_job.thread=SDL_CreateThread(read_cue,"Relay prepare deck",NULL);
    if(!cue_job.thread) {notice("Cannot start deck loader");return;}
    ui.modal=PERFORM;ui.fx_tab=1;ui.xy=0;
}
int poll_cue_load(int wait) {
    if(!cue_job.thread || (!wait && !SDL_AtomicGet(&cue_job.done))) return 0;
    int ok;
    SDL_WaitThread(cue_job.thread,&ok);
    SDL_LockAudioDevice(device);
    deck_sync();
    cue_job.thread=NULL;
    if(!wait && !cue_job.discard) {
        if(ok && deck_cue(&cue_job.project,cue_job.slot)) {
            ui.manualfade=0;
            notice(deck_following()?"Next project queued":deck_warming()?"Preparing instruments":"Deck B ready");
        } else if(!ok) notice(cue_job.error);
    }
    SDL_UnlockAudioDevice(device);
    return 1;
}
int drumengine(void) {
    return song.patch[selected_patch()].type;
}
int single_drum(void) {
    int e = drumengine();
    return e == KICK || e == SNARE || e == HAT;
}
int iskit(void) {
    return drumengine() == KIT || single_drum();
}
void open_roll(void) {
    surface_show_notes(1);
    Clip *c = &song.clip[ui.scene][ui.track];
    ui.modal = ROLL;
    ui.rolllength = 0;
    ui.row = bound(ui.row, 0, c->length ? c->length - 1 : 0);
    int n = c->steps[ui.row].note;
    int kit=song.kit[selected_patch()];
    ui.rollnote = single_drum() ? (n                       ? n
                                   : drumengine() == KICK  ? 36
                                   : drumengine() == SNARE ? 50
                                                           : 77)
                  : iskit()     ? kit_row_note(kit,kit_note_row(kit,n))
                  : n           ? n
                                : 60;
}
void stage_home(void) {
    home_return = ui.page;
    ui.modal = HOME;
    ui.homecat = ui.homepos = 0;
    ui.cue_library = 0;
    overwrite_guard = 0;
    SDL_UnlockAudioDevice(device);
    if(!finish_live_draft()) notice("Live draft write failed - check internal storage");
    library_refresh();
    SDL_LockAudioDevice(device);
    for (int i = 0; i < project_count; i++)
        if (project_slots[i] == ui.loadedslot) ui.homepos = i + 1;
}
void request_exit(void) {
    if(ui.modal==SAMPLE_TAKE || ui.modal==RESAMPLE_TAKE) {notice("A saves this take, B discards");return;}
    if (ui.modal == EXIT_APP || (ui.modal == RENAME && ui.rename_kind == NAME_SAVE_EXIT)) return;
    ui.exit_return = ui.modal;
    ui.modal = EXIT_APP;
}
static int browse_zone=-1,browse_layer,browse_patch;
static Project *browse_owner;
void open_zone_file(void) {
    open_files(BROWSE_SAMPLE);
    if(ui.modal!=FILES) return;
    browse_patch=selected_patch();browse_owner=&song;
    browse_zone=song.patch[browse_patch].type==KIT?ui.drum:ui.zone;browse_layer=ui.layer;
}
int native_browser_engine;
void open_files(int kind) {
    if(kind==BROWSE_DX) native_browser_engine=song.patch[selected_patch()].type;
    browse_zone=-1;
    ui.browser_return = ui.modal;
    SDL_UnlockAudioDevice(device);
    int ok = browser_start(kind, 0);
    SDL_LockAudioDevice(device);
    if (ok)
        ui.modal = FILES;
    else
        notice("Library unavailable");
}
/* All foreground project sources share the same read, sample preparation and
   commit path. A failed read leaves the current session and deck intact. */
enum { LOAD_SLOT, LOAD_EMPTY, LOAD_DEMO, LOAD_TEMPLATE, LOAD_DRAFT, LOAD_PACK };
typedef struct {int source,index;const char *path;char error[104];} ProjectLoad;
static const char *const project_steps[]={"Reading project","Loading samples","Preparing instruments"};
static int read_primary(void *arg,SDL_atomic_t *phase) {
    ProjectLoad *load=arg;
    int ok=0;
    switch(load->source) {
    case LOAD_SLOT: ok=read_slot(load->index,&prepared);break;
    case LOAD_EMPTY: new_empty_project(&prepared);ok=1;break;
    case LOAD_DEMO: ok=library_load_demo(&prepared,load->index);break;
    case LOAD_PACK: ok=read_pack(load->path,&prepared);break;
    default: ok=read_file(load->path,&prepared);break;
    }
    if(!ok) {snprintf(load->error,sizeof load->error,"Project or template unreadable");return 0;}
    if(load->source==LOAD_TEMPLATE) {
        clear_performance(&prepared);
        snprintf(prepared.name,sizeof prepared.name,"Untitled");
    }
    SDL_AtomicSet(phase,1);
    return prepare_project_samples(&prepared,load->error,sizeof load->error);
}
static void open_primary(int source,int index,const char *path,const char *title) {
    if(cue_loading()) {notice("Deck preparation in progress");return;}
    ProjectLoad load={.source=source,.index=index,.path=path};
    SDL_UnlockAudioDevice(device);
    int ready=run_loading(title,project_steps,3,read_primary,&load);
    if(ready) show_loading(title,project_steps[2],2,3);
    SDL_LockAudioDevice(device);
    if(!ready) {notice(load.error);return;}
    enter_prepared_session(&prepared,source==LOAD_SLOT?index:-1);
    if(source==LOAD_EMPTY || source==LOAD_DEMO || source==LOAD_TEMPLATE) ui.dirty=0;
    if(source==LOAD_SLOT) {
        SDL_UnlockAudioDevice(device);remember_slot(index);SDL_LockAudioDevice(device);
    }
}
int home_demo_index(void) {return 1+project_count+has_drafts+has_deleted;}
int home_settings_index(void) {return home_demo_index()+1;}
int home_count(void) {
    if(ui.homecat==HOME_DEMOS) return local_demo_count;
    if(ui.homecat==HOME_NEW) return 2;
    if(ui.cue_library) return 2+project_count+!!deck_previous();
    return home_settings_index()+2;
}
void home_pick(int category,int position,int open_selection) {
    if(category==HOME_DEMOS && ui.homecat!=HOME_DEMOS) {
        SDL_UnlockAudioDevice(device);refresh_local_demos();SDL_LockAudioDevice(device);
    }
    if(ui.homecat!=category || ui.homepos!=position) overwrite_guard=0;
    ui.homecat=category;
    ui.homepos=bound(position,0,home_count()>0?home_count()-1:0);
    if(open_selection) stage_input(A);
}
static void choose(int k) {
    if(ui.homecat==HOME_DEMOS && !local_demo_count) return;
    if (ui.cue_library) {
        if(ui.homecat==HOME_DEMOS) {
            if(device) start_cue_load(-1,NULL,ui.homepos);
            else if(library_load_demo(&prepared,ui.homepos) && deck_cue(&prepared,-1)) {ui.modal=PERFORM;ui.fx_tab=1;ui.manualfade=0;}
            return;
        }
        if(ui.homepos==home_count()-1) {home_pick(HOME_DEMOS,0,0);return;}
        if (ui.homepos > project_count) {
            if (deck_recall()) { ui.modal = PERFORM; ui.fx_tab = 1; ui.manualfade = 0; }
            return;
        }
        if (!ui.homepos) { open_files(BROWSE_PROJECT); return; }
        k = Y;
    }
    if (!ui.cue_library && !ui.homecat && ui.homepos > project_count) {
        if (k == A) {
            if (has_drafts && ui.homepos == project_count + 1) open_files(BROWSE_DRAFT);
            else if (has_deleted && ui.homepos == project_count + 1 + has_drafts) open_files(BROWSE_DELETED);
            else if(ui.homepos==home_demo_index()) home_pick(HOME_DEMOS,0,0);
            else if(ui.homepos==home_settings_index()) settings_open();
            else request_exit();
        }
        return;
    }
    if (ui.homecat == HOME_NEW && ui.homepos == 1) {
        open_files(BROWSE_TEMPLATE);
        return;
    }
    if (ui.homecat == 0 && ui.homepos == 0) {
        if (k == A) {
            ui.homecat = 1;
            ui.homepos = 0;
        }
        return;
    }
    if (ui.homecat && k != A) return;
    if (k == A && ui.dirty && !overwrite_guard) {
        notice("Unsaved edits: A again to replace");
        overwrite_guard = 1;
        return;
    }
    overwrite_guard = 0;
    int slot = ui.homecat == 0 ? project_slots[ui.homepos - 1] : -1;
    if(k==A) {
        if(ui.homecat==HOME_DEMOS) open_primary(LOAD_DEMO,ui.homepos,NULL,library_demo_info(ui.homepos).name);
        else if(slot>=0) open_primary(LOAD_SLOT,slot,NULL,library_slots[slot]);
        else open_primary(LOAD_EMPTY,0,NULL,"Empty Session");
    } else if(!ui.library_only && slot>=0) {
        if(device) {start_cue_load(slot,NULL,-1);return;}
        if(read_slot(slot,&prepared) && deck_cue(&prepared,slot)) {
            ui.modal=PERFORM;ui.fx_tab=1;ui.manualfade=0;
        }
    }
}
static void home_input(int k) {
    if(k==START && ui.homecat==HOME_DEMOS && !ui.cue_library) {
        /* Opening can fail or ask the player to confirm unsaved edits. */
        choose(A);
        if(ui.modal==NONE) transport();
        return;
    }
    if (k != A)
        overwrite_guard = 0;
    int last=home_count()>0?home_count()-1:0;
    if(k==SELECT && !ui.cue_library) {settings_open();return;}
    if (k == UP || k == DOWN || k == L || k == R) {
        int delta = k == L ? -7 : k == R ? 7 : k == DOWN ? 1 : -1;
        ui.homepos = bound(ui.homepos + delta, 0, last);
        return;
    }
    if (k == A || k == Y)
        choose(k);
    if (k == B) {
        if(ui.cue_library && ui.homecat==HOME_DEMOS) {home_pick(HOME_PROJECTS,project_count+1+!!deck_previous(),0);return;}
        if (ui.cue_library) { ui.cue_library = 0; ui.modal = PERFORM; return; }
        if (ui.homecat) {
            home_pick(HOME_PROJECTS,ui.homecat==HOME_DEMOS?home_demo_index():0,0);
            return;
        }
        if(ui.library_only) {request_exit();return;}
        ui.modal = NONE;
        ui.page = home_return;
    }
    if (k == START && !ui.library_only)
        transport();
    if (k == X && !ui.cue_library && !ui.homecat && ui.homepos > 0 && ui.homepos <= project_count) {
        ui.purge = 0;
        ui.modal = DELETE_PROJECT;
    }
    if (k == MENU && !ui.library_only) {
        ui.cue_library = 0;
        ui.page = PROJECT;
        ui.field = 0;
        ui.modal = NONE;
    }
}
// A clip-menu import assigns its own sampler when the previous voice is shared.
static int track_sample_slot(void) {
    int track = ui.track, scene = ui.scene;
    int per_clip = song.track[track].free_mode;
    int slot = per_clip ? song.clip[scene][track].patch : song.track[track].patch;
    int used[PATCHES] = {0};
    for (int t = 0; t < TRACKS; t++) {
        if (t != track || per_clip) used[song.track[t].patch] = 1;
        for (int s = 0; s < SCENES; s++) {
            const Clip *c = &song.clip[s][t];
            if (!c->length) continue;
            if (!(per_clip && s == scene && t == track) && (song.track[t].free_mode || c->patch != song.track[t].patch))
                used[c->patch] = 1;
            for (int row = 0; row < STEPS; row++)
                if (c->steps[row].patch) used[c->steps[row].patch - 1] = 1;
        }
    }
    if (!used[slot]) return slot;
    for (int i = PATCHES - 1; i >= 0; i--)
        if (!used[i]) return i;
    return -1;
}
void stage_select_file(int index,int open_selection) {
    if(entry_index!=index) overwrite_guard=0;
    entry_index=bound(index,0,nentries?nentries-1:0);
    if(open_selection) stage_input(A);
}
static void file_input(int k) {
    if (k != A) overwrite_guard = 0;
    if (k == UP || k == DOWN) {
        entry_index = bound(entry_index + (k == DOWN ? 1 : -1), 0, nentries ? nentries - 1 : 0);
        overwrite_guard = 0;
        return;
    }
    if (k == L || k == R) {
        entry_index = bound(entry_index + (k == R ? 8 : -8), 0, nentries ? nentries - 1 : 0);
        return;
    }
    if (browse_kind == BROWSE_DRAFT) {
        if(k==X && nentries) ui.modal=DELETE_DRAFT;
        if(k!=A && k!=B && k!=Y) return;
    }
    if (browse_kind == BROWSE_DELETED && k != B) {
        if (k == X && nentries) { ui.purge = 1; ui.modal = DELETE_PROJECT; }
        if (k == A && nentries) {
            SDL_UnlockAudioDevice(device);
            int slot = restore_selected_project();
            if (slot >= 0) library_refresh();
            SDL_LockAudioDevice(device);
            if (slot < 0) { notice("Restore failed - check free slots"); return; }
            ui.modal = HOME;
            for (int i = 0; i < project_count; i++)
                if (project_slots[i] == slot) ui.homepos = i + 1;
            notice("Project restored");
        }
        return;
    }
    if (k == X && browse_kind == BROWSE_TEMPLATE) {
        if (nentries) ui.modal = DELETE_TEMPLATE;
        return;
    }
    if (k == X || (k == Y && browse_kind == BROWSE_SAMPLE)) {
        SDL_UnlockAudioDevice(device);
        int old = browse_sd;
        int next = k == Y ? (old == 2 ? 0 : 2) : (old == 1 ? 0 : 1);
        if (!browser_start(browse_kind, next)) {
            browser_start(browse_kind, old);
            notice("Library unavailable");
        }
        SDL_LockAudioDevice(device);
        return;
    }
    if (k == B) {
        SDL_UnlockAudioDevice(device);
        int up = browser_parent();
        SDL_LockAudioDevice(device);
        if (!up)
            ui.modal = ui.browser_return;
        return;
    }
    if ((k != A && k != Y) || !nentries)
        return;
    if (entries[entry_index].dir) {
        SDL_UnlockAudioDevice(device);
        browser_enter();
        SDL_LockAudioDevice(device);
        return;
    }
    char path[512];
    if (!browser_path(path, sizeof path)) {
        notice("Path too long");
        return;
    }
    if (browse_kind == BROWSE_PROJECT && ui.browser_return == HOME && ui.cue_library) k = Y;
    if (browse_kind == BROWSE_TEMPLATE && k == Y) return;
    if ((browse_kind == BROWSE_DRAFT || browse_kind == BROWSE_PROJECT || browse_kind == BROWSE_TEMPLATE) && k == A && ui.dirty && !overwrite_guard) {
        overwrite_guard = 1;
        notice("A again to replace current edits");
        return;
    }
    int project_file=browse_kind==BROWSE_DRAFT || browse_kind==BROWSE_PROJECT || browse_kind==BROWSE_TEMPLATE;
    if(project_file && k==A) {
        int source=browse_kind==BROWSE_TEMPLATE?LOAD_TEMPLATE:browse_kind==BROWSE_DRAFT?LOAD_DRAFT:LOAD_PACK;
        open_primary(source,-1,path,entries[entry_index].name);
        return;
    }
    if(k==Y && ui.library_only) return;
    if(k==Y && device && (browse_kind==BROWSE_PROJECT || browse_kind==BROWSE_DRAFT)) {start_cue_load(-1,path,-1);return;}
    int track_import = ui.browser_return == CLIPMENU && browse_kind == BROWSE_SAMPLE;
    int id = track_import ? track_sample_slot() : selected_patch();
    if (id < 0) {
        notice("All instrument slots are in use");
        return;
    }
    SDL_UnlockAudioDevice(device);
    int ok = 0, asset = -1;
    Sound sound = song.sound[id];
    switch (browse_kind) {
    case BROWSE_DRAFT:
        ok = read_file(path,&prepared);
        break;
    case BROWSE_PROJECT:
        ok = read_pack(path, &prepared);
        break;
    case BROWSE_SAMPLE:
        asset = ingest_wav(path);
        ok = asset >= 0;
        break;
    case BROWSE_DX:
        ok=native_bank_read(&instrument_bank,path);
        if(ok) {
            SDL_LockAudioDevice(device);
            instrument_bank_row=0;ui.single_bank=0;ui.modal=BANK_PROGRAMS;
            return;
        }
        break;
    default:
        ok = wave_from_file(&sound.osc[browse_kind == BROWSE_WTB], path);
        break;
    }
    SDL_LockAudioDevice(device);
    if (!ok) {
        notice("Unsupported file or library full");
        return;
    }
    if (project_file) {
        if (deck_cue(&prepared,-1)) {ui.fx_tab=1;ui.modal=PERFORM;ui.manualfade=0;}
        return;
    }
    if(asset>=0 && browse_zone>=0) {
        if(browse_owner!=&song || browse_patch!=id) {ui.modal=NONE;notice("Project changed");return;}
        snprintf(song.play[id].zone[browse_zone].wav[browse_layer],100,"%s",samples[asset].name);
        patch_samples();
    } else if (asset >= 0) {
        if (track_import) {
            if (song.track[ui.track].free_mode) {
                Clip *clip = &song.clip[ui.scene][ui.track];
                if (!clip->length) clip->length = 16;
                clip->patch = id;
            } else {
                song.track[ui.track].patch = id;
            }
            song.patch[id] = (Patch){.type = SAMPLE, .tone = 100, .sustain = 100, .release = 9, .cutoff = 100};
            play_defaults(&song.play[id]);song.expression[id]=EXPRESSION_DEFAULT;song.sample_edit[id]=SAMPLE_EDIT_DEFAULT;
            song.articulation[id]=ARTICULATION_DEFAULT;song.percussion[id]=DRUM_VOICE_DEFAULT;
            song.output_trim[id]=48;
            song.modulation[id]=(VoiceMod){0};
            song.filter_mode[id]=song.mono[id]=0;
            song.sample_opts[id].root = 60;
            song.sample_opts[id].loop = song.sample_opts[id].reverse = 0;
            song.sample_opts[id].end = 100;
        }
        if (track_import) {song.preset_ref[id]=song.factory_id_high[id]=song.factory_id[id]=0;song.user_sound[id][0]=0;}
        if (track_import || song.patch[id].type != GRANULAR) song.patch[id].type = SAMPLE;
        snprintf(song.patch[id].sample, 100, "%s", samples[asset].name);
        patch_samples();
    } else {
        song.sound[id] = sound;
        if (browse_kind != BROWSE_DX)
            vector_prepare(deck_id(), id, &sound);
    }
    ui.dirty = 1;
    ui.modal = NONE;
    if (browse_kind == BROWSE_DX) {song.preset_ref[id]=song.factory_id_high[id]=song.factory_id[id]=0;song.user_sound[id][0]=0;}
    else mark_preset_edit(&song,id);
    notice("Instrument updated");
}
int roll_voice(int r,int n) {
    if(r<0 || r>=STEPS || n<1 || n>120) return -1;
    int s = ui.scene, t = ui.track;
    if(single_drum()) return song.clip[s][t].steps[r].note?0:-1;
    Step *st = &song.clip[s][t].steps[r];
    if (st->note == n)
        return 0;
    for (int j = 0; j < 3; j++)
        if (song.chord[s][t][r][j] == n)
            return j + 1;
    return -1;
}
static void remove_roll_voice(int r,int index) {
    int s=ui.scene,t=ui.track;
    Step *st=&song.clip[s][t].steps[r];
    uint8_t *notes=song.chord[s][t][r],*vel=song.chord_velocity[s][t][r],*len=song.lengths[s][t][r];
    if (index > 0) {
        notes[index - 1] = vel[index-1] = 0;
        len[index] = 0;
    } else {
        int next = 0;
        while (next < 3 && !notes[next])
            next++;
        if (next < 3) {
            for(int j=0;j<3;j++) if(notes[j] && !vel[j]) vel[j]=st->vel;
            st->note = notes[next];
            st->vel = vel[next];
            vel[next] = 0;
            len[0] = len[next + 1];
            notes[next] = 0;
            len[next + 1] = 0;
        } else {
            *st = (Step){0};
            song.timing[s][t][r] = 0;
            memset(len, 0, 4);
        }
    }
}
static void roll_input(int k) {
    int s = ui.scene, t = ui.track;
    Clip *c = &song.clip[s][t];
    int length = c->length ? c->length : 16;
    ui.row = bound(ui.row, 0, length - 1);
    int r = ui.row, n = ui.rollnote, index = roll_voice(r,n);
    Step *st = &c->steps[r];
    uint8_t *notes = song.chord[s][t][r], *len = song.lengths[s][t][r];
    uint8_t *vel=song.chord_velocity[s][t][r];
    if (k == B) {
        ui.rolllength = 0;
        ui.modal = NONE;
        ui.page = SESSION;
        return;
    }
    if (k == START) {
        transport();
        return;
    }
    if (k == X) {
        ui.modal = NONE;
        ui.page = PATTERN;
        ui.editing = 0;
        return;
    }
    if (k == Y) {
        if (index >= 0) {
            ui.rolllength = (ui.rolllength + 1) % 3;
            notice((const char *[]){"Move note cursor","Edit note length","Edit note velocity"}[ui.rolllength]);
        } else
            play_pad(t, s, n, 0);
        return;
    }
    if (k == SELECT) {
        play_pad(t, s, n, 0);
        return;
    }
    if (k == L || k == R) {
        ui.row = bound(r + (k == R ? 16 : -16), 0, length - 1);
        return;
    }
    if (k == LEFT || k == RIGHT) {
        int d = k == RIGHT ? 1 : -1;
        if (ui.rolllength && index >= 0) {
            remember_edit();
            if (ui.rolllength==1) len[index] = bound((len[index] ? len[index] : 1) + d, 1, STEPS);
            else if (index) vel[index-1]=bound((vel[index-1] ? vel[index-1] : st->vel)+d,1,127);
            else {
                for(int j=0;j<3;j++) if(notes[j] && !vel[j]) vel[j]=st->vel;
                st->vel=bound(st->vel+d,1,127);
            }
            ui.dirty = 1;
        } else
            ui.row = bound(r + d, 0, length - 1);
        return;
    }
    if (k == UP || k == DOWN) {
        int d = k == UP ? 1 : -1;
        ui.rolllength = 0;
        if (single_drum()) {
            if (st->note) {
                remember_edit();
                st->vel = bound(st->vel + d * 5, 1, 127);
                ui.dirty = 1;
            }
            return;
        }
        if (iskit()) {
            int kit=song.kit[selected_patch()];
            int row=bound(kit_note_row(kit,n)+d,0,kit_rows(kit)-1);
            ui.rollnote=kit_row_note(kit,row);
        } else ui.rollnote=bound(n+d,1,120);
        return;
    }
    if (k != A)
        return;
    remember_edit();
    ui.rolllength = 0;
    if (index >= 0) {
        remove_roll_voice(r,index);
    } else {
        if (!st->note) {
            ensure_pattern();
            *st = (Step){n, 96, 90, 100, 1, st->patch};
        }
        else {
            int j = 0;
            while (j < 3 && notes[j])
                j++;
            if (j == 3) {
                notice("Four notes already on this step");
                return;
            }
            notes[j] = n;
            vel[j] = st->vel;
        }

        play_pad(t, s, n, 0);
    }
    ui.dirty = 1;
}
int roll_move_note(int from,int pitch,int to,int target) {
    int s=ui.scene,t=ui.track;Clip *clip=&song.clip[s][t];
    if(from<0 || to<0 || from>=clip->length || to>=clip->length || target<1 || target>120) return 0;
    int voice=roll_voice(from,pitch);
    if(voice<0 || (from==to && pitch==target)) return 0;
    if(roll_voice(to,target)>=0) {notice("Note already present");return 0;}
    Step source=clip->steps[from];
    uint8_t target_patch=clip->steps[to].patch;
    int velocity=roll_note_velocity(from,voice),length=song.lengths[s][t][from][voice],timing=song.timing[s][t][from];
    if(from==to) {
        remember_edit();
        if(voice) song.chord[s][t][to][voice-1]=target;else clip->steps[to].note=target;
    } else {
        int free_voice=0;
        if(clip->steps[to].note) {
            for(free_voice=1;free_voice<4 && song.chord[s][t][to][free_voice-1];free_voice++) {}
            if(free_voice==4) {notice("Four notes already on this step");return 0;}
        }
        remember_edit();remove_roll_voice(from,voice);
        clip->steps[from].patch=source.patch;
        if(free_voice) {
            song.chord[s][t][to][free_voice-1]=target;
            song.chord_velocity[s][t][to][free_voice-1]=velocity;
        } else {
            clip->steps[to]=source;clip->steps[to].note=target;clip->steps[to].vel=velocity;
            if(target_patch) clip->steps[to].patch=target_patch;
            song.timing[s][t][to]=timing;
        }
        song.lengths[s][t][to][free_voice]=length;
    }
    ui.row=to;ui.rollnote=target;ui.dirty=1;return 1;
}
int roll_note_velocity(int r,int voice) {
    if(r<0 || r>=STEPS || voice<0 || voice>3) return 0;
    int v=voice?song.chord_velocity[ui.scene][ui.track][r][voice-1]:0;
    return v?v:song.clip[ui.scene][ui.track].steps[r].vel;
}
void roll_set_velocity(int r,int pitch,int value) {
    int voice=roll_voice(r,pitch);
    if(voice<0 || roll_note_velocity(r,voice)==value) return;
    remember_edit();
    Step *step=&song.clip[ui.scene][ui.track].steps[r];
    uint8_t *vel=song.chord_velocity[ui.scene][ui.track][r];
    if(voice) vel[voice-1]=bound(value,1,127);
    else {
        for(int i=0;i<3;i++) if(song.chord[ui.scene][ui.track][r][i] && !vel[i]) vel[i]=step->vel;
        step->vel=bound(value,1,127);
    }
    ui.dirty=1;
}
void roll_set_note(int r,int pitch,int duration,int erase) {
    Clip *c=&song.clip[ui.scene][ui.track];
    if(r<0 || r>=(c->length?c->length:16)) return;
    ui.row=r;ui.rollnote=pitch;ui.rolllength=0;
    int voice=roll_voice(r,pitch);
    if(erase) {
        uint8_t patch=c->steps[r].patch;
        if(voice>=0) {roll_input(A);c->steps[r].patch=patch;}
        return;
    }
    if(voice<0) {
        roll_input(A); voice=roll_voice(r,pitch);
        if(voice<0) return;
    } else if(duration>0 && !iskit()) {
        if(song.lengths[ui.scene][ui.track][r][voice]==duration) return;
        remember_edit();
    }
    if(duration>0 && !iskit()) {
        song.lengths[ui.scene][ui.track][r][voice]=bound(duration,1,STEPS);
        ui.dirty=1;
    }
}
const int live_keys[]={UP,RIGHT,DOWN,LEFT,X,Y};
typedef struct { int mode,x,y; } HeldPad;
static HeldPad held_pads[6];
static int held_count, quick_layer, restore_macro;
static unsigned pad_owners[6];
static HeldPad previous_macro;
int quick_punching(void) {return quick_layer;}
int quick_punch_key(int k) {
    int i=0;
    while(i<6 && k!=live_keys[i]) i++;
    if(i==6) return 0;
    if(!held_count) {
        previous_macro=(HeldPad){master_mode,master_x,master_y};
        restore_macro=1;
    }
    quick_layer=1;
    live_pad_down(k,4);
    return 1;
}
static void activate_pad(HeldPad pad) {
    master_mode=pad.mode;master_x=pad.x;master_y=pad.y;master_trigger_serial++;
}
int live_held(void) {
    return held_count != 0;
}
void live_axis(int axis,int value) {
    if((quick_layer || (ui.punch && !ui.xy)) && !held_count) return;
    if(axis==0 || axis==3) master_x=value;
    if(axis==1 || axis==4) master_y=100-value;
}
void live_clear(void) {
    if(held_count) {
        if(restore_macro) activate_pad(previous_macro);
        else {master_x=50;master_y=0;}
    }
    held_count=restore_macro=0;
    memset(pad_owners,0,sizeof pad_owners);
}
void quick_punch_release(void) {
    if (!quick_layer) return;
    for (int i=0;i<6;i++) live_pad_up(live_keys[i],4);
    quick_layer=0;
}
void live_release(int k) { live_pad_up(k, 1 | 4); }
void live_pad_up(int k, unsigned owner) {
    for(int j=0;j<held_count;j++) if(live_keys[held_pads[j].mode]==k) {
        unsigned *owners=&pad_owners[held_pads[j].mode];
        *owners &= ~owner;
        if (*owners) return;
        int current=j==held_count-1;
        memmove(held_pads+j,held_pads+j+1,(held_count-j-1)*sizeof held_pads[0]);
        held_count--;
        if(current) {
            if(held_count) activate_pad(held_pads[held_count-1]);
            else if(restore_macro) {activate_pad(previous_macro);restore_macro=0;}
            else {master_x=50;master_y=0;}
        }
        return;
    }
}
void live_trigger(int k) { live_pad_down(k, 1); }
void live_pad_down(int k, unsigned owner) {
    for(int i=0;i<6;i++) if(k==live_keys[i]) {
        HeldPad pad={i,song.pad_x[i],song.pad_y[i]};
        if(ui.punch || quick_layer) {
            pad_owners[i] |= owner;
            for(int j=0;j<held_count;j++) if(held_pads[j].mode==i) return;
            if(held_count) held_pads[held_count-1]=(HeldPad){master_mode,master_x,master_y};
            held_pads[held_count++]=pad;
        } else if(master_mode==i && (master_y || master_x!=50)) {master_x=50;master_y=0;return;}
        activate_pad(pad);return;
    }
}
void deck_stick(int value,int elapsed_ms) {
    static float remainder;
    if(abs(value)<5500 || !deck_state()) {remainder=0;return;}
    float v=(abs(value)-5500)/(32768.f-5500);
    remainder+=(value<0?-1:1)*v*v*bound(elapsed_ms,0,40)*.095f;
    int delta=(int)remainder;
    if(!delta) return;
    remainder-=delta;
    int current=deck_fader_target();
    int target=bound(current+delta,0,100);
    if(target!=current) {ui.manualfade=target;deck_manual(target);}
}
static void performance(int k) {
    if(cue_loading()) {
        if(k==B || (ui.fx_tab && k==X)) {
            cue_job.discard=1;notice("Deck load cancelled");
            if(deck_warming() || (k==X && deck_state()>=2)) deck_cancel();
            return;
        }
        if(ui.fx_tab && k==Y) return;
    }
    if (k == B) {
        live_clear();
        if (!master_hold) {
            master_x = 50;
            master_y = 0;
        }
        ui.modal = NONE;
        return;
    }
    if (k == START) {
        transport();
        return;
    }
    if (k == L || k == R) {
        live_clear();ui.fx_tab ^= 1;
        return;
    }
    if (ui.fx_tab) {
        if (k == Y) {
            stage_home();
            ui.cue_library = 1;
            ui.homepos = project_count ? 1 : 0;
            return;
        }
        if (k == UP || k == DOWN)
            ui.fadebars = bound(ui.fadebars * (k == UP ? 2 : 1) / (k == DOWN ? 2 : 1), 1, 16);
        if(k==SELECT) deck_cut();
        if (k == A)
            deck_go(ui.fadebars);
        if (k == LEFT || k == RIGHT) {
            ui.manualfade = bound(
                deck_fader_target() + (k == RIGHT ? 5 : -5), 0, 100);
            deck_manual(ui.manualfade);
        }
        if (k == X) {
            deck_cancel();
            ui.manualfade = 0;
        }
    } else {
        if(!ui.xy) {
            if(k==SELECT) {live_clear();master_x=50;master_y=0;ui.punch^=1;}
            else if(k==A) {live_clear();ui.xy=1;}
            else live_trigger(k);
            return;
        }
        if(k==SELECT) {
            song.pad_x[master_mode]=master_x;song.pad_y[master_mode]=master_y;ui.dirty=1;
            notice("Pad X-Y saved in project");return;
        }
        if(k==X) {ui.xy=0;return;}
        if (k == Y)
            master_hold ^= 1;
        if (k == A) {
            master_x = 50;
            master_y = 0;
        }
        if (k == LEFT || k == RIGHT)
            master_x = bound(master_x + (k == RIGHT ? 5 : -5), 0, 100);
        if (k == UP || k == DOWN)
            master_y = bound(master_y + (k == UP ? 5 : -5), 0, 100);
    }
}
const char alphabet[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
static Project *capture_project;
static int capture_patch;
void sample_capture(void) {
    capture_project=&song;capture_patch=selected_patch();
    SDL_UnlockAudioDevice(device);int ok=mic_take_begin();SDL_LockAudioDevice(device);
    if(ok) ui.modal=SAMPLE_TAKE;else notice("Mic or sample memory unavailable");
}
void sample_resample(void) {
    capture_project=&song;capture_patch=selected_patch();
    if(resample_begin(ui.capture_source,deck_id())) ui.modal=RESAMPLE_TAKE;
    else notice("Sample memory unavailable");
}
void stage_input(int k) {
    if(ui.modal==SAMPLE_TAKE || ui.modal==RESAMPLE_TAKE) {
        int resampling=ui.modal==RESAMPLE_TAKE;
        if(resampling && k==START) {transport();return;}
        if(k!=A && k!=B) return;
        SDL_UnlockAudioDevice(device);int asset=resampling?resample_finish(k==A):mic_take_finish(k==A);SDL_LockAudioDevice(device);
        if(k==A && asset<0 && (resampling?resample_frames():mic_take_frames())>1) {notice("Save failed. A retries, B cancels");return;}
        ui.modal=NONE;deck_sync();
        if(k==A && asset>=0) {
            if(&song==capture_project && song.patch[capture_patch].type==SAMPLE) {
                snprintf(song.patch[capture_patch].sample,sizeof song.patch[capture_patch].sample,"%s",samples[asset].name);
                if(resampling) {
                    song.sample_edit[capture_patch]=SAMPLE_EDIT_DEFAULT;
                    song.play[capture_patch].keymap=0;song.sample_opts[capture_patch].root=60;
                    song.sample_opts[capture_patch].reverse=song.sample_opts[capture_patch].loop=0;
                }
                song.patch[capture_patch].sample_start=0;song.sample_opts[capture_patch].end=100;
                patch_samples();mark_preset_edit(&song,capture_patch);ui.dirty=1;
            }
            notice(samples[asset].name);
        } else if(k==A) notice("Empty take");
        return;
    }
    if(ui.modal==REPLACE_SOUND || ui.modal==REMOVE_SOUND) {
        if(k==B) ui.modal=ui.modal==REPLACE_SOUND?RENAME:NONE;
        else if(k==A) {if(ui.modal==REPLACE_SOUND) sound_store(1);else sound_delete();}
        return;
    }
    if (ui.modal == STEP_DETAIL || ui.modal == PATTERN_TOOLS) {
        step_input(k);
        return;
    }
    if (ui.modal == PATTERN_LENGTH) {
        if (k == X) { ui.modal = STEP_DETAIL; ui.step_field = 0; return; }
        if (k == START) { transport(); return; }
        if (k == LEFT || k == RIGHT)
            ui.length_draft = bound(ui.length_draft + (k == RIGHT ? 1 : -1), 1, STEPS);
        if (k == L || k == R) {
            static const int sizes[] = {1, 4, 8, 16, 32, 48, 64, 80, 96, 112, STEPS};
            int target = k == R ? STEPS : 1;
            for (int i = 0; i < (int)SDL_arraysize(sizes); i++) {
                if (k == R && sizes[i] > ui.length_draft) { target = sizes[i]; break; }
                if (k == L && sizes[i] < ui.length_draft) target = sizes[i];
            }
            ui.length_draft = target;
        }
        if (k == A) set_pattern_length(ui.length_draft);
        if (k == A || k == B) ui.modal = ui.length_return;
        return;
    }
    if (ui.modal == HOME)
        home_input(k);
    else if (ui.modal == FILES)
        file_input(k);
    else if(ui.modal==BANK_PROGRAMS) {
        int step=k==UP?-1:k==DOWN?1:k==L?-8:k==R?8:0;
        instrument_bank_row=bound(instrument_bank_row+step,0,instrument_bank.count-1);
        if(k==B) {ui.modal=ui.single_bank?ui.browser_return:FILES;native_bank_close(&instrument_bank);return;}
        if(k!=A && k!=X) return;
        BankProgram *v=&instrument_bank.programs[instrument_bank_row];
        if(!native_playable(v)) {notice((v->model==BANK_M1 || v->model==BANK_D50)?"PCM source unavailable":"Catalog only");return;}
        int id=selected_patch();
        if(native_engine_for(v->model)!=native_browser_engine) {notice("Open bank in its instrument");return;}
        if(k==X) {
            if(!acid_pattern_length(v)) return;
            if(!acid_pattern_fits(&song,ui.scene,ui.track)) {notice("Select an empty clip");return;}
            remember_edit();
        }
        if(native_apply(&song,id,v)) {
            if(k==X) acid_write_pattern(&song,ui.scene,ui.track,id,v);
            remember_bank_program();
            ui.modal=NONE;ui.instrument_open=EDIT_ENGINE;ui.rack=ui.panel=ui.param=0;
            ui.dirty=1;patch_samples();audition_patch(ui.track,id,instrument_key(song.patch[id].type));notice(v->name);
            SDL_UnlockAudioDevice(device);native_bank_close(&instrument_bank);SDL_LockAudioDevice(device);
        }
    }
    else if (ui.modal == ROLL)
        roll_input(k);
    else if (ui.modal == PERFORM)
        performance(k);
    else if (ui.modal == DELETE_TEMPLATE) {
        if (k == B) ui.modal = FILES;
        if (k == A) {
            SDL_UnlockAudioDevice(device);
            int ok = remove_selected_template();
            SDL_LockAudioDevice(device);
            ui.modal = FILES;
            notice(ok ? "Template deleted" : "Delete failed");
        }
    } else if (ui.modal == DELETE_DRAFT) {
        if(k==B) ui.modal=FILES;
        if(k!=A) return;
        if(cue_loading()) {notice("Deck preparation in progress");return;}
        int prior=entry_index;
        SDL_UnlockAudioDevice(device);
        int ready=finish_live_draft(), ok=ready && trash_selected_draft();
        if(ok) {
            library_refresh();
            if(has_drafts) browser_start(BROWSE_DRAFT,0);
        }
        SDL_LockAudioDevice(device);
        if(!ok) {notice(ready?"Delete failed":"Live draft write failed - check internal storage");return;}
        if(has_drafts) {
            entry_index=bound(prior,0,nentries?nentries-1:0);
            ui.modal=FILES;
        } else {
            ui.modal=ui.browser_return;
            ui.homepos=bound(ui.homepos,0,home_count()-1);
        }
        notice("Moved to Deleted projects");
    } else if (ui.modal == DELETE_PROJECT) {
        if (k == B) ui.modal = ui.purge ? FILES : HOME;
        if (k != A) return;
        int slot = ui.purge ? -1 : project_slots[ui.homepos - 1];
        int prior = entry_index;
        if(!ui.purge && (cue_loading() || deck_state()>=2)) {
            notice("Finish the deck transition before deleting");return;
        }
        int closing=!ui.purge && ui.loadedslot==slot;
        if(closing) stamp_midi_take();
        int draft=closing && ui.dirty;
        if(draft) {
            SDL_UnlockAudioDevice(device);
            int previous_saved=finish_live_draft();
            SDL_LockAudioDevice(device);
            if(!previous_saved) {notice("Live draft write failed - project still open");return;}
            start_live_draft(&song,-1);
        }
        SDL_UnlockAudioDevice(device);
        if(draft && !finish_live_draft()) {
            SDL_LockAudioDevice(device);notice("Cannot save live draft - project still open");return;
        }
        int ok = ui.purge ? purge_selected_project() : trash_project(slot);
        if (ok) {
            if(closing && recording()) record_stop();
            library_refresh();
            if (ui.purge && has_deleted) browser_start(BROWSE_DELETED, 0);
        }
        SDL_LockAudioDevice(device);
        if (!ok) { notice("Delete failed"); return; }
        if (!ui.purge) {
            if(closing) stop_factory_cue();
            deck_forget_slot(slot);
            ui.homepos = bound(ui.homepos, 0, project_count);
        } else if (has_deleted) {
            entry_index = bound(prior, 0, nentries ? nentries - 1 : 0);
        } else ui.homepos = bound(ui.homepos, 0, project_count);
        ui.modal = ui.purge && has_deleted ? FILES : HOME;
        notice(ui.purge ? "Project permanently deleted" : "Moved to Deleted projects");
    } else if (ui.modal == EXIT_APP) {
        if (k == B) ui.modal = ui.exit_return;
        if (k == X && ui.dirty) ui.quit = 1;
        if (k != A) return;
        if (!ui.dirty) { ui.quit = 1; return; }
        if (ui.loadedslot < 0) {
            snprintf(ui.editname, sizeof ui.editname, "%s", song.name);
            ui.namechar = 0;
            ui.rename_kind = NAME_SAVE_EXIT;
            ui.modal = RENAME;
            return;
        }
        int status=save_live_session(ui.loadedslot,NULL);
        if(status==SAVE_CLEAN) ui.quit=1;
        else if(status==SAVE_SNAPSHOT) {ui.modal=NONE;notice("Snapshot saved - session open");}
        else notice("Save failed - project still open");
    } else if (ui.modal == RENAME) {
        if (k == B) {
            ui.modal = ui.rename_kind == NAME_TRACK ? CLIPMENU : ui.rename_kind == NAME_SAVE_EXIT ? EXIT_APP : NONE;
            return;
        }
        int limit = ui.rename_kind == NAME_TRACK ? (int)sizeof song.lane_name[0] - 1 : 20;
        int len = strlen(ui.editname);
        if (k == LEFT || k == RIGHT)
            ui.namechar = bound(ui.namechar + (k == RIGHT ? 1 : -1), 0, (int)strlen(alphabet) - 1);
        if (k == UP || k == DOWN)
            ui.namechar = bound(ui.namechar + (k == DOWN ? 10 : -10), 0, (int)strlen(alphabet) - 1);
        if (k == Y) ui.editname[0] = 0;
        if (k == X && len)
            ui.editname[len - 1] = 0;
        if (k == A && len < limit) {
            ui.editname[len] = alphabet[ui.namechar];
            ui.editname[len + 1] = 0;
        }
        if(k==START && ui.rename_kind==NAME_SOUND) {sound_store(0);return;}
        if (k == START && ui.rename_kind == NAME_TRACK) {
            snprintf(song.lane_name[ui.track], sizeof song.lane_name[0], "%.*s", limit, ui.editname);
            ui.dirty = 1;
            ui.modal = CLIPMENU;
            return;
        }
        if (k == START && ui.editname[0]) {
            if (ui.rename_kind == NAME_TEMPLATE) {
                prepared = song;
                SDL_UnlockAudioDevice(device);
                int ok = save_template(&prepared, ui.editname);
                SDL_LockAudioDevice(device);
                notice(ok ? "Template saved" : "Choose a name or check storage");
                if (!ok) return;
            } else {
                if (ui.rename_kind == NAME_SAVE_AS || ui.rename_kind == NAME_SAVE_EXIT) {
                    int status=save_live_session(-1,ui.editname);
                    if(status==SAVE_FAILED || status==SAVE_FULL) {
                        notice(status==SAVE_FULL?"Project library full":"Save failed");return;
                    }
                    notice(status==SAVE_CLEAN?"Project saved":"Snapshot saved");
                    if(ui.rename_kind==NAME_SAVE_EXIT && status==SAVE_CLEAN) ui.quit=1;
                } else {
                    snprintf(song.name, sizeof song.name, "%s", ui.editname);
                    ui.dirty = 1;
                }
            }
            ui.modal = NONE;
        }
    }
}
