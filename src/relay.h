#ifndef RELAY_H
#define RELAY_H
#include <stdint.h>
#include <stddef.h>
enum { TRACKS = 12, SCENES = 24, STEPS = 128, PATCHES = 32, SR = 48000, POLY = 4, FACTORY_SOURCES = 8, BANK = 8192 };
enum { ANALOG, FM, WAVE, PLUCK, KICK, SNARE, HAT, SAMPLE, DX, VECTOR, KIT, GRANULAR, CHIP, LADDER, PCM_KEYS, JUNO, PROPHET, OB_SIX, JUNO60, JX8P, JP8000, JUPITER, D50, BASS303, MINID, PRISM, ALLOY, ENGINES };
static inline int modern_engine(int type) {return type==PRISM || type==ALLOY;}
static inline int table_engine(int type) {return type==VECTOR || modern_engine(type);}
static inline int ladder_model(int type) {return type==LADDER || type==BASS303 || type==MINID;}
enum { BYPASS, DRIVE, CRUSH, LOWPASS, HIGHPASS, CHORUS, COMP, ECHO, FLANGE, PHASER, TREMOLO, FOLD, RINGMOD, GATEFX, DIFFUSER, FXCOUNT };
enum { MONO, STEREO, PING, TAPE, MULTI, REVERSE, DUB, DUAL, DUCK, DIFFUSE, GRAINS, SHIMMER, DELAYS };
extern const char *const engines[], *const fxnames[], *const delaynames[];
enum { TRACK_COLORS = 8, USER_KIT = 6, KIT_COUNT = 7 };
extern const char *const kit_names[KIT_COUNT];
extern const int drumnotes[];
extern const char *const drumlabels[];
int kit_rows(int kit);
int kit_row_note(int kit,int row);
const char *kit_row_name(int kit,int row);
int kit_note_row(int kit,int note);
int kit_pad_index(int note);
const char *kit_pad_label(int kit,int pad);
const int16_t *kit_voice(int kit,int note,int velocity,int decay,int *frames);
const int16_t *kit_hit(int kit, int note, int *size);

/* All project fields have byte alignment. Zero note means rest. Zero step
   patch inherits the clip; an explicit patch uses its 1-based bank number. */
typedef struct {
    uint8_t note, vel, gate, chance, repeat, patch;
} Step;
typedef struct {
    uint8_t length, patch;
    Step steps[STEPS];
} Clip;
typedef struct {
    uint8_t type, tone, shape, attack, decay, sustain, release, cutoff, resonance, sample_start;
    char sample[100];
} Patch;
typedef struct {
    uint8_t type, amount, mix;
} Insert;
typedef struct {
    uint8_t freq, gain, q;
} Band;
typedef struct {
    uint8_t patch, free_mode, level, pan, mute, solo, aux[2];
    Insert ins[2];
    Band eq[4];
} Track;
enum { WTFRAMES = 16, WTSIZE = 256 };
typedef struct {
    uint8_t frames;
    union {
        uint8_t pcm[WTFRAMES][WTSIZE][2];
        struct { uint8_t data[1024]; char name[24]; uint8_t tag[4]; } native;
    };
    char name[18];
} WaveBank;
/* DX and the two modern engines have mutually exclusive program data.
   The route bytes fit in the first operator's rate/level storage; both
   WaveBank slots remain available for imported material.
   Sound has the same on-disk layout in projects and personal presets. */
