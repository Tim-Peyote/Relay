#include "settings.h"
#include "studio.h"
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include "interface.h"
#include "live_surface.h"
#include "touch_roll.h"
#include "library.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
Ui ui = {.scene_col = 1, .octave = 4, .padlast = -1, .loadedslot = -1, .fadebars = 4, .rollnote = 60};
const char *const pages[] = {"Session","Instruments","Track FX","Chain","Mixer","Sends","Master","Project","Settings"};
const char *const clipactions[CLIP_ACTIONS] = {
    [CLIP_RESET_MIX] = "Reset all M/S", [CLIP_STOP] = "Stop playing clip",
    [CLIP_MUTE]="Mute clip", [CLIP_SOLO]="Solo clip", [CLIP_LIVE]="Performance pads / FX", [CLIP_DECKS]="Two decks / transition",
    [CLIP_OPEN] = "Open pattern", [CLIP_SAMPLE] = "Load WAV on track", [TRACK_NAME] = "Rename track",
    [PATCH_COLOR] = "Instrument color", [CLIP_TRACK_PATCH] = "Track instrument", [CLIP_MODE] = "Instrument mode",
    [CLIP_PATCH] = "Clip instrument", [TRACK_COLOR] = "Track color", [CLIP_LENGTH] = "Pattern length",
    [CLIP_COPY] = "Copy pattern", [CLIP_PASTE] = "Paste pattern", [CLIP_CLEAR] = "Clear pattern",
    [CLIP_PADS] = "Play / record pads"
};
const char *const confirmations[] = {"",
                                     "Replace this pattern?",
                                     "Clear this pattern?",
                                     "Overwrite this slot?",
                                     "Load this project?",
                                     "Start a blank project?",
                                     "Load the demo?",
                                     "Exit Relay?"};
