#ifndef RELAY_INTERFACE_H
#define RELAY_INTERFACE_H
#include "relay.h"
#include <SDL.h>
#define RELAY_BUILD "021-alpha.50"
enum { SESSION, INSTRUMENT, PROCESS, CHAIN, MIXER, SENDS, MASTER, PROJECT, PREFERENCES, PAGES };
enum { LEFT, RIGHT, UP, DOWN, A, B, X, Y, L, R, START, SELECT, MENU, QUICK_MIX, QUICK_SEND, QUICK_ENGINE, QUICK_LIVE, PREV_TRACK, NEXT_TRACK, OPEN_SETTINGS, RESET_MIX_SWITCHES };
enum { NONE, HELP, CLIPMENU, CONFIRM, PADS, HOME, FILES, ROLL, PERFORM, RENAME, DELETE_TEMPLATE, PATTERN_LENGTH, DELETE_PROJECT, EXIT_APP, STEP_DETAIL, PATTERN_TOOLS, REPLACE_SOUND, REMOVE_SOUND, SAMPLE_TAKE, RESAMPLE_TAKE, UPDATE_PROMPT, APP_SETTINGS, UPDATE_TRANSFER, BANK_PROGRAMS, DELETE_DRAFT, TRACKER };
enum { CLIP_OPEN, CLIP_STOP, CLIP_MUTE, CLIP_SOLO, CLIP_COPY, CLIP_PASTE, CLIP_CLEAR, CLIP_LENGTH, CLIP_RESET_MIX,
       CLIP_LIVE, CLIP_DECKS, CLIP_SAMPLE, TRACK_NAME, PATCH_COLOR, CLIP_TRACK_PATCH, CLIP_MODE, CLIP_PATCH,
       TRACK_COLOR, CLIP_PADS, CLIP_ACTIONS };
enum { CLIP_QUICK_COUNT = CLIP_RESET_MIX + 1 };
enum { CHAIN_ON, CHAIN_LENGTH, CHAIN_SCENE, CHAIN_BARS, CHAIN_DUPLICATE, CHAIN_REMOVE,
       CHAIN_INSERT, CHAIN_EARLIER, CHAIN_LATER };
enum { BANK_HARDWARE, BANK_RELAY, BANK_USER };
enum { PICK_ENGINE, EDIT_ENGINE, PICK_PRESET, PICK_BANK };
enum { NAME_PROJECT, NAME_TEMPLATE, NAME_SAVE_AS, NAME_TRACK, NAME_SAVE_EXIT, NAME_SOUND };
typedef struct {
    int page, track, scene, scene_col, row, col, field, editing, window, clipaction, slot, order, modal,
        confirm, dirty, quit, padrec, octave, padlast, loadedslot, homecat, homepos, rollnote,
        rolllength, fx_tab, fadebars, manualfade, op, fxbank, kit_page, patch_focus, namechar, rename_kind,
        exit_return, browser_return, single_bank, cue_library, length_return, length_draft, step_field, tool_field, tool_amount;
    int library_only, preference, tracker_return;
    int rack, panel, param, mix_lane, mix_bank, drum, osc, preset, xy, device_choice, instrument_open, engine_cursor, bank_source, band, sends_from_track, user_bank, user_row, role;
    uint8_t zone, layer, capture_source, master_bus,curve_point,slice_marker,punch;
    char editname[21];
    uint32_t message_until, pad_flash_until,cue_started;
    char message[104];
} Ui;
extern int ui_skin;
extern Ui ui;
extern SDL_AudioDeviceID device;
SDL_AudioDeviceID open_relay_output(const SDL_AudioSpec *want,SDL_AudioSpec *got);
extern const char *const pages[];
typedef struct {
    const char *label;
    uint8_t *value;
    int lo, hi;
    int kind;
} Field;
enum { FIELD_CAPACITY=80 };
int fields(Field *f);
void value_text(char *out, int cap, Field f);
int selected_patch(void);
int sample_file_index(const Patch *p);
int pad_kit(void);
int pad_model(void);
int pad_note(int index);
const char *pad_drum_name(int index);
void capture_block(const float *pcm, int n);
void capture_offline(const float *pcm, int n);
int recording(void);
int record_failed(void);
int record_start(void);
const char *record_stop(void);
void remember_edit(void);
void undo_edit(void);
void studio_input(int key);
void sound_bank_switch(int user);
void sound_store(int replace);
void sound_delete(void);
void studio_shortcut(int page);
void reset_mix_switches(void);
void set_track_mute(int track,int enabled);
void set_track_solo(int track,int enabled);
void session_clip_switch(int mask);
void session_stop_clip(void);
void sample_capture(void);
void sample_resample(void);
int resample_begin(int source,int deck);
int resample_finish(int save);
int resample_frames(void);
double resample_mean_square(void);
const char *resample_label(char *buf,size_t size,int source);
void live_release(int key);
int live_held(void);
void live_axis(int axis,int value);
void live_clear(void);
void live_trigger(int key);
int quick_punch_key(int key);
void quick_punch_release(void);
int quick_punching(void);
void deck_stick(int value, int elapsed_ms);
int cue_loading(void);
int poll_cue_load(int wait);
void inspector_action(int key);
void stage_input(int k);
void stage_select_file(int index,int open_selection);
void stage_draw(const Meter *m);
void stage_home(void);
enum { HOME_PROJECTS, HOME_NEW, HOME_DEMOS };
int home_demo_index(void);
int home_settings_index(void);
int home_count(void);
void home_pick(int category, int position, int open_selection);
void request_exit(void);
void open_roll(void);
void open_tracker(void);
void open_step_controls(void);
void open_length(void);
void ensure_pattern(void);
void step_input(int key);
int step_pitch(int row, int voice);
int tracker_voice(int row);
int tracker_next_voice(void);
int tracker_note(int patch, int note, int delta, int coarse);
int tracker_uses_repeat(int patch);
const char *tracker_event_label(int patch);
enum { TRACKER_EVENT, TRACKER_VELOCITY, TRACKER_LENGTH, TRACKER_PATCH };
void tracker_note_text(int patch, int note, char *out, int size);
extern const char *const step_controls[];
int step_field_count(void);
void step_value(int field, char *buf, int cap);
void set_pattern_length(int n);
void discard_undo(void);
extern int native_browser_engine;
void open_files(int kind);
void open_zone_file(void);
enum { SAVE_FAILED, SAVE_CLEAN, SAVE_SNAPSHOT, SAVE_FULL };
int save_live_session(int slot,const char *name);
int finish_session_save(Project *owner,int slot,const Project *saved);
int new_session(const Project *p, int slot);
void enter_prepared_session(const Project *p,int slot);
void input(int key);
void notice(const char *msg);
void note_name(int note, char *buf);
int graphics(SDL_Window *w);
void draw(const Meter *m);
typedef int (*LoadWork)(void *arg, SDL_atomic_t *phase);
int run_loading(const char *title,const char *const steps[],int count,LoadWork work,void *arg);
void show_loading(const char *title,const char *step,int phase,int count);
void release_graphics(void);
extern const char *const clipactions[];
extern const char *const confirmations[];
#endif