typedef struct {
    uint8_t mode[2], attack[2], decay[2], motion[2], detail_b, cross, tag;
} LayerSettings;
typedef struct {uint8_t source,target,amount;} LayerRoute;
enum { ROUTE_OFF,ROUTE_LFO,ROUTE_ENV_A,ROUTE_ENV_B,ROUTE_VELOCITY,ROUTE_WHEEL,ROUTE_PRESSURE };
enum { MOD_COLOR_A,MOD_COLOR_B,MOD_BLEND,MOD_DETAIL_A,MOD_DETAIL_B,MOD_CROSS,MOD_FILTER,MOD_TARGETS };
enum { LAYER_TAG=0xa9 };
#define LAYER_DEFAULT ((LayerSettings){.mode={0,1},.attack={0,12},.decay={70,85},.motion={50,50},.detail_b=35,.tag=LAYER_TAG})
typedef struct {
    union {
        uint8_t dx[156];
        struct {LayerRoute routes[2];uint8_t dx_parameters[139];LayerSettings layers;};
    };
    uint8_t unison, detune, blend, warp, lfo_rate, lfo_depth, sub;
    WaveBank osc[2];
} Sound;
static inline const char *layer_mode_name(int type,int mode) {
    static const char *const prism[]={"Straight","Bend","Phase FM","Odd / even"};
    static const char *const alloy[]={"Analog","Harmonic","Phase FM","Wavetable"};
    return (type==PRISM?prism:alloy)[mode&3];
}
enum { SEND_COUNT=12, RACK_SLOTS=16, EQ_DEVICE=FXCOUNT, REVERB_DEVICE=FXCOUNT+1, LIMITER_DEVICE=FXCOUNT+2, UTILITY_DEVICE=FXCOUNT+3, DEESS_DEVICE, PITCH_DEVICE, SHAPER_DEVICE };
typedef struct {Insert device; uint8_t tone, character, release; Band eq[4];} FxSlot;
typedef struct { uint8_t wave[3], level[3], tune[3], fine[3], pulse, sync, ring, contour; } OscBank;
static inline float trio_pulse_width(int setting) {return .03f+.0094f*setting;}
typedef struct { uint8_t tune, decay, level; } DrumPad;
typedef struct { uint8_t model, tune, contour, color; } DrumVoice;
#define DRUM_VOICE_DEFAULT ((DrumVoice){0,24,50,50})
static inline int last_drum_model(int type) {return type==SNARE?5:4;}
static inline int drum_voice_changed(DrumVoice d) {
    return d.model || d.tune!=24 || d.contour!=50 || d.color!=50;
}
static inline int instrument_key(int type) {
    return type==KICK || type==KIT ? 36 : type==SNARE ? 50 : type==HAT ? 76 : 60;
}
typedef struct {
    /* Engine-specific aliases keep existing project and preset byte layouts. */
    uint8_t grain_pairs, grain_width;
    union {uint8_t pick_position, grain_position;};
    uint8_t impact;
    union {uint8_t wave_motion, grain_drift;};
    uint8_t acid_wave, acid_accent, arp_rate, arp_third, arp_fifth, sid_pulse[3];
    union {uint8_t loop_snap, grain_freeze;};
} Articulation;
#define ARTICULATION_DEFAULT ((Articulation){.grain_pairs=1,.impact=50,.acid_accent=65,.arp_third=3,.arp_fifth=7})
typedef struct { uint8_t rate, shape, cutoff, amplitude, velocity; } VoiceMod;
typedef struct { uint8_t input, ceiling, release; } PeakSettings;
typedef struct {uint8_t trim, width, polarity;} Utility;
typedef struct { PeakSettings limiter; uint8_t attack, makeup, key; } Dynamics;
enum { SAMPLE_GATE, SAMPLE_SHOT, SAMPLE_SLICES, SAMPLE_BEATS };
enum { SAMPLE_ZONES=9, ZONE_LAYERS=2, PATCH_MEDIA=1+SAMPLE_ZONES*ZONE_LAYERS };
typedef struct {
    char wav[ZONE_LAYERS][100];
    uint8_t root, split, choke;
} SampleZone;
typedef struct {
    uint8_t width, legato, glide, beat_length, keymap, wt_env, wt_decay;
    SampleZone zone[SAMPLE_ZONES];
} PlaySettings;
enum { EXPR_OFF, EXPR_FILTER, EXPR_LEVEL, EXPR_POSITION };
enum { MIDI_BEND, MIDI_PRESSURE, MIDI_KEY_PRESSURE, MIDI_WHEEL };
typedef struct {
    uint8_t bend_range, pressure_target, pressure_depth, wheel_target, wheel_depth;
} ExpressionMap;
#define EXPRESSION_DEFAULT ((ExpressionMap){2,EXPR_LEVEL,65,EXPR_FILTER,75})
void midi_expression(int track,int kind,int note,int value);
void play_defaults(PlaySettings *p);
static inline int glide_ms(int knob) {return knob*knob/10;}