static Clip clipboard;
static uint8_t copied_chord[STEPS][3], copied_velocity[STEPS][3], copied_len[STEPS][4];
static uint8_t copied_timing[STEPS];
static int copied;
static uint8_t copied_flags;
typedef struct {
    Clip clip;
    uint8_t flags, restore_flags;
    uint8_t chords[STEPS][3], velocities[STEPS][3], lengths[STEPS][4], timing[STEPS];
    int scene, track;
} ClipEdit;
static ClipEdit history[16];
static int history_count;
void discard_undo(void) { history_count = 0; }
void remember_edit(void) {
    int s = ui.scene, t = ui.track;
    if (history_count == 16) {
        memmove(history, history + 1, 15 * sizeof *history);
        history_count--;
    }
    ClipEdit *e = &history[history_count++];
    e->flags = song.clip_state[s][t]; e->restore_flags = 0;
    e->scene = s; e->track = t; e->clip = song.clip[s][t];
    memcpy(e->chords, song.chord[s][t], sizeof e->chords);
    memcpy(e->velocities, song.chord_velocity[s][t], sizeof e->velocities);
    memcpy(e->lengths, song.lengths[s][t], sizeof e->lengths);
    memcpy(e->timing, song.timing[s][t], sizeof e->timing);
}
void undo_edit(void) {
    int s = ui.scene, t = ui.track;
    for (int i = history_count - 1; i >= 0; i--) {
        ClipEdit *e = &history[i];
        if (e->scene != s || e->track != t) continue;
        song.clip[s][t] = e->clip;
        if (e->restore_flags) song.clip_state[s][t] = e->flags;
        memcpy(song.chord[s][t], e->chords, sizeof e->chords);
        memcpy(song.chord_velocity[s][t], e->velocities, sizeof e->velocities);
        memcpy(song.lengths[s][t], e->lengths, sizeof e->lengths);
        memcpy(song.timing[s][t], e->timing, sizeof e->timing);
        memmove(e, e + 1, (--history_count - i) * sizeof *e);
        ui.row = bound(ui.row, 0, song.clip[s][t].length ? song.clip[s][t].length-1 : 0);
        ui.dirty = 1;
        notice("Clip edit undone");
        return;
    }
    notice("No edit for this clip");
}
enum {
    NUM,
    PERCENT,
    PULSE_DUTY,
    DX_BREAK, DX_CURVE, MOD_SHAPE, MOD_HZ, BANKNO, WAVE_SHAPE, SUB_WAVEFORM, SUB_OCTAVE, SUB_GAIN, OSC_TUNE, OSC_FINE, PAD_INDEX, FILTER_MODE, LFO_SHAPE, DX_TUNE, KIT_MODEL, KIT_PATH, DRUM_MODEL, VOICE_MODE, FX_TARGET,
    TYPE,
    MODE,
    BOOL,
    PAN,
    FX,
    EQF,
    EQGAIN,
    EQQ,
    DELAY,
    DIV,
    QUANT,
    FILESEL,
    PLUS,
    ACT
};
void note_name(int n, char *buf) {
    if (!n) {
        strcpy(buf, "---");
        return;
    }
    snprintf(buf, 8, "%s%d",
             (const char *[]){"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}[n % 12],
             n / 12 - 1);
}
static Clip *clip(void) {
    return &song.clip[ui.scene][ui.track];
}
int selected_patch(void) {
    Clip *c = clip();
    if (ui.page == INSTRUMENT && ui.patch_focus == CLIP_PATCH) return c->patch;
    if (ui.page==INSTRUMENT && ui.patch_focus==CLIP_TRACK_PATCH) return song.track[ui.track].patch;
    return pattern_patch(&song,ui.track,ui.scene,bound(ui.row,0,c->length?c->length-1:0));
}
static int pad_patch(void) {return song.track[ui.track].free_mode ? clip()->patch : song.track[ui.track].patch;}
int pad_model(void) {return song.kit[pad_patch()];}
int pad_kit(void) {
    return song.patch[pad_patch()].type == KIT;
}
static const int drum_pad_map[2][8] = {{0,1,2,3,4,5,6,7},{4,5,3,8,0,1,6,7}};
static int pad_row(int model,int index) {
    if(ui.kit_page==2 && index<kit_rows(model)-9) return 9+index;
    return drum_pad_map[ui.kit_page==1][index];
}
int pad_note(int index) {
    static const int scale[] = {0,2,3,5,7,8,10,12};
    int model=pad_model();
    return pad_kit() ? kit_row_note(model,pad_row(model,index)) : (ui.octave + 1)*12 + scale[index];
}
const char *pad_drum_name(int index) {
    int model=pad_model();
    return kit_row_name(model,pad_row(model,index));
}
int sample_file_index(const Patch *p) {
    for (int i = 0; i < nsamples; i++)
        if (!strcmp(p->sample, samples[i].name))
            return i;
    return -1;
}
void notice(const char *msg) {
    snprintf(ui.message, sizeof ui.message, "%s", msg);
    ui.message_until = SDL_GetTicks() + 1700;
}
enum { PROJECT_SAVE=3, PROJECT_OPEN, PROJECT_NEW, PROJECT_IMPORT, PROJECT_RECORD, PROJECT_SAVE_AS,
       PROJECT_EXPORT, PROJECT_TEMPLATE, PROJECT_RENAME };
int fields(Field *fs) {
    int n = 0;
    Track *a = &song.track[ui.track];
    Patch *p = &song.patch[selected_patch()];
#define F(name, ptr, min, max, format)                                                                  \
    fs[n++] = (Field) {                                                                                 \
        name, ptr, min, max, format                                                                     \
    }
    if (ui.page == INSTRUMENT) {
        /* Engine selection is the parent screen, outside the device controls. */
        if (p->type == KIT)
            F("Kit model", &song.kit[selected_patch()], 0, KIT_COUNT-1, KIT_MODEL);
        else if (p->type != HAT && p->type != KICK && p->type != SNARE && !(ladder_model(p->type) && song.articulation[selected_patch()].acid_wave))
            F("Voices", &song.mono[selected_patch()], 0, 1, VOICE_MODE);
        int patch=selected_patch();
        PlaySettings *play=&song.play[patch];
        if(ladder_model(p->type) && (song.mono[patch] || song.articulation[patch].acid_wave)) {
            F("Legato", &play->legato,0,1,BOOL);
            F("Glide time", &play->glide,0,100,NUM);
        }
        Sound *s = &song.sound[patch];
        if(p->type==CHIP || ladder_model(p->type)) {
            OscBank *o=&song.bank[selected_patch()];
            Articulation *art=&song.articulation[patch];
            if(p->type==LADDER) F("Bass circuit",&art->acid_wave,0,2,NUM);
            if(ladder_model(p->type) && art->acid_wave) {
                F("Coarse tune",&o->tune[0],0,48,OSC_TUNE);
                F("Fine tune",&o->fine[0],0,100,OSC_FINE);
                F("Accent amount",&art->acid_accent,0,100,PERCENT);
                F("Contour amount",&o->contour,0,100,PERCENT);
                F("Mixer drive",&p->shape,0,100,PERCENT);
                uint8_t *panel=s->osc[0].native.data;
                if(p->type==BASS303 && !memcmp(panel,"ACV2",4)) {
                    F("Sub waveform",panel+4,0,2,SUB_WAVEFORM);
                    F("Sub octave",panel+5,0,2,SUB_OCTAVE);
                    F("Sub level",panel+6,0,100,SUB_GAIN);
                    F("Post drive",panel+7,0,100,PERCENT);
                    F("Drive mix",panel+8,0,100,PERCENT);
                }
            } else {
                F("Oscillator", NULL,0,2,PLUS);
                if(p->type==MINID && !memcmp(s->osc[0].native.tag,"RBN1",4)) {
                    uint8_t *d=s->osc[0].native.data;
                    F("Chart waveform",d+4+ui.osc,0,6,NUM);F("Noise level",d+13,0,100,PERCENT);
                    F("Filter attack time",d+17,0,230,NUM);F("Filter decay time",d+18,0,230,NUM);
                    F("Filter sustain",d+19,0,100,PERCENT);F("Loudness attack time",d+20,0,230,NUM);
                    F("Loudness decay time",d+21,0,230,NUM);F("Decay switch",d+25,0,1,BOOL);
                } else F("Waveform",&o->wave[ui.osc],0,3,WAVE_SHAPE);
                F("Osc level",&o->level[ui.osc],0,100,PERCENT);
                F("Coarse tune",&o->tune[ui.osc],0,48,OSC_TUNE);
                F("Fine tune",&o->fine[ui.osc],0,100,OSC_FINE);
                F("Pulse width",&o->pulse,0,100,PULSE_DUTY);
                F("PWM LFO rate",&song.pwm_rate[selected_patch()],0,100,PERCENT);
                F("PWM LFO depth",&song.pwm_depth[selected_patch()],0,100,PERCENT);
                if(p->type==CHIP) {
                    F("Sync osc 1 to 3",&o->sync,0,1,BOOL);
                    F("Triangle ring mod",&o->ring,0,1,BOOL);
                    F("Osc pulse width",&art->sid_pulse[ui.osc],0,100,PERCENT);
                    F("Chip arp rate",&art->arp_rate,0,60,NUM);
                    F("Arp interval 1",&art->arp_third,0,24,NUM);
                    F("Arp interval 2",&art->arp_fifth,0,24,NUM);
                } else {
                    F("Contour amount",&o->contour,0,100,PERCENT);
                    F("Key tracking",&song.keytrack[selected_patch()],0,100,PERCENT);
                    F("Mixer drive",&p->shape,0,100,PERCENT);
                }
            }
        } else if(modern_engine(p->type)) {
            LayerSettings *m=&s->layers;
            F("Load table A",NULL,0,0,ACT);F("Load table B",NULL,0,0,ACT);
            for(int j=0;j<2;j++) {
                F(j?"Layer B mode":"Layer A mode",&m->mode[j],0,3,NUM);
                F(j?"Layer B color":"Layer A color",j?&p->shape:&p->tone,0,100,PERCENT);
                F(j?"Layer B detail":"Layer A detail",j?&m->detail_b:&s->warp,0,100,PERCENT);
                F(j?"Layer B pitch":"Layer A pitch",&song.bank[patch].tune[j],0,48,OSC_TUNE);
                F(j?"Layer B fine":"Layer A fine",&song.bank[patch].fine[j],0,100,OSC_FINE);
                F(j?"Layer B bloom":"Layer A bloom",&m->attack[j],0,100,PERCENT);
                F(j?"B contour decay":"A contour decay",&m->decay[j],0,100,PERCENT);
                F(j?"Layer B motion":"Layer A motion",&m->motion[j],0,100,PERCENT);
            }
            F("Layer balance",&s->blend,0,100,PERCENT);
            F("Cross modulation",&m->cross,0,100,PERCENT);
            for(int j=0;j<2;j++) {
                F(j?"Route 2 source":"Route 1 source",&s->routes[j].source,0,ROUTE_PRESSURE,NUM);
                F(j?"Route 2 target":"Route 1 target",&s->routes[j].target,0,MOD_TARGETS-1,NUM);
                F(j?"Route 2 depth":"Route 1 depth",&s->routes[j].amount,0,98,NUM);
            }
            F("Unison voices",&s->unison,1,4,NUM);F("Unison detune",&s->detune,0,100,PERCENT);
            F("Unison width",&play->width,0,100,PERCENT);F("Sub oscillator",&s->sub,0,100,PERCENT);
            F("Morph LFO rate",&s->lfo_rate,0,100,PERCENT);F("Morph LFO depth",&s->lfo_depth,0,100,PERCENT);
        } else if (p->type>=PCM_KEYS && p->type<=D50) {
            F(p->type==JUNO60?"Open cassette bank":p->type==JUPITER?"Open panel bank":"Open SysEx bank",NULL,0,0,ACT);
            uint8_t *raw=s->osc[0].native.data;
            if(p->type==PCM_KEYS) {
                F("Layer 1 level",raw+86,0,99,NUM);
                if(raw[10]==1) F("Layer 2 level",raw+126,0,99,NUM);
                F("PCM filter",raw+71,0,99,NUM);
                if(raw[89]<128) F("Velocity response",raw+89,0,99,NUM);
            } else if((p->type==JUNO || p->type==JUNO60)) {
                static const char *const names[]={"DCO LFO rate","DCO LFO delay","DCO vibrato","DCO pulse width","Noise level","VCF frequency","VCF resonance","VCF envelope","VCF LFO","VCF key tracking","VCA level","Envelope attack","Envelope decay","Envelope sustain","Envelope release","Sub level"};
                for(int i=0;i<16;i++) F(names[i],raw+i,0,127,NUM);
            } else if(p->type==JP8000) {
                static const char *const c1[]={"Saw detune","Triangle offset","Noise cutoff","Harmonics","Pulse width","Osc 1 control 1","Osc 1 control 1"};
                static const char *const c2[]={"Saw mix","Triangle depth","Noise resonance","Feedback mix","PWM depth","Osc 1 control 2","Osc 1 control 2"};
                int kind=bound(raw[30],0,6);
                F("Osc 1 wave",raw+30,0,6,NUM);
                if(kind<5) {F(c1[kind],raw+31,0,127,NUM);F(c2[kind],raw+32,0,127,NUM);}
                F("Osc LFO rate",raw+17,0,127,NUM);F("Osc LFO delay",raw+18,0,127,NUM);
                F("Osc 2 wave",raw+33,0,2,NUM);F("Osc 2 tune",raw+35,1,49,NUM);F("Osc 2 fine",raw+36,0,100,NUM);
                F("Osc balance",raw+23,0,127,NUM);F("Ring modulation",raw+21,0,1,BOOL);F("Cross modulation",raw+22,0,127,NUM);
                F("VCF type",raw+39,0,2,NUM);F("VCF slope",raw+40,0,1,NUM);F("VCF frequency",raw+41,0,127,NUM);F("VCF resonance",raw+42,0,127,NUM);
                F("Filter envelope",raw+46,0,127,NUM);F("Amp attack",raw+54,0,127,NUM);F("Amp release",raw+57,0,127,NUM);
                F("Chorus level",raw+62,0,127,NUM);F("Delay type",raw+63,0,4,NUM);
                F("Delay time",raw+64,0,127,NUM);F("Delay feedback",raw+65,0,127,NUM);F("Delay level",raw+66,0,127,NUM);
            } else if(p->type==JX8P) {
                F("DCO 1 wave",raw+12,0,127,NUM);F("DCO 2 wave",raw+17,0,127,NUM);F("DCO 2 fine",raw+20,0,127,NUM);
                F("Osc 1 level",raw+28,0,127,NUM);F("Osc 2 level",raw+29,0,127,NUM);F("Cross modulation",raw+18,0,127,NUM);
                F("VCF frequency",raw+34,0,127,NUM);F("VCF resonance",raw+35,0,127,NUM);F("Filter envelope",raw+37,0,127,NUM);
                F("Chorus",raw+43,0,127,NUM);F("Amp attack",raw+52,0,127,NUM);F("Amp release",raw+55,0,127,NUM);
            } else if(p->type==JUPITER) {
                F("VCO 1 wave",raw+17,0,3,NUM);F("VCO 2 wave",raw+20,0,3,NUM);F("VCO 2 tune",raw+18,0,255,NUM);
                F("Cross modulation",raw+15,0,255,NUM);F("Hard sync",raw+46,0,1,BOOL);F("Osc balance",raw+21,0,255,NUM);
                F("VCF frequency",raw+23,0,255,NUM);F("VCF resonance",raw+24,0,255,NUM);F("Filter envelope",raw+25,0,255,NUM);
                F("Amp attack",raw+33,0,255,NUM);F("Amp release",raw+36,0,255,NUM);
            } else if(p->type==D50) {
                for(int i=0;i<4;i++) {
                    static const char *const pitch[]={"Upper 1 pitch","Upper 2 pitch","Lower 1 pitch","Lower 2 pitch"};
                    static const char *const amp[]={"Upper 1 level","Upper 2 level","Lower 1 level","Lower 2 level"};
                    uint8_t *r=raw+(i/2)*192+(i%2)*64;
                    F(pitch[i],r,0,72,NUM);F(amp[i],r+35,0,100,NUM);
                }
            } else if(p->type==OB_SIX) {
                F("Osc A pitch",raw,0,60,NUM);F("Osc B pitch",raw+1,0,60,NUM);
                F("Osc B fine",raw+2,0,254,NUM);F("Osc A shape",raw+3,0,255,NUM);
                F("Osc B shape",raw+4,0,255,NUM);F("Osc A width",raw+5,0,255,NUM);
                F("Osc B width",raw+6,0,255,NUM);F("Osc A level",raw+7,0,127,NUM);
                F("Osc B level",raw+8,0,127,NUM);F("Sub level",raw+9,0,127,NUM);
                F("VCF frequency",raw+19,0,164,NUM);F("VCF resonance",raw+20,0,127,NUM);
                F("Filter LP / notch / HP",raw+23,0,127,NUM);F("Band-pass",raw+26,0,1,BOOL);
                F("Filter envelope",raw+29,0,254,NUM);
            } else {
                F("Osc A pitch",raw,0,120,NUM);F("Osc B pitch",raw+1,0,120,NUM);
                F("Osc B fine",raw+2,0,127,NUM);
                F("Osc A saw",raw+3,0,1,BOOL);F("Osc A pulse",raw+4,0,1,BOOL);
                F("Osc B saw",raw+5,0,1,BOOL);F("Osc B triangle",raw+6,0,1,BOOL);
                F("Osc B pulse",raw+7,0,1,BOOL);F("Osc A width",raw+8,0,127,NUM);
                F("Osc B width",raw+9,0,127,NUM);F("Hard sync",raw+10,0,1,BOOL);
                F("Osc A level",raw+14,0,127,NUM);F("Osc B level",raw+15,0,127,NUM);
                F("Noise level",raw+16,0,127,NUM);F("VCF frequency",raw+17,0,127,NUM);
                F("VCF resonance",raw+18,0,127,NUM);F("Filter revision",raw+20,0,1,NUM);
                F("Filter envelope",raw+40,0,127,NUM);
                F("Filter attack",raw+43,0,127,NUM);F("Filter decay",raw+45,0,127,NUM);
                F("Filter sustain",raw+47,0,127,NUM);F("Filter release",raw+49,0,127,NUM);
            }
        } else if (p->type == DX) {
            F("Import DX7 SysEx", NULL, 0, 0, ACT);
            F("Oscillator key sync",&s->dx[136],0,1,BOOL);
            F("Algorithm", &s->dx[134], 0, 31, PLUS);
            F("Feedback", &s->dx[135], 0, 7, NUM);
            F("Operator", NULL, 0, 5, PLUS);
            uint8_t *o = s->dx + (5 - ui.op) * 21;
            F("Output level", &o[16], 0, 99, NUM);
            F("Frequency mode", &o[17], 0, 1, BOOL);
            F("Amp mod sensitivity", &o[14], 0, 3, NUM);
            F("Frequency coarse", &o[18], 0, 31, NUM);
            F("Frequency fine", &o[19], 0, 99, NUM);
            F("Detune", &o[20], 0, 14, NUM);
            F("Velocity sensitivity", &o[15], 0, 7, NUM);
            F("Key breakpoint",&o[8],0,99,DX_BREAK);
            F("Lower key depth",&o[9],0,99,NUM);
            F("Upper key depth",&o[10],0,99,NUM);
            F("Lower key curve",&o[11],0,3,DX_CURVE);
            F("Upper key curve",&o[12],0,3,DX_CURVE);
            F("Key rate scaling",&o[13],0,7,NUM);
            static const char *eg[] = {"Rate 1",  "Rate 2",  "Rate 3",  "Rate 4",
                                       "Level 1", "Level 2", "Level 3", "Level 4"};
            for (int i = 0; i < 8; i++)
                F(eg[i], &o[i], 0, 99, NUM);
            F("LFO speed", &s->dx[137], 0, 99, NUM);
            F("LFO waveform", &s->dx[142], 0, 5, LFO_SHAPE);
            F("LFO delay", &s->dx[138], 0, 99, NUM);
            F("LFO key sync", &s->dx[141], 0, 1, BOOL);
            F("Amp mod depth", &s->dx[140], 0, 99, NUM);
            F("Pitch mod depth", &s->dx[139], 0, 99, NUM);
            F("Pitch mod sensitivity", &s->dx[143], 0, 7, NUM);
            F("Key transpose", &s->dx[144], 0, 48, DX_TUNE);
            static const char *pitch_eg[] = {"Pitch rate 1","Pitch rate 2","Pitch rate 3","Pitch rate 4",
                                            "Pitch level 1","Pitch level 2","Pitch level 3","Pitch level 4"};
            for (int i=0; i<8; i++) F(pitch_eg[i], &s->dx[126+i], 0, 99, NUM);
        } else if (p->type == VECTOR) {
            F("Load table A", NULL, 0, 0, ACT);
            F("Load table B", NULL, 0, 0, ACT);
            F("Wavetable position", &p->tone, 0, 100, PERCENT);
            F("Oscillator A / B", &s->blend, 0, 100, PERCENT);
            F("Osc A pitch", &song.bank[selected_patch()].tune[0],0,48,OSC_TUNE);
            F("Osc A fine", &song.bank[selected_patch()].fine[0],0,100,OSC_FINE);
            F("Osc B pitch", &song.bank[selected_patch()].tune[1],0,48,OSC_TUNE);
            F("Osc B fine", &song.bank[selected_patch()].fine[1],0,100,OSC_FINE);
            F("Osc B detune", &p->shape, 0, 100, PERCENT);
            F("Unison voices", &s->unison, 1, 4, NUM);
            F("Unison detune", &s->detune, 0, 100, PERCENT);
            F("Unison width",&play->width,0,100,PERCENT);
            F("WT envelope",&play->wt_env,0,100,NUM);
            F("WT env decay",&play->wt_decay,0,100,NUM);
            F("Phase warp", &s->warp, 0, 100, PERCENT);
            F("Sub oscillator", &s->sub, 0, 100, PERCENT);
            F("Morph LFO rate", &s->lfo_rate, 0, 100, PERCENT);
            F("Morph LFO depth", &s->lfo_depth, 0, 100, PERCENT);
        } else {
            F(((const char *[]){"Pulse width", "FM ratio", "Wave morph", "String brightness", "Kick decay",
                                "Snare decay", "Hat decay", "Tone", "Tone", "Tone",
                                "Kit decay", "Grain size"})[p->type],
              &p->tone, 0, 100, PERCENT);
            F(((const char *[]){"Saw / pulse", "FM index", "Detune blend", "String feedback",
                                "Pitch sweep", "Noise mix", "Metal mix", "Brightness", "Shape", "Shape",
                                song.kit[selected_patch()]?"Kit tune":"Kit timbre", "Grain scatter"})[p->type],
              &p->shape, 0, 100, PERCENT);
        }
        int id=selected_patch();
        ExpressionMap *map=&song.expression[id];
        int last_target=table_engine(p->type)?EXPR_POSITION:EXPR_LEVEL;
        F("Bend range",&map->bend_range,0,24,NUM);
        F("Pressure target",&map->pressure_target,EXPR_OFF,last_target,NUM);
        F("Pressure depth",&map->pressure_depth,0,100,NUM);
        F("Wheel target",&map->wheel_target,EXPR_OFF,last_target,NUM);
        F("Wheel depth",&map->wheel_depth,0,100,NUM);
        VoiceMod *mod=&song.modulation[id];
        F("Voice LFO shape",&mod->shape,0,3,MOD_SHAPE);
        F("Voice LFO rate",&mod->rate,0,100,MOD_HZ);
        F("LFO to cutoff",&mod->cutoff,0,100,PERCENT);
        F("LFO to volume",&mod->amplitude,0,100,PERCENT);
        F("Velocity to cutoff",&mod->velocity,0,100,PERCENT);
        if(p->type==FM) {
            F("Ratio fine",&song.timbre[id].fine,0,100,PERCENT);
            F("Mod feedback",&song.timbre[id].feedback,0,100,PERCENT);
            F("Mod decay",&song.timbre[id].decay,0,100,PERCENT);
        }
        if(p->type==ANALOG) {
            F("Unison width",&play->width,0,100,PERCENT);
            F("Unison detune",&s->detune,0,100,PERCENT);
            F("Sub octave",&song.timbre[id].sub,0,100,PERCENT);
            F("PWM LFO rate",&song.pwm_rate[id],0,100,PERCENT);
            F("PWM LFO depth",&song.pwm_depth[id],0,100,PERCENT);
        }
        Articulation *art=&song.articulation[id];
        if(p->type==ANALOG || p->type==WAVE || p->type==VECTOR) {
            F("Filter env depth",&song.timbre[id].filter_env.depth,0,100,PERCENT);
            F("Filter env attack",&song.timbre[id].filter_env.attack,0,100,PERCENT);
            F("Filter env decay",&song.timbre[id].filter_env.decay,0,100,PERCENT);
        }
        if(p->type==KIT) {
            if(song.kit[id]>0 && song.kit[id]<USER_KIT) {F("Voice path",&song.timbre[id].drum_color.machine,0,1,KIT_PATH);}
            F("Kit drive",&song.timbre[id].drum_color.drive,0,100,PERCENT);
            F("Stick accent",&song.timbre[id].drum_color.accent,0,100,PERCENT);
        }
        if(p->type==CHIP) {
            F("Pitch drop",&song.timbre[id].pitch_env.depth,0,100,PERCENT);
            F("Pitch fall time",&song.timbre[id].pitch_env.time,0,100,PERCENT);
        }
        if(p->type==PLUCK) F("Pick position",&art->pick_position,0,100,PERCENT);
        if(p->type>=KICK && p->type<=HAT) {
            DrumVoice *d=&song.percussion[id];
            F("Drum model",&d->model,0,last_drum_model(p->type),DRUM_MODEL);
            if(d->model) {
                F("Drum tune",&d->tune,0,48,OSC_TUNE);
                F(p->type==KICK?"Sweep time":p->type==SNARE?"Body time":"Metal decay",&d->contour,0,100,PERCENT);
                F(p->type==KICK?"Beater tone":p->type==SNARE?"Wire tone":"Metal tone",&d->color,0,100,PERCENT);
            }
            F("Impact",&art->impact,0,100,PERCENT);
        }
        if(p->type==GRANULAR) {
            F("Grain position",&art->grain_position,0,100,PERCENT);
            F("Freeze scan",&art->grain_freeze,0,1,BOOL);
            F("Grain drift",&art->grain_drift,0,100,NUM);
            F("Grain overlap",&art->grain_pairs,1,3,NUM);
            F("Grain width",&art->grain_width,0,100,PERCENT);
        }
        if(p->type==WAVE) {
            F("Phase bend",&song.timbre[id].bend,0,100,PERCENT);
            F("LFO to wave morph",&art->wave_motion,0,100,PERCENT);
        }
        if (p->type==KIT) {
            DrumPad *pad=&song.pad[selected_patch()][ui.drum];
            F("Drum voice",NULL,0,8,PAD_INDEX);
            F("Pad tune",&pad->tune,0,48,OSC_TUNE);
            F("Pad decay",&pad->decay,0,100,PERCENT);
            F("Pad level",&pad->level,0,100,PERCENT);
        }
        if(p->type==SAMPLE) {F("Keyboard zones",&play->keymap,0,1,BOOL);}
        if(p->type==KIT || (p->type==SAMPLE && play->keymap)) {
            if(p->type==SAMPLE) {F("Sample zone",NULL,0,SAMPLE_ZONES-1,NUM);}
            SampleZone *zone=&play->zone[p->type==KIT?ui.drum:ui.zone];
            if(p->type==SAMPLE) {F("Zone root",&zone->root,1,120,NUM);}
            F("Velocity layer",&ui.layer,0,1,NUM);
            F("Assign WAV",NULL,0,0,ACT);
            F("Clear layer",NULL,0,0,ACT);
            F("Velocity split",&zone->split,1,127,NUM);
            if(p->type==KIT) {F("Choke group",&zone->choke,0,4,NUM);}
        }
        if (p->type != KIT && !(p->type >= KICK && p->type <= HAT)) {
            F("Attack", &p->attack, 0, 100, PERCENT);
            F("Decay", &p->decay, 0, 100, PERCENT);
            F("Sustain", &p->sustain, 0, 100, PERCENT);
            F("Release", &p->release, 0, 100, PERCENT);
        }
        F("Filter mode", &song.filter_mode[selected_patch()], 0, 3, FILTER_MODE);
        F("Cutoff", &p->cutoff, 0, 100, PERCENT);
        F("Resonance", &p->resonance, 0, 100, PERCENT);
        if (p->type == SAMPLE || p->type == GRANULAR) {
            if (p->type == GRANULAR) F("Scan speed", &s->lfo_rate, 0, 100, PERCENT);
            F("WAV source", NULL, -1, nsamples - 1, FILESEL);
            F("Browse WAV", NULL, 0, 0, ACT);
            F("Sample microphone",NULL,0,0,ACT);
            F("Record from",&ui.capture_source,0,TRACKS+SEND_COUNT,NUM);
            F("Resample audio",NULL,0,0,ACT);
            F("Sample start", &p->sample_start, 0, song.sample_opts[selected_patch()].end-1, PERCENT);
            int patch_id = selected_patch();
            F("Sample end", &song.sample_opts[patch_id].end, p->sample_start+1, 100, PERCENT);
            SampleEdit *e=&song.sample_edit[patch_id];
            if(p->type==SAMPLE) {
                if(!play->keymap) {F("Playback", &e->mode, 0, SAMPLE_BEATS, NUM);}
                if(!play->keymap && e->mode==SAMPLE_BEATS) {F("Loop beats",&play->beat_length,0,5,NUM);}
                if(!play->keymap && (e->mode==SAMPLE_SLICES || e->mode==SAMPLE_BEATS)) {
                    F("Slice grid",&e->slices,0,4,NUM);
                    F("Slice marker",NULL,0,(2<<e->slices)-2,NUM);
                    F("Marker offset",NULL,-45,45,NUM);
                    F("Detect attacks",NULL,0,0,ACT);
                }
                F("Transpose",&e->tune,0,48,NUM);F("Fine tune",&e->fine,0,100,NUM);
            }
            if(p->type==GRANULAR) {F("Transpose",&e->tune,0,48,NUM);F("Fine tune",&e->fine,0,100,NUM);}
            F("Stereo WAV",&e->stereo,0,1,BOOL);
            if(p->type==GRANULAR || play->keymap || e->mode==SAMPLE_GATE || e->mode==SAMPLE_BEATS) {
                F("Loop", &song.sample_opts[patch_id].loop, 0, 1, BOOL);
                if(p->type==SAMPLE && (e->mode==SAMPLE_GATE || play->keymap) && song.sample_opts[patch_id].loop) {
                    F("Snap loop to zero",&art->loop_snap,0,1,BOOL);
                    F("Loop start",&e->loop_in,0,e->loop_out-1,PERCENT);
                    F("Loop end",&e->loop_out,e->loop_in+1,100,PERCENT);
                    F("Loop crossfade",&e->fade,0,100,NUM);
                }
            }
            F("Reverse", &song.sample_opts[patch_id].reverse, 0, 1, BOOL);
            F("Root MIDI note", &song.sample_opts[patch_id].root, 0, 120, NUM);
        }
    } else if (ui.page == MIXER) {
        F("Level", &a->level, 0, 100, PERCENT);
        F("Pan", &a->pan, 0, 100, PAN);
        F("Mute", &a->mute, 0, 1, BOOL);
        F("Solo", &a->solo, 0, 1, BOOL);
        F("A / Delay send", &a->aux[0], 0, 100, PERCENT);
        F("B / Room send", &a->aux[1], 0, 100, PERCENT);
        F("Instrument mode", &a->free_mode, 0, 1, MODE);
        F("Track instrument", &a->patch, 0, PATCHES - 1, BANKNO);
    } else if (ui.page == PROCESS) {
        F("FX target", &ui.master_bus, 0, 1, FX_TARGET);
        for (int i = 0; i < 2; i++) {
            Insert *v = ui.master_bus ? &song.master_ins[i] : &a->ins[i];
            F(i ? "Insert 2" : "Insert 1", &v->type, 0, FXCOUNT - 1, FX);
            F("Amount", &v->amount, 0, 100, PERCENT);
            F("Wet mix", &v->mix, 0, 100, PERCENT);
        }
        for (int i = 0; i < 4; i++) {
            Band *b = ui.master_bus ? &song.master_eq[i] : &a->eq[i];
            F(((const char *[]){"EQ 1 / Frequency", "EQ 2 / Frequency", "EQ 3 / Frequency",
                                "EQ 4 / Frequency"})[i],
              &b->freq, 0, 100, EQF);
            F("Gain", &b->gain, 0, 36, EQGAIN);
            F("Bandwidth / Q", &b->q, 0, 100, EQQ);
        }
        F("Swap insert order", NULL, 0, 0, ACT);
    } else if (ui.page == SENDS) {
        F("Delay circuit", &song.delaytype, 0, DELAYS - 1, DELAY);
        F("Time division", &song.division, 0, 6, DIV);
        F("Feedback", &song.feedback, 0, 92, PERCENT);
        F("HF damping", &song.damping, 0, 100, PERCENT);
        F("Delay return", &song.return_a, 0, 100, PERCENT);
        F("Room decay", &song.room, 0, 100, PERCENT);
        F("Room return", &song.return_b, 0, 100, PERCENT);
        F("Master level", &song.master, 0, 100, PERCENT);
        F(mic_on() ? "Disable microphone" : "Enable microphone", NULL, 0, 0, ACT);
        F("Mic input track", &song.mic_track, 0, TRACKS - 1, PLUS);
        F("Mic input gain", &song.mic_gain, 0, 100, PERCENT);
        F("MIDI note output", &song.midi_out, 0, 1, BOOL);
        F("MIDI tempo input", &song.midi_sync, 0, 1, BOOL);
    } else if (ui.page == CHAIN) {
        F("Song chain", &song.arrange, 0, 1, BOOL);
        F("Chain length", &song.order_length, 1, 32, NUM);
        F("Scene", &song.order[ui.order], 0, SCENES - 1, PLUS);
        F("Bars", &song.bars[ui.order], 1, 16, NUM);
        F("Duplicate position", NULL, 0, 0, ACT);
        F("Remove position", NULL, 0, 0, ACT);
        F("Insert live scene", NULL, 0, 0, ACT);
        F("Move earlier", NULL, 0, 0, ACT);
        F("Move later", NULL, 0, 0, ACT);
    } else if (ui.page == PROJECT) {
        F("Tempo", &song.bpm, 40, 240, NUM);
        F("Swing", &song.swing, 0, 65, PERCENT);
        F("Launch grid", &song.quant, 0, 2, QUANT);
        F("Save project", NULL, 0, 0, ACT);
        F("Open project", NULL, 0, 0, ACT);
        F("New project", NULL, 0, 0, ACT);
        F("Import project pack", NULL, 0, 0, ACT);
        F(recording() ? "Finish WAV take" : "Record master WAV", NULL, 0, 0, ACT);
        F("Save project as", NULL, 0, 0, ACT);
        F("Export project pack", NULL, 0, 0, ACT);
        F("Save as template", NULL, 0, 0, ACT);
        F("Rename project", NULL, 0, 0, ACT);
    }
#undef F
    return n;
}
void value_text(char *buf, int cap, Field f) {
    int v = f.value                          ? *f.value
            : !strcmp(f.label, "Operator")   ? ui.op
                                             : 0;
    if(!strncmp(f.label,"Route ",6)) {
        if(strstr(f.label,"source")) snprintf(buf,cap,"%s",(const char *const[]){"Off","LFO","Env A","Env B","Velocity","Wheel","Pressure"}[bound(v,0,ROUTE_PRESSURE)]);
        else if(strstr(f.label,"target")) snprintf(buf,cap,"%s",(const char *const[]){"Color A","Color B","Balance","Detail A","Detail B","Cross mod","Cutoff"}[bound(v,0,MOD_TARGETS-1)]);
        else snprintf(buf,cap,"%+d%%",(v-49)*100/49);
        return;
    }
    if(!strcmp(f.label,"Layer A mode") || !strcmp(f.label,"Layer B mode")) {
        snprintf(buf,cap,"%s",layer_mode_name(song.patch[selected_patch()].type,v));return;
    }
    if(!strcmp(f.label,"Layer A motion") || !strcmp(f.label,"Layer B motion")) {
        snprintf(buf,cap,"%+d%%",2*(v-50));return;
    }
    if(strstr(f.label," bloom")) {snprintf(buf,cap,"%.0f ms",.6f+1600.f*v*v*v*.000001f);return;}
    if(strstr(f.label," contour decay")) {snprintf(buf,cap,"%.0f ms",9.f+3400.f*v*v*v*.000001f);return;}
    if(!strcmp(f.label,"Playback")) {snprintf(buf,cap,"%s",(const char *[]){"Gate","One-shot","Slices","Beat warp"}[v]);return;}
    if(!strcmp(f.label,"Loop beats")) {snprintf(buf,cap,"%d beats",1<<v);return;}
    if(!strcmp(f.label,"Glide time")) {snprintf(buf,cap,"%d ms",glide_ms(v));return;}
    if(!strcmp(f.label,"Bend range")) {snprintf(buf,cap,"+/- %d st",v);return;}
    if(!strcmp(f.label,"Pressure target") || !strcmp(f.label,"Wheel target")) {
        snprintf(buf,cap,"%s",(const char *[]){"Off","Cutoff","Level","WT position"}[v]);return;
    }
    if(!strcmp(f.label,"Pressure depth") || !strcmp(f.label,"Wheel depth")) {
        snprintf(buf,cap,"%+d%%",2*(v-50));return;
    }
    if(!strcmp(f.label,"WT envelope")) {snprintf(buf,cap,"%+d%%",(v-50)*2);return;}
    if(!strcmp(f.label,"Filter env attack")) {snprintf(buf,cap,"%.1f ms",.35+.10*v*v);return;}
    if(!strcmp(f.label,"Filter env decay")) {snprintf(buf,cap,"%.0f ms",9+.19*v*v);return;}
    if(!strcmp(f.label,"Pitch fall time")) {snprintf(buf,cap,"%.1f ms",1+.025*v*v);return;}
    if(!strcmp(f.label,"Pitch drop")) {snprintf(buf,cap,"%.1f st",12*log2(1+.0007*v*v));return;}
    if(!strcmp(f.label,"WT env decay")) {snprintf(buf,cap,"%.0f ms",5+.25f*v*v);return;}
    if(!strcmp(f.label,"Velocity layer")) {snprintf(buf,cap,"%s",v?"Hard":"Soft");return;}
    if(!strcmp(f.label,"Sample zone")) {snprintf(buf,cap,"%d / %d",ui.zone+1,SAMPLE_ZONES);return;}
    if(!strcmp(f.label,"Zone root")) {note_name(v,buf);return;}
    if(!strcmp(f.label,"Record from")) {
        char name[64];snprintf(buf,cap,"%s",tr(resample_label(name,sizeof name,v)));return;
    }
    if(!strcmp(f.label,"Assign WAV")) {
        int patch=selected_patch(),z=song.patch[patch].type==KIT?ui.drum:ui.zone;
        const char *name=song.play[patch].zone[z].wav[ui.layer];
        snprintf(buf,cap,"%s",*name?sample_title(name):"Choose WAV");return;
    }
    if(!strcmp(f.label,"Slice grid")) {snprintf(buf,cap,"%d slices",2<<v);return;}
    if(!strcmp(f.label,"Slice marker") || !strcmp(f.label,"Marker offset")) {
        const SampleEdit *e=&song.sample_edit[selected_patch()];
        int i=bound(ui.slice_marker,0,(2<<e->slices)-2);
        if(!strcmp(f.label,"Slice marker")) snprintf(buf,cap,"%d / %d",i+1,(2<<e->slices)-1);
        else snprintf(buf,cap,"%+d%% of slice",e->offset[i]);
        return;
    }
    if(!strcmp(f.label,"Transpose")) {snprintf(buf,cap,"%+d st",v-24);return;}
    if(!strcmp(f.label,"Fine tune")) {snprintf(buf,cap,"%+d ct",v-50);return;}
    if(!strcmp(f.label,"Loop crossfade")) {snprintf(buf,cap,"%d ms",v);return;}
    if (!strcmp(f.label,"Frequency mode")) {snprintf(buf,cap,"%s",v?"Fixed Hz":"Ratio");return;}
    if (!strcmp(f.label,"Osc B detune")) {snprintf(buf,cap,"+%.1f ct",1200*log2(1+.00012*v));return;}
    if (!strcmp(f.label,"Kit tune")) {snprintf(buf,cap,"%+.1f st",(v-50)*.096f);return;}
    if (!strcmp(f.label,"PWM LFO rate")) {snprintf(buf,cap,"%.2f Hz",.05+.0012*v*v);return;}
    if (!strcmp(f.label,"Cutoff")) { snprintf(buf,cap,"%.0f Hz",50*pow(160,v*.01)); return; }
    if(!strcmp(f.label,"Bass circuit")) {snprintf(buf,cap,"%s",tr((const char *[]){"Ladder","Acid saw","Acid square"}[v]));return;}
    if(!strcmp(f.label,"Chip arp rate")) {if(v) snprintf(buf,cap,"%d Hz",v);else snprintf(buf,cap,"Off");return;}
    if(!strncmp(f.label,"Arp interval ",13)) {snprintf(buf,cap,"+%d st",v);return;}
    if(!strcmp(f.label,"Osc pulse width")) {if(v) snprintf(buf,cap,"%.1f%%",100*trio_pulse_width(v));else snprintf(buf,cap,"%s",tr("Shared"));return;}
    if (!strcmp(f.label,"Grain drift")) {snprintf(buf,cap,"+/- %d ct",v);return;}
    if(!strcmp(f.label,"Osc 1 wave")) {
        const char *names[]={"Super Saw","Triangle Mod","Noise","Feedback","Pulse","Saw","Triangle"};
        snprintf(buf,cap,"%s",names[bound(v,0,6)]);return;
    }
    if (!strcmp(f.label,"Grain overlap")) {snprintf(buf,cap,"%d",2*v);return;}
    if (!strcmp(f.label,"Grain size")) { snprintf(buf,cap,"%.1f ms",2*(240+(int)(v*.01f*3900))*1000./SR); return; }
    if (!strcmp(f.label,"Ratio fine")) {snprintf(buf,cap,"+%.2f",v*.01f);return;}
    if (!strcmp(f.label,"Mod decay")) {if(v) snprintf(buf,cap,"%.0f ms",8+.18f*v*v);else snprintf(buf,cap,"Sustain");return;}
    if (!strcmp(f.label,"FM ratio")) { snprintf(buf,cap,"%d:1",1+(int)(v*.01f*7)); return; }
    if (!strcmp(f.label,"Scan speed")) { snprintf(buf,cap,"%d%%",2*v); return; }
    if (!strcmp(f.label,"Morph LFO rate")) { snprintf(buf,cap,"%.2f Hz",.06+v*v*.001); return; }
    if (!strcmp(f.label,"Oscillator")) { snprintf(buf,cap,"Osc %d",ui.osc+1); return; }
    const char *s = NULL;
    switch (f.kind) {
    case MODE:
        s = v ? "Free" : "Track";
        break;
    case FX_TARGET: s = v ? "Master" : "Track"; break;
    case WAVE_SHAPE: s=(const char *[]){"Triangle","Saw","Pulse","Noise"}[v]; break;
    case PAD_INDEX: s=kit_pad_label(song.kit[selected_patch()],ui.drum);break;
    case SUB_WAVEFORM: snprintf(buf,cap,"%s",((const char *[]){"Sine","Ramp","Square"})[bound(v,0,2)]); return;
    case SUB_OCTAVE: snprintf(buf,cap,"%+d oct",v-2); return;
    case SUB_GAIN: snprintf(buf,cap,"%.1f dB",-70.f+.76f*v); return;
    case OSC_TUNE: snprintf(buf,cap,"%+d st",v-24); return;
    case OSC_FINE: snprintf(buf,cap,"%+d ct",v-50); return;
    case DX_BREAK: note_name(v+17,buf);return;
    case DX_CURVE: s=(const char *[]){"Linear -","Exp -","Exp +","Linear +"}[v];break;
    case MOD_SHAPE: s=(const char *[]){"Sine","Triangle","Saw up","Square"}[v];break;
    case MOD_HZ: snprintf(buf,cap,"%.2f Hz",.05f+.001995f*v*v);return;
    case LFO_SHAPE: s = (const char *[]){"Triangle","Saw down","Saw up","Square","Sine","Sample & hold"}[v]; break;
    case DX_TUNE: snprintf(buf, cap, "%+d st", v-24); return;
    case FILTER_MODE: s = (const char *[]){"Low-pass", "Band-pass", "High-pass", "Notch"}[v]; break;
    case DRUM_MODEL: {
        static const char *const names[3][6]={
            {"Classic","Sub sine","Punch","Membrane","Driven"},
            {"Classic","Two skins","Handclap","Rimshot","Brush","Gated shell"},
            {"Classic","Oscillator metal","Pedal","Ride bell","Shaker"}
        };
        s=tr(names[song.patch[selected_patch()].type-KICK][v]);break;
    }
    case KIT_PATH: s=v?"Machine":"Recorded";break;
    case KIT_MODEL: s = kit_names[v]; break;
    case VOICE_MODE: s = v ? "Mono" : "Poly"; break;
    case TYPE:
        s = engines[v];
        break;
    case BOOL:
        s = v ? "On" : "Off";
        break;
    case FX:
        s = fxnames[v];
        break;
    case DELAY:
        s = delaynames[v];
        break;
    case DIV:
        s = divisions[v];
        break;
    case QUANT:
        s = ((const char *[]){"1/16", "Beat", "Bar"})[v];
        break;
    case FILESEL:
        s = sample_title(song.patch[selected_patch()].sample);
        if (!*s)
            s = "Choose WAV";
        break;
    case ACT:
        s = tr("Open");
        break;
    case BANKNO:
        snprintf(buf, cap, "%02d  %s", v + 1, song.patch[v].type == KIT ? kit_names[song.kit[v]] : engines[song.patch[v].type]);
        return;
    case EQF:
        snprintf(buf, cap, "%d Hz", (int)(30 * powf(600, v * .01f)));
        return;
    case EQGAIN:
        snprintf(buf, cap, "%+d dB", v - 18);
        return;
    case EQQ:
        snprintf(buf, cap, "%.2f", .35 + v * .0565);
        return;
    case PAN:
        if (v == 50)
            s = "Center";
        else {
            snprintf(buf, cap, "%c %d", v < 50 ? 'L' : 'R', abs(v - 50) * 2);
            return;
        }
        break;
    case PULSE_DUTY:
        snprintf(buf,cap,"%.1f%%",100*trio_pulse_width(v));return;
    case PERCENT:
        snprintf(buf, cap, "%d%%", v);
        return;
    default:
        snprintf(buf, cap, "%d", f.kind == PLUS ? v + 1 : v);
        return;
    }
    snprintf(buf, cap, "%s", s);
}
void ensure_pattern(void) {
    if (!clip()->length) {
        clip()->length = 16;
        clip()->patch = song.track[ui.track].patch;
        ui.dirty = 1;
    }
}
void set_pattern_length(int n) {
    n = bound(n, 1, STEPS);
    if (clip()->length == n) return;
    remember_edit();
    ensure_pattern();
    clip()->length = n;
    ui.row = bound(ui.row, 0, n - 1);
    ui.dirty = 1;
}
void open_length(void) {
    ui.length_return = ui.modal;
    ui.length_draft = clip()->length ? clip()->length : 16;
    ui.row = bound(ui.row, 0, ui.length_draft - 1);
    ui.modal = PATTERN_LENGTH;
}
void open_step_controls(void) {
    open_length();
    ui.modal=STEP_DETAIL;
    ui.step_field=0;
}
void open_tracker(void) {
    ui.tracker_return=ui.modal;
    ui.modal=TRACKER;
    ui.col=ui.rolllength==2 ? TRACKER_VELOCITY : ui.rolllength==1 && !tracker_uses_repeat(selected_patch()) ? TRACKER_LENGTH : TRACKER_EVENT;
    ui.editing=0;
}
static void switchpage(int page) {
    page=(page+PAGES)%PAGES;
    if(page==PREFERENCES) {settings_open();return;}
    ui.col=TRACKER_EVENT;
    ui.page=page;
    ui.sends_from_track=0; ui.instrument_open=PICK_ENGINE; ui.engine_cursor=ui.preset=-1;
    ui.rack = ui.panel = ui.param = 0;
    ui.patch_focus = 0;
    ui.field = ui.window = ui.editing = 0;
    ui.modal = NONE;
}
/* Search locally around each division. Score the rise from the preceding
   window on both channels, so a transient panned to one side still wins. */
static void detect_attacks(void) {
    Project *owner=&song;int id=selected_patch();
    const Patch *patch=&owner->patch[id];int index=sample_file_index(patch);
    if(index<0 || !samples[index].pcm) {notice("Choose a WAV first");return;}
    const Sample *s=&samples[index];
    SampleEdit result=owner->sample_edit[id];
    int begin=bound(s->count*(patch->sample_start*.01f),0,s->count-2);
    int end=bound(s->count*(owner->sample_opts[id].end*.01f),begin+2,s->count);
    int span=end-begin,count=2<<result.slices;
    SDL_UnlockAudioDevice(device);
    for(int j=1;j<count;j++) {
        float best=.0001f;int offset=0;
        int grid=(int)((int64_t)span*j/count),width=span/count;
        int window=bound(width/40,1,96),step=bound(window/2,1,48);
        for(int p=grid-width*45/100;p<=grid+width*45/100;p+=step) {
            float rise=0;
            for(int k=0;k<window;k+=4) {
                int a=bound(begin+p+k,begin,end-1),b=bound(a-window,begin,end-1);
                rise+=fabsf(s->pcm[a])-fabsf(s->pcm[b]);
                if(s->side) rise+=fabsf(s->side[a])-fabsf(s->side[b]);
            }
            if(rise>best) {best=rise;offset=bound((p-grid)*100/(width?width:1),-45,45);}
        }
        result.offset[j-1]=offset;
    }
    SDL_LockAudioDevice(device);deck_sync();
    if(&song==owner && selected_patch()==id) {
        memcpy(owner->sample_edit[id].offset,result.offset,sizeof result.offset);
        mark_preset_edit(owner,id);ui.dirty=1;notice("Slice markers updated");
    }
}
static void changed(void) {
    if (ui.page==INSTRUMENT) mark_preset_edit(&song,selected_patch());
    ui.dirty = 1;
}
static void confirm(int op) {
    ui.modal = CONFIRM;
    ui.confirm = op;
}
/* The audio thread can finish a crossfade while the UI flushes flash. Account
   for the outgoing snapshot before deck_sync archives its slot and dirty flag. */
int finish_session_save(Project *owner,int slot,const Project *saved) {
    snprintf(owner->name,sizeof owner->name,"%s",saved->name);
    ui.slot=ui.loadedslot=slot;
    ui.dirty=memcmp(owner,saved,sizeof *saved)!=0;
    deck_sync();
    return owner==&song && !ui.dirty?SAVE_CLEAN:SAVE_SNAPSHOT;
}
int save_live_session(int slot,const char *name) {
    static Project snapshot;
    deck_sync();
    Project *owner=&song;
    stamp_midi_take();
    snapshot=*owner;
    if(name) snprintf(snapshot.name,sizeof snapshot.name,"%s",name);
    SDL_UnlockAudioDevice(device);
    if(slot<0) slot=available_slot();
    int ok=slot>=0 && save_slot(slot,&snapshot);
    if(ok) remember_slot(slot);
    SDL_LockAudioDevice(device);
    if(!ok) return slot<0?SAVE_FULL:SAVE_FAILED;
    return finish_session_save(owner,slot,&snapshot);
}
int new_session(const Project *p,int slot) {
    char error[104];
    SDL_UnlockAudioDevice(device);
    int ready=prepare_project_samples(p,error,sizeof error);
    SDL_LockAudioDevice(device);
    if(!ready) {notice(error);return 0;}
    enter_prepared_session(p,slot);
    return 1;
}
void enter_prepared_session(const Project *p,int slot) {
    surface_unpin();quick_punch_release();live_clear();
    deck_sync();
    /* During foreground replacement the output can deliver silence while
       both the old voices and the incoming wavetable cache are reset. */
    ui.library_only=1;
    SDL_UnlockAudioDevice(device);
    song = *p;
    reset_transport();
    SDL_LockAudioDevice(device);
    ui.library_only=0;
    discard_undo();
    ui.dirty = 0;
    ui.row = ui.scene = ui.track = ui.order = 0;
    ui.loadedslot = slot;
    if (slot >= 0)
        ui.slot = slot;
    ui.page = SESSION;
    ui.modal = NONE;
    ui.field = ui.window = ui.editing = 0;
    ui.scene_col = 1;
    ui.dirty = slot < 0;
}
static void execute(int op) {
    ui.modal = NONE;
    if (op == 1) {
        remember_edit();
        history[history_count-1].restore_flags = 1;
        song.clip_state[ui.scene][ui.track] = copied_flags;
        *clip() = clipboard;
        memcpy(song.timing[ui.scene][ui.track], copied_timing, sizeof copied_timing);
        memcpy(song.chord[ui.scene][ui.track], copied_chord, sizeof copied_chord);
        memcpy(song.chord_velocity[ui.scene][ui.track], copied_velocity, sizeof copied_velocity);
        memcpy(song.lengths[ui.scene][ui.track], copied_len, sizeof copied_len);
        changed();
        notice("Pattern pasted");
    }
    if (op == 2) {
        remember_edit();
        history[history_count-1].restore_flags = 1;
        song.clip_state[ui.scene][ui.track] = 0;
        memset(song.chord[ui.scene][ui.track], 0, sizeof copied_chord);
        memset(song.chord_velocity[ui.scene][ui.track], 0, sizeof copied_velocity);
        memset(song.lengths[ui.scene][ui.track], 0, sizeof copied_len);
        memset(song.timing[ui.scene][ui.track], 0, sizeof copied_timing);
        memset(clip(), 0, sizeof *clip());
        clip()->patch = song.track[ui.track].patch;
        changed();
        notice("Pattern cleared");
    }
    if(op==3) {
        int result=save_live_session(ui.slot,NULL);
        notice(result==SAVE_CLEAN?"Project saved":result==SAVE_SNAPSHOT?"Snapshot saved":"Save failed");
    } else if(op==4) {
        static Project loaded;
        int slot=ui.slot;
        SDL_UnlockAudioDevice(device);
        int ok=read_slot(slot,&loaded);
        SDL_LockAudioDevice(device);
        if(!ok) {notice("File unavailable or invalid");return;}
        if(!new_session(&loaded,slot)) return;
        ui.loadedslot=ui.slot=slot;
        SDL_UnlockAudioDevice(device);remember_slot(slot);SDL_LockAudioDevice(device);
        notice("Project loaded");
    }

}
static void clipmenu(int k) {
    Clip *c = clip();
    Track *tr = &song.track[ui.track];
    int d = k == LEFT ? -1 : k == RIGHT ? 1 : 0;
    if (k == B) {
        ui.modal = NONE;
        return;
    }
    if (k == UP || k == DOWN) {
        ui.clipaction = bound(ui.clipaction + (k == UP ? -1 : 1), 0, CLIP_ACTIONS - 1);
        return;
    }
    int a = ui.clipaction;
    if ((a == TRACK_COLOR || a == PATCH_COLOR) && (d || k == A)) {
        uint8_t *color = a == TRACK_COLOR ? &song.track_color[ui.track]
                                         : &song.instrument_color[selected_patch()];
        *color = k == A ? (*color + 1) % TRACK_COLORS : bound(*color + d, 0, TRACK_COLORS - 1);
        changed();
        return;
    }
    if (d && (a == CLIP_MODE || a == CLIP_TRACK_PATCH || a == CLIP_PATCH || a == CLIP_LENGTH)) {
        if (a == CLIP_MODE)
            tr->free_mode = d > 0;
        else if (a == CLIP_TRACK_PATCH)
            tr->patch = bound(tr->patch + d, 0, PATCHES - 1);
        else if (a == CLIP_PATCH) {
            ensure_pattern();
            c->patch = bound(c->patch + d, 0, PATCHES - 1);
        }
        else {
            set_pattern_length((c->length ? c->length : 16) + d);
            return;
        }
        changed();
        return;
    }
    if (k != A)
        return;
    if (a == CLIP_STOP) { session_stop_clip(); ui.modal = NONE; return; }
    if (a == CLIP_RESET_MIX) { reset_mix_switches(); ui.modal=NONE; return; }
    if (a == CLIP_MUTE || a == CLIP_SOLO) { session_clip_switch(a==CLIP_MUTE ? 1 : 2); ui.modal=NONE; return; }
    if (a == CLIP_DECKS) {ui.modal=PERFORM;ui.fx_tab=1;ui.xy=0;return;}
    if (a == CLIP_LIVE) { ui.modal=PERFORM; ui.fx_tab=ui.xy=0; return; }
    if (a == CLIP_OPEN) {
        ui.scene_col=0;
        open_roll();
    } else if (a == CLIP_LENGTH) {
        open_length();
    } else if (a == TRACK_NAME) {
        snprintf(ui.editname, sizeof ui.editname, "%s", song.lane_name[ui.track]);
        ui.namechar = 1;
        ui.rename_kind = NAME_TRACK;
        ui.modal = RENAME;
    } else if (a == CLIP_SAMPLE) {
        open_files(BROWSE_SAMPLE);
    } else if (a == CLIP_PADS) {
        ensure_pattern();
        ui.modal = PADS;
        ui.padrec = 0;
        ui.padlast = -1;
        ui.kit_page = 0;
    } else if (a == CLIP_MODE) {
        tr->free_mode ^= 1;
        changed();
    } else if (a == CLIP_COPY) {
        if (!c->length) {
            notice("Empty pattern");
            return;
        }
        copied_flags = song.clip_state[ui.scene][ui.track]&1;
        clipboard = *c;
        memcpy(copied_timing, song.timing[ui.scene][ui.track], sizeof copied_timing);
        memcpy(copied_chord, song.chord[ui.scene][ui.track], sizeof copied_chord);
        memcpy(copied_velocity, song.chord_velocity[ui.scene][ui.track], sizeof copied_velocity);
        memcpy(copied_len, song.lengths[ui.scene][ui.track], sizeof copied_len);
        copied = 1;
        ui.modal = NONE;
        notice("Pattern copied");
    } else if (a == CLIP_PASTE) {
        if (!copied)
            notice("Copy a pattern first");
        else if (c->length)
            confirm(1);
        else
            execute(1);
    } else if (a == CLIP_CLEAR && c->length)
        confirm(2);
    else if (a == CLIP_TRACK_PATCH || a == CLIP_PATCH) {
        ui.row = 0;
        switchpage(INSTRUMENT);
        ui.patch_focus = a;
    }
}
static void pattern_input(int k) {
    Clip *c = clip();
    ui.row = bound(ui.row,0,c->length ? c->length-1 : 15);
    Step *st=&c->steps[ui.row];
    int last_col=song.track[ui.track].free_mode ? TRACKER_PATCH : TRACKER_LENGTH;
    ui.col=bound(ui.col,0,last_col);
    if (k==B) {
        if (ui.editing) ui.editing=0;
        else {
            if (st->note) ui.rollnote=step_pitch(ui.row,tracker_voice(ui.row));
            ui.modal=ui.tracker_return;
            ui.rolllength=0;
        }
        return;
    }
    if (k==A) {
        if (!ui.editing) remember_edit();
        if (!st->note) {
            ensure_pattern();
            int pitch=tracker_note(selected_patch(),ui.rollnote,0,0);
            *st=(Step){pitch,96,90,100,1,st->patch};
            ui.rollnote=pitch;
            changed();
        }
        ui.editing^=1;
        return;
    }
    if (!c->length) return;
    if (k == X) {
        remember_edit();
        memset(song.chord[ui.scene][ui.track][ui.row], 0, 3);
        memset(song.chord_velocity[ui.scene][ui.track][ui.row], 0, 3);
        memset(song.lengths[ui.scene][ui.track][ui.row], 0, 4);
        memset(st, 0, sizeof *st);
        song.timing[ui.scene][ui.track][ui.row] = 0;
        ui.editing = 0;
        changed();
        return;
    }
    if (k == Y) {
        preview(ui.track, ui.scene, ui.row);
        return;
    }
    int dir = (k == RIGHT || k == DOWN) ? 1 : -1;
    if (k != UP && k != DOWN && k != LEFT && k != RIGHT)
        return;
    if (!ui.editing) {
        if (k == UP || k == DOWN)
            ui.row = bound(ui.row + dir, 0, c->length - 1);
        else
            ui.col = bound(ui.col + dir, 0, last_col);
        return;
    }
    int patch=selected_patch(), voice=tracker_voice(ui.row);
    int note=step_pitch(ui.row,voice);
    if (!note) return;
    int coarse=k==UP || k==DOWN;
    int delta=(k==RIGHT || k==UP) ? 1 : -1;
    if (ui.col==TRACKER_EVENT) {
        int next=tracker_note(patch,note,delta,coarse);
        if (next==note) return;
        for (int v=0;v<4;v++) if (step_pitch(ui.row,v)==next) {notice("Note already present");return;}
        if (voice) song.chord[ui.scene][ui.track][ui.row][voice-1]=next;
        else st->note=next;
        ui.rollnote=next;
        preview(ui.track,ui.scene,ui.row);
    } else if (ui.col==TRACKER_VELOCITY) {
        int old=roll_note_velocity(ui.row,voice),next=bound(old+delta*(coarse?8:1),1,127);
        if (next==old) return;
        set_voice_velocity(ui.row,voice,next);
    } else if (ui.col==TRACKER_LENGTH && !tracker_uses_repeat(patch)) {
        uint8_t *length=&song.lengths[ui.scene][ui.track][ui.row][voice];
        int old=*length?*length:1,next=bound(old+delta*(coarse?4:1),1,STEPS);
        if (old==next) return;
        *length=next;
    } else if (ui.col==TRACKER_PATCH) {
        int next=bound(st->patch+delta*(coarse?4:1),0,PATCHES);
        if (next==st->patch) return;
        st->patch=next;
    } else {
        int next=bound(st->repeat+delta,1,4);
        if (next==st->repeat) return;
        st->repeat=next;
    }
    changed();
}
void inspector_action(int k) {
    Field f[FIELD_CAPACITY];
    int n = fields(f);
    ui.field = bound(ui.field, 0, n - 1);
    if (k == UP || k == DOWN) {
        ui.field = bound(ui.field + (k == DOWN ? 1 : -1), 0, n - 1);
        return;
    }
    if (k == X || k == Y) {
        int d = k == X ? -1 : 1;
        if (ui.page == PROJECT)
            return;
        else if (ui.page == CHAIN)
            ui.order = bound(ui.order + d, 0, song.order_length - 1);
        else if (ui.page != SENDS) {
            ui.track = bound(ui.track + d, 0, TRACKS - 1);
            ui.row = 0;
        }
        return;
    }
    if (k == B) {
        int from_clip = ui.page == INSTRUMENT && ui.patch_focus;
        switchpage(SESSION);
        if (from_clip) ui.modal = CLIPMENU;
        return;
    }
    Field v = f[ui.field];
    if (v.kind == FX_TARGET) {
        if (k == A) ui.master_bus ^= 1;
        if (k == LEFT || k == RIGHT) ui.master_bus = k == RIGHT;
        return;
    }
    if (v.kind == ACT && k == A) {
        if (ui.page == INSTRUMENT) {
            if (!strcmp(v.label, "Import DX7 SysEx") || !strcmp(v.label,"Open SysEx bank") || !strcmp(v.label,"Open cassette bank") || !strcmp(v.label,"Open panel bank"))
                open_files(BROWSE_DX);
            if (!strcmp(v.label, "Load table A"))
                open_files(BROWSE_WTA);
            if (!strcmp(v.label, "Load table B"))
                open_files(BROWSE_WTB);
            if (!strcmp(v.label,"Sample microphone")) sample_capture();
            if (!strcmp(v.label,"Resample audio")) sample_resample();
            if (!strcmp(v.label,"Assign WAV")) open_zone_file();
            if (!strcmp(v.label,"Clear layer")) {
                int id=selected_patch(),z=song.patch[id].type==KIT?ui.drum:ui.zone;
                song.play[id].zone[z].wav[ui.layer][0]=0;patch_samples();changed();
            }
            if (!strcmp(v.label,"Detect attacks")) detect_attacks();
            if (!strcmp(v.label, "Browse WAV"))
                open_files(BROWSE_SAMPLE);
            return;
        }
        if (ui.page == SENDS) {
            SDL_UnlockAudioDevice(device);
            if (mic_on()) {
                mic_close();
                notice("Microphone off");
            } else
                notice(mic_open() ? "Microphone routed" : "Capture unavailable");
            SDL_LockAudioDevice(device);
            return;
        }
        if (ui.page == CHAIN) {
            int n = song.order_length, i = ui.order;
            if (ui.field == CHAIN_DUPLICATE || ui.field == CHAIN_INSERT) {
                if (n == 32) { notice("Chain is full"); return; }
                memmove(song.order+i+1, song.order+i, n-i);
                memmove(song.bars+i+1, song.bars+i, n-i);
                song.order_length++; ui.order++;
                if(ui.field==CHAIN_INSERT) {song.order[ui.order]=ui.scene;song.bars[ui.order]=1;}
                chain_splice(ui.order, 1);
            } else if(ui.field==CHAIN_REMOVE) {
                if (n == 1) { notice("Keep one chain position"); return; }
                memmove(song.order+i, song.order+i+1, n-i-1);
                memmove(song.bars+i, song.bars+i+1, n-i-1);
                song.order_length--; ui.order = bound(i,0,n-2);
                chain_splice(i, -1);
            } else {
                int next=i+(ui.field==CHAIN_EARLIER?-1:1);
                if(next<0 || next>=n) return;
                int scene=song.order[i], bars=song.bars[i];
                song.order[i]=song.order[next];song.bars[i]=song.bars[next];
                song.order[next]=scene;song.bars[next]=bars;ui.order=next;
                chain_swap(i,next);
            }
            changed();
            return;
        }
        if (ui.page == PROJECT && ui.field >= PROJECT_SAVE_AS) {
            if (ui.field == PROJECT_EXPORT) {
                Project *snapshot = malloc(sizeof *snapshot);
                if (!snapshot) return;
                *snapshot = song;
                SDL_UnlockAudioDevice(device);
                notice(export_pack(snapshot) ? "Exported to exchange/" : "Export failed");
                free(snapshot);
                SDL_LockAudioDevice(device);
            } else {
                snprintf(ui.editname, sizeof ui.editname, "%s", song.name);
                ui.namechar = 0;
                ui.rename_kind = ui.field == PROJECT_SAVE_AS ? NAME_SAVE_AS : ui.field == PROJECT_TEMPLATE ? NAME_TEMPLATE : NAME_PROJECT;
                ui.modal = RENAME;
            }
            return;
        }
        if (ui.page == PROJECT && ui.field == PROJECT_RECORD) {
            SDL_UnlockAudioDevice(device);
            if (recording())
                notice(record_stop());
            else
                notice(record_start() ? "Recording stereo master" : "Cannot open recording");
            SDL_LockAudioDevice(device);
            return;
        }
        if (ui.page == PROJECT) {
            int op = ui.field;
            if (op == PROJECT_SAVE) {
                if (ui.loadedslot >= 0) {
                    ui.slot = ui.loadedslot;
                    execute(3);
                } else {
                    snprintf(ui.editname, sizeof ui.editname, "%s", song.name);
                    ui.namechar = 0;
                    ui.rename_kind = NAME_SAVE_AS;
                    ui.modal = RENAME;
                }
            } else if (op == PROJECT_OPEN || op == PROJECT_NEW) {
                stage_home();
                ui.homecat = op == PROJECT_NEW;
                if (ui.homecat) ui.homepos = 0;
            } else if (op == PROJECT_IMPORT) {
                open_files(BROWSE_PROJECT);
            }
        } else {
            Insert *chain = ui.master_bus ? song.master_ins : song.track[ui.track].ins;
            Insert tmp = chain[0];
            chain[0] = chain[1];
            chain[1] = tmp;
            changed();
        }
        return;
    }
    if (k == A && ui.page == INSTRUMENT) {
        Clip *c = clip();
        int r = bound(ui.row, 0, STEPS - 1);
        Step prior = c->steps[r];
        if (!prior.note)
            c->steps[r] = (Step){60, 96, 80, 100, 1, 0};
        preview(ui.track, ui.scene, r);
        c->steps[r] = prior;
        return;
    }
    if(v.value==&song.track[ui.track].mute && (k==A || k==LEFT || k==RIGHT)) {
        set_track_mute(ui.track,k==A ? !*v.value || song.track[ui.track].solo || project_solo_clip(&song,ui.track)>=0 : k==RIGHT);
        return;
    }
    if(v.value==&song.track[ui.track].solo && (k==A || k==LEFT || k==RIGHT)) {
        set_track_solo(ui.track,k==A ? !*v.value : k==RIGHT);
        return;
    }
    if (k == A && v.kind == BOOL) {
        *v.value ^= 1;
        changed();
        return;
    }
    if (k != LEFT && k != RIGHT)
        return;
    int d = k == LEFT ? -1 : 1;
    if(!strcmp(v.label,"Sample zone")) {ui.zone=bound(ui.zone+d,0,SAMPLE_ZONES-1);return;}
    if(!strcmp(v.label,"Velocity layer")) {ui.layer=bound(ui.layer+d,0,1);return;}
    if(!strcmp(v.label,"Record from")) {ui.capture_source=bound(ui.capture_source+d,0,TRACKS+SEND_COUNT);return;}
    if(!strcmp(v.label,"Slice marker")) {ui.slice_marker=bound(ui.slice_marker+d,0,v.hi);return;}
    if(!strcmp(v.label,"Marker offset")) {
        SampleEdit *e=&song.sample_edit[selected_patch()];
        int i=bound(ui.slice_marker,0,(2<<e->slices)-2);
        e->offset[i]=bound(e->offset[i]+d,-45,45);changed();return;
    }
    if (!strcmp(v.label,"Oscillator")) { ui.osc=bound(ui.osc+d,0,2); return; }
    if (!strcmp(v.label,"Drum voice")) { ui.drum=bound(ui.drum+d,0,8); return; }
    if (!strcmp(v.label, "Operator")) {
        ui.op = bound(ui.op + d, 0, 5);
        return;
    }
    if (v.kind == FILESEL) {
        Patch *p = &song.patch[selected_patch()];
        int id = bound(sample_file_index(p) + d, -1, nsamples - 1);
        if(id>=0) {
            SDL_UnlockAudioDevice(device);
            int ok=resolve_sample(samples[id].name)>=0;
            SDL_LockAudioDevice(device);
            if(!ok) {notice(samples[id].name);return;}
        }
        snprintf(p->sample, sizeof p->sample, "%s", id < 0 ? "" : samples[id].name);
        patch_samples();
        changed();
    } else if (v.value) {
        int next = bound(*v.value + d, v.lo, v.hi);
        if (next == *v.value) return;
        if(ui.page==CHAIN && ui.field==CHAIN_BARS) chain_resize(ui.order,next-*v.value);
        if(ui.page==CHAIN && ui.field==CHAIN_LENGTH && next<*v.value) chain_splice(next,-1);
        *v.value = next;
        ui.order = bound(ui.order, 0, song.order_length - 1);
        changed();
    }
}
void input(int k) {
    if(k==RESET_MIX_SWITCHES) {
        if(!ui.library_only && ui.modal==NONE && (ui.page==SESSION || ui.page==MIXER)) reset_mix_switches();
        return;
    }
    if(k==OPEN_SETTINGS) {
        if(ui.modal==APP_SETTINGS) settings_input(B);
        else if(ui.modal!=UPDATE_PROMPT && ui.modal!=UPDATE_TRANSFER && ui.modal!=EXIT_APP && ui.modal!=RENAME &&
                ui.modal!=RESAMPLE_TAKE && ui.modal!=SAMPLE_TAKE && ui.modal!=PADS) settings_open();
        return;
    }
    if(ui.modal==APP_SETTINGS){settings_input(k);return;}
    if(ui.modal==UPDATE_TRANSFER) {if(k==B || (k==A && transfer.phase>=TRANSFER_READY)) ui.modal=APP_SETTINGS;return;}
    if(ui.modal==UPDATE_PROMPT){
        if(k==A || k==B){ui.modal=APP_SETTINGS;if(k==A){SDL_UnlockAudioDevice(device);settings_accept();SDL_LockAudioDevice(device);}}
        return;
    }
    if(cue_loading() && ui.modal==PERFORM && (k==MENU || k>=QUICK_MIX)) return;
    if(k>=QUICK_MIX && k<=NEXT_TRACK) {
        if(ui.modal!=NONE && ui.modal!=PERFORM) return;
        if(k==QUICK_MIX) studio_shortcut(MIXER);
        else if(k==QUICK_SEND) {studio_shortcut(PROCESS);ui.rack=RACK_SLOTS;ui.panel=1;}
        else if(k==QUICK_ENGINE) studio_shortcut(INSTRUMENT);
        else if(k==QUICK_LIVE) {ui.modal=PERFORM;ui.fx_tab=ui.xy=0;}
        else if(ui.modal==NONE) {
            ui.track=bound(ui.track+(k==NEXT_TRACK?1:-1),0,TRACKS-1);ui.row=0;
            if(ui.page==INSTRUMENT) {ui.instrument_open=PICK_ENGINE;ui.engine_cursor=ui.preset=-1;ui.panel=0;}
        }
        return;
    }
    if (k==MENU && (ui.modal==ROLL || ui.modal==TRACKER)) {open_step_controls();return;}
    if (ui.modal==TRACKER) {
        if (k==START) transport();
        else if (k==SELECT) ui.rollnote=step_pitch(ui.row,tracker_next_voice());
        else if (k==L || k==R) ui.row=bound(ui.row+(k==R?1:-1),0,clip()->length?clip()->length-1:15);
        else pattern_input(k);
        return;
    }
    if (k == MENU && ui.modal == PERFORM) {
        ui.modal = NONE;
        switchpage(PROJECT);
        return;
    }
    if (ui.modal >= HOME) {
        stage_input(k);
        return;
    }
    if (ui.modal == PADS) {
        if (k == MENU) {
            finish_midi_take();
            ui.modal = NONE;
            ui.padrec = 0;
            return;
        }
        if (k == L || k == R) {
            if (pad_kit()) ui.kit_page = bound(ui.kit_page+(k==R?1:-1),0,kit_rows(pad_model())>9?2:1);
            else ui.octave = bound(ui.octave + (k == R ? 1 : -1), 0, 7);
            return;
        }
        if (k == START) {
            transport();
            return;
        }
        if (k == SELECT) {
            ui.padrec ^= 1;
            if (!ui.padrec) finish_midi_take();
            if (ui.padrec) {
                remember_edit();
                launch(ui.track, ui.scene);
            }
            return;
        }
        const int keys[] = {LEFT, DOWN, UP, RIGHT, B, A, Y, X};
        for (int i = 0; i < 8; i++)
            if (k == keys[i]) {
                ui.padlast = i;
                int row = play_pad(ui.track, ui.scene, pad_note(i), ui.padrec);
                if (row >= 0) {
                    ui.row = row;
                    changed();
                }
                return;
            }
        return;
    }
    if (ui.modal == CONFIRM) {
        if (k == A)
            execute(ui.confirm);
        else if (k == B)
            ui.modal = NONE;
        return;
    }
    if (ui.modal == HELP) {
        if(k==X) {settings_open();return;}
        if (k == B || k == SELECT || k == A)
            ui.modal = NONE;
        return;
    }
    if (ui.modal == CLIPMENU) {
        clipmenu(k);
        return;
    }
    if(k==R && ui.page==INSTRUMENT && ui.instrument_open==PICK_PRESET) {
        int engine=engine_order[engine_selection()];
        if(has_native_library(engine)) {studio_input(k);return;}
    }
    if(k==SELECT && ui.page==INSTRUMENT && ui.instrument_open==PICK_PRESET && !ui.user_bank) {studio_input(k);return;}
    if (k == SELECT) {
        ui.modal = HELP;
        return;
    }
    if(k==MENU && ui.page==INSTRUMENT && ui.instrument_open!=PICK_ENGINE) {
        studio_input(k);return;
    }
    if (k == MENU) {
        switchpage(PROJECT);
        return;
    }
    if (k == START) {
        transport();
        return;
    }
    if (k == L || k == R) {
        switchpage(ui.page + (k == L ? -1 : 1));
        return;
    }
    if (ui.page == MIXER || ui.page == MASTER || ui.page == PROCESS || ui.page == SENDS || ui.page == INSTRUMENT) {
        studio_input(k); return;
    }
    if (ui.page != SESSION) {
        inspector_action(k);
        return;
    }
    if (k == UP || k == DOWN)
        ui.scene = bound(ui.scene + (k == UP ? -1 : 1), 0, SCENES - 1);
    if (k == LEFT) {
        if (!ui.track)
            ui.scene_col = 1;
        else
            ui.track--;
    }
    if (k == RIGHT) {
        if (ui.scene_col)
            ui.scene_col = 0;
        else
            ui.track = bound(ui.track + 1, 0, TRACKS - 1);
    }
    if (k == A) {
        if (ui.scene_col)
            scene_launch(ui.scene);
        else if (!clip()->length)
            session_stop_clip();
        else
            launch(ui.track, ui.scene);
    }
    if (k == X) {
        ui.scene_col=0;
        open_roll();
    }
    if (k == B)
        stage_home();
    if (k == Y) {
        ui.scene_col = 0;
        ui.clipaction = 0;
        ui.modal = CLIPMENU;
    }
}