typedef struct { uint8_t mode, slices, tune, fine, loop_in, loop_out, fade, stereo; int8_t offset[31]; } SampleEdit;
#define SAMPLE_EDIT_DEFAULT ((SampleEdit){SAMPLE_GATE,2,24,50,0,100,0,1,{0}})
static inline int slice_boundary(const SampleEdit *e,int frames,int boundary) {
    int count=2<<e->slices;
    if(boundary<=0) return 0;
    if(boundary>=count) return frames;
    return (int)((int64_t)frames*(100*boundary+e->offset[boundary-1])/(100*count));
}
enum { CURVE_VOLUME, CURVE_LOWPASS, CURVE_HIGHPASS, CURVE_PAN, CURVE_DRIVE, CURVE_CRUSH, CURVE_REPEAT, CURVE_TARGETS };
typedef struct {
    uint8_t frequency, threshold, range, ess_release, listen;
    uint8_t pitch, cents, window, key_hp, key_listen;
    uint8_t division, depth, target, trigger, trigger_level, points[8];
} CreativeFx;
typedef struct { uint8_t echo,space,predelay,echo_free,free_time; } TimeModel;
typedef struct {
    uint8_t bpm, swing, quant, master, delaytype, division, feedback, damping, return_a, room, return_b;
    uint8_t order[32], bars[32], order_length, arrange;
    Track track[TRACKS];
    Patch patch[PATCHES];
    Clip clip[SCENES][TRACKS];
    Sound sound[PATCHES];
    char name[21], lane_name[TRACKS][11], scene_name[SCENES][10];
    uint8_t chord[SCENES][TRACKS][STEPS][3], lengths[SCENES][TRACKS][STEPS][4];
    uint8_t mic_track, mic_gain, midi_out, midi_sync;
    struct {
        uint8_t end, loop, reverse, root;
    } sample_opts[PATCHES];
    uint8_t instrument_color[PATCHES], track_color[TRACKS];
    uint8_t mono[PATCHES], kit[PATCHES];
    Insert master_ins[2];
    Band master_eq[4];
    uint8_t timing[SCENES][TRACKS][STEPS], filter_mode[PATCHES];
    OscBank bank[PATCHES];
    DrumPad pad[PATCHES][9];
    uint8_t clip_state[SCENES][TRACKS], fx_tone[TRACKS+1][2];
    Insert returns[SEND_COUNT];
    uint8_t send_cd[TRACKS][SEND_COUNT-2], return_tone[SEND_COUNT];
    uint8_t fx_character[TRACKS+1][2], return_character[SEND_COUNT], fx_release[TRACKS+1][2], return_release[SEND_COUNT];
    uint8_t preset_ref[PATCHES]; /* One-based factory ID; high bit marks an edited sound. */
    FxSlot rack[TRACKS+1][RACK_SLOTS];
    uint8_t return_width[SEND_COUNT], return_predelay[SEND_COUNT], room_damping, room_size;
    uint8_t pwm_rate[PATCHES], pwm_depth[PATCHES], keytrack[PATCHES];
    /* Engine-specific controls share the five-byte preset field. */
    union {
        struct {uint8_t feedback, fine, decay, sub, bend;};
        struct {uint8_t depth, attack, decay;} filter_env;
        struct {uint8_t drive, accent, machine;} drum_color;
        struct {uint8_t depth, time;} pitch_env;
    } timbre[PATCHES];
    VoiceMod modulation[PATCHES];
    uint8_t factory_id[PATCHES];
    char user_sound[PATCHES][21];
    TimeModel rack_time[TRACKS+1][RACK_SLOTS],bus_time[SEND_COUNT];
    Dynamics rack_dynamics[TRACKS+1][RACK_SLOTS], bus_dynamics[SEND_COUNT];
    PeakSettings output_limiter;
    Utility rack_utility[TRACKS+1][RACK_SLOTS],bus_utility[SEND_COUNT];
    SampleEdit sample_edit[PATCHES];
    CreativeFx rack_creative[TRACKS+1][RACK_SLOTS],bus_creative[SEND_COUNT];
    uint8_t pad_x[6],pad_y[6];
    uint8_t chord_velocity[SCENES][TRACKS][STEPS][3]; /* Zero inherits the primary note. */
    PlaySettings play[PATCHES];
    ExpressionMap expression[PATCHES];
    uint8_t output_trim[PATCHES]; /* Half-dB steps, 48 is unity. */
    Articulation articulation[PATCHES];
    uint8_t factory_id_high[PATCHES]; /* Upper byte of the one-based factory ID, since RELAY020. */
    DrumVoice percussion[PATCHES];
    uint8_t rack_model[TRACKS+1][RACK_SLOTS], bus_model[SEND_COUNT];
} Project;
static inline uint8_t *project_send_amount(Project *p,int track,int bus) {
    return bus<2 ? &p->track[track].aux[bus] : &p->send_cd[track][bus-2];
}
static inline int project_send_gain(const Project *p,int track,int bus) {
    return bus<2 ? p->track[track].aux[bus] : p->send_cd[track][bus-2];
}

/* Stable ordering keeps media-00..31 in older project packs valid. */
static inline const char *project_media(const Project *p,int index) {
    if(index<PATCHES) return p->patch[index].sample;
    int item=index-PATCHES;
    return p->play[item/(SAMPLE_ZONES*2)].zone[item/2%SAMPLE_ZONES].wav[item%2];
}
static inline char *project_media_edit(Project *p,int index) {
    if(index<PATCHES) return p->patch[index].sample;
    int item=index-PATCHES;
    return p->play[item/(SAMPLE_ZONES*2)].zone[item/2%SAMPLE_ZONES].wav[item%2];
}

const char *track_name(const Project *p, int track);
int overdub_note(Project *p, int track, int scene, int row, Step hit);
int project_solo_clip(const Project *p,int track);
int pattern_patch(const Project *p, int track, int scene, int step);
int track_accent(const Project *p, int track, int scene, int step);
enum { SAMPLE_LEVELS=10 };
typedef struct {float *mid,*side;int count;} SampleLevel;
typedef struct {
    char name[100];
    float *pcm;
    int count;
    char path[320];
    float *side; /* Optional planar stereo difference. pcm holds the mid channel. */
    SampleLevel reduced[SAMPLE_LEVELS];
} Sample;
enum { SCOPE_BINS=128, SCOPE_STRIDE=16 };
typedef struct {
    int track,program,frames;
    float low[SCOPE_BINS],high[SCOPE_BINS];
} AttackScope;
typedef struct {
    float level, held;
    int hold_frames;
} PeakMeter;
void reset_master_history(void);
float peak_fall(int frames);
void track_peak(PeakMeter *meter,float peak,int frames,float fall);
typedef struct {
    AttackScope scope;
    struct {int program,count;float head,read[6],window[6];} cloud[TRACKS];
    int order_pos, active[TRACKS], queued[TRACKS], position[TRACKS], running;
    uint64_t tick;
    PeakMeter channels[TRACKS], output[2];
    float rack_reduction[TRACKS+1][RACK_SLOTS], return_reduction[SEND_COUNT], output_reduction;
    float outpeak, bpm;
    unsigned voices;
} Meter;
#ifdef DECK
float rack_tempo(void);
void rack_set_tempo(float bpm);
extern Project song;
#else
extern Project rack0_song, rack1_song, *current_project;
#define song (*current_project)
#endif
void decks_close(void);
int deck_id(void);
void deck_forget_slot(int slot);
void deck_sync(void);
void clock_transport(int play, int restart);
int deck_cue(const Project *p, int slot);
void deck_go(int bars);
void deck_cut(void);
int deck_cut_pending(void);
int deck_fader_target(void);
int deck_warming(void);
int finish_deck_warm(int wait);
void deck_manual(int percent);
void deck_cancel(void);
int deck_state(void);
int deck_percent(void);
const char *deck_title(void);
const char *deck_following(void);
const char *deck_previous(void);
int deck_recall(void);
extern unsigned master_trigger_serial;
extern int master_mode, master_x, master_y, master_hold;
extern const char *const master_modes[];

extern Sample samples[BANK];
extern int nsamples;
extern const char *const divisions[];
extern const float beats[];
enum { ROLE_ALL, ROLE_CLASSICS, ROLE_BASS, ROLE_KEYS, ROLE_LEAD, ROLE_PAD, ROLE_PLUCK, ROLE_BELL, ROLE_TEXTURE, ROLE_TIGHT, ROLE_LONG, ROLE_SOFT, ROLE_HARD, ROLE_606, ROLE_707, ROLE_808, ROLE_909, ROLE_LINN, ROLE_RELAY, ROLE_COUNT };
extern const char *const role_names[];
int preset_role(int i);
int preset_count(void);
int preset_is_classic(int id);
int preset_trim(int id);
Patch preset_patch(int i);
int preset_kit(int i);
int engine_presets(int engine, int *ids);
int patch_preset(const Project *p, int id);
void mark_preset_edit(Project *p, int id);
const char *preset_name(int i);
int preset_by_name(const char *name);
void load_preset(Project *p, int patch, int preset);
void studio_defaults(Project *p);
void sound_defaults(Project *p);
void native_init_patch(Project *p,int id,int variant,const char *name);
const char *native_patch_name(const Project *p,int id);
int sounds_ok(const Project *p);
void new_empty_project(Project *p);
void clear_performance(Project *p);
typedef struct {const char *name,*genre;int bpm;} DemoInfo;
void dx_init(void);
void dx_trigger(int id,const unsigned char *p,int n,int vel,uint64_t frame);
void dx_refresh(int id,const unsigned char *p);
float dx_sample(int id,int held,int32_t bend);
void sanitize_dx(uint8_t *d);
void dx_unpack(const unsigned char *p, unsigned char *dst);
void files_scan(void);
extern int nsyx, nwave, npacks;
extern char syxnames[48][100], wavenames[48][100], packnames[48][100];
int import_dx(Sound *s, int bank, int voice);
int import_wave(WaveBank *w, int index);
int read_file(const char *name, Project *out);
int write_file(const char *name, const Project *p);
int export_pack(const Project *p);
int import_pack(Project *p, int id);
int sample_by_name(const char *name);
int resolve_sample(const char *name);
int prepare_project_samples(const Project *p,char *error,int size);
void pin_deck_samples(uint8_t pinned[BANK]);
const char *sample_title(const char *path);
int load_sample_asset(const char *file, const char *name);
int mic_open(void);
int mic_take_begin(void);
int mic_take_finish(int save);
int mic_take_frames(void);
int store_mic_sample(const int16_t *pcm,int frames);
void mic_close(void);
int mic_on(void);
float mic_frame(void);
float mic_peak(void);
int midi_init(int hardware);
void midi_poll(void);
int midi_start_output(void);
void midi_close(void);
int midi_ready(void);
const char *midi_connection(int output);
void midi_emit(int t, int n, int vel);
void midi_note(int t, int n, int vel);
int record_midi_event(int track, int scene, int note, int velocity);
void finish_midi_take(void);
void stamp_midi_take(void);
extern uint8_t midi_damper[TRACKS];
int midi_patch(int t);
int sampler_has_zones(int patch);
int midi_keys_control(int t,int cc);
void midi_cc(int t, int cc, int val);
void midi_clock(int type);
void vector_prepare(int deck, int p, const Sound *s);
void vector_tables(int deck, int p, int osc, int band, int frames, float morph, const int16_t **a,
                   const int16_t **b, float *frac);
int dx_from_file(Sound *s, const char *file, int index);
int wave_from_file(WaveBank *w, const char *file);
int bound(int v, int lo, int hi);
void blank(Project *p);
void demo(Project *p);
int save_slot(int slot, const Project *p);
int read_slot(int slot, Project *out);
void slot_path(char *path, int slot);
int slot_exists(int slot);
int last_slot(void);
void remember_slot(int slot);
int valid(const Project *p);
void engine_init(void);
void reset_transport(void);
void transport(void);
void launch(int t, int s);
int stop_track_clip(int t);
void scene_launch(int s);
void chain_swap(int a,int b);
void chain_resize(int pos,int delta);
void chain_splice(int pos, int delta);
void audition_patch(int track,int patch,int note);
void audition_velocity(int track,int patch,int note,int vel);
void preview(int t, int s, int row);
int play_pad(int t, int s, int note, int record);
void render(float *stereo, int n);
void meters(Meter *m);
enum { MIX_FRAMES = 128 };
void mix_reduction(Meter *m);
void mix_sources(float *lanes,float *sides,unsigned stereo_tracks,int stride,float *out,int frames,float *peaks,double beat,int clock_on);
void mix_block(float *lanes, int stride, float *stereo, int frames, float *peaks);
int audio_worker_start(void (*job)(void *), void *arg);
void audio_worker_wait(void);
void reset_mix(void);
void mix_tracks(float *lanes, float *l, float *r);
void prepare_mix(void);
/* Source 0 is the final output, then tracks 1..12 and returns A..D. */
int resample_source(int deck);
void resample_block(const float *stereo,int frames);
void patch_samples(void);
extern const char *const factory_sources[FACTORY_SOURCES];
int load_factory_sources(void);
void scan_samples(void);
void free_samples(void);
#endif
