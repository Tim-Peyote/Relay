#include "time_fx.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
Project rack0_song, rack1_song, *current_project = &rack0_song;
const char *const engines[] = {"Analog", "FM pair", "Wavetable", "Plucked string", "Kick",    "Snare",
                               "Hi-hat", "Sampler", "Yamaha DX7",  "Vector WT",      "Drum kit", "Granular", "SID Trio", "Ladder Mono", "Korg M1", "Juno-106", "Prophet-5", "OB-6", "Juno-60", "JX-8P", "JP-8000", "Jupiter-8", "D-50 LA", "TB-303", "Minimoog D", "Prism WT", "Alloy"};
const char *const fxnames[] = {"Bypass",    "Drive",  "Bit crusher", "Low-pass",
                               "High-pass", "Chorus", "Compressor",  "Tempo delay",
                               "Flanger",   "Phaser", "Tremolo", "Wavefolder", "Ring mod", "Noise gate", "Diffuser", "Parametric EQ", "Reverb", "Peak limiter", "Utility", "De-esser", "Pitch shift", "Curve shaper"};
const char *const delaynames[] = {"Mono", "Stereo", "Ping-pong", "Tape",    "Multi-tap",   "Reverse",
                                  "Dub",  "Dual",   "Ducked",    "Diffuse", "Grain cloud", "Shimmer"};
const char *track_name(const Project *p, int track) {
    static const char *const numbered[TRACKS] = {
        "Track 01", "Track 02", "Track 03", "Track 04", "Track 05", "Track 06",
        "Track 07", "Track 08", "Track 09", "Track 10", "Track 11", "Track 12"
    };
    return p->lane_name[track][0] ? p->lane_name[track] : numbered[track];
}
int overdub_note(Project *p, int track, int scene, int row, Step hit) {
    Clip *clip = &p->clip[scene][track];
    if (!hit.note || hit.note > 120 || row < 0 || row >= clip->length) return 0;
    Step *step = &clip->steps[row];
    if (!step->note) {
        *step = hit;
        return 1;
    }
    if (step->note == hit.note) return 0;
    uint8_t *chord = p->chord[scene][track][row];
    int empty = -1;
    for (int i = 0; i < 3; i++) {
        if (chord[i] == hit.note) return 0;
        if (empty < 0 && !chord[i]) empty = i;
    }
    if (empty < 0) return 0;
    chord[empty] = hit.note;
    p->chord_velocity[scene][track][row][empty] = hit.vel;
    p->lengths[scene][track][row][empty + 1] = 0;
    return 1;
}
int project_solo_clip(const Project *p,int track) {
    for(int scene=0;scene<SCENES;scene++)
        if((p->clip_state[scene][track]&2) && p->clip[scene][track].length) return scene;
    return -1;
}
int pattern_patch(const Project *p, int track, int scene, int step) {
    int patch = p->track[track].patch;
    if (p->track[track].free_mode && scene >= 0 && scene < SCENES) {
        const Clip *c = &p->clip[scene][track];
        patch = c->patch;
        if (step >= 0 && step < c->length && c->steps[step].patch)
            patch = c->steps[step].patch - 1;
    }
    return patch;
}
int track_accent(const Project *p, int track, int scene, int step) {
    if (p->track_color[track]) return p->track_color[track];
    return p->instrument_color[pattern_patch(p,track,scene,step)];
}
const char *const divisions[] = {"1/16", "1/8 trip", "1/8", "1/8 dot", "1/4", "1/4 dot", "1/2"};
const float beats[] = {.25f, 1.f / 3, .5f, .75f, 1, 1.5f, 2};
int bound(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
void blank(Project *p) {
    memset(p, 0, sizeof *p);
    sound_defaults(p);
    p->order_length = 4;
    for (int i = 0; i < 32; i++) {
        p->order[i] = i % SCENES;
        p->bars[i] = 1;
    }
    p->bpm = 112;
    p->quant = 2;
    p->master = 80;
    p->delaytype = PING;
    p->division = 3;
    p->feedback = 45;
    p->damping = 49;
    p->return_a = 53;
    p->room = 65;
    p->return_b = 41;
    const int types[] = {KICK, SNARE, HAT, ANALOG, WAVE, FM, PLUCK, ANALOG, FM, WAVE, HAT, SAMPLE};
    for (int i = 0; i < PATCHES; i++) {
        Patch *k = &p->patch[i];
        k->type = i < 12 ? types[i] : i % 8;
        k->tone = 34 + (i * 13) % 54;
        k->shape = 26 + (i * 17) % 60;
        k->decay = 30;
        k->sustain = 63;
        k->release = 21;
        k->cutoff = 82;
        k->resonance = 14;
        k->attack = (i == 4 ? 15 : 0);
    }
    for (int t = 0; t < TRACKS; t++) {
        Track *a = &p->track[t];
        a->patch = t;
        a->level = t == 2 ? 48 : t == 4 ? 55 : 72;
        a->pan = 50;
        a->aux[0] = t == 5 ? 33 : 0;
        a->aux[1] = t == 4 ? 24 : 0;
        for (int i = 0; i < 2; i++)
            a->ins[i] = (Insert){BYPASS, 40, 60};
        const int freq[] = {24, 48, 68, 84};
        for (int i = 0; i < 4; i++)
            a->eq[i] = (Band){freq[i], 18, 28};
        for (int s = 0; s < SCENES; s++)
            p->clip[s][t].patch = t;
    }
}
void demo(Project *p) {
    blank(p);
    strcpy(p->name, "Night Transit");
    p->track[5].free_mode = 1;
    const int root[] = {38, 38, 41, 36};
    for (int s = 0; s < 4; s++)
        for (int t = 0; t < 8; t++) {
            Clip *c = &p->clip[s][t];
            c->length = 16;
            if (t == 5)
                c->patch = s % 2 ? 9 : 5;
            for (int i = 0; i < 16; i++) {
                int n = 0;
                switch (t) {
                case 0:
                    if (i % 4 == 0 || (s == 3 && i == 14))
                        n = 36;
                    break;
                case 1:
                    if (i % 8 == 4)
                        n = 50;
                    break;
                case 2:
                    if (i % 2 == 0 || s == 3)
                        n = 77;
                    break;
                case 3:
                    if (i % 4 == 0 || i == 7 || i == 14)
                        n = root[s] + (i == 14 ? 7 : 0);
                    break;
                case 4:
                    if (i == 2 || i == 10)
                        n = root[s] + (i == 2 ? 19 : 15);
                    break;
                case 5:
                    if (i % 4 == 3)
                        n = root[s] + (int[]){24, 31, 27, 34}[i / 4];
                    break;
                case 6:
                    if (s >= 1 && i % 6 == 3)
                        n = root[s] + 12;
                    break;
                case 7:
                    if (s >= 2 && i % 4 == 1)
                        n = root[s] + 24;
                    break;
                }
                if (n)
                    c->steps[i] = (Step){n, (i % 4 ? 76 : 98), t == 4 ? 96 : 62, 100, 1, 0};
            }
        }
    p->rack[3][0].device = (Insert){DRIVE, 24, 27};
}
static int valid_time(TimeModel t) {return t.echo<ECHO_MODELS && t.space<SPACE_MODELS && t.predelay<=100 && t.echo_free<=1 && t.free_time<=100;}
static int valid_utility(Utility u) {return u.trim<=96 && u.width<=200 && u.polarity<=3;}
static int valid_creative(const CreativeFx *f) {
    if(f->frequency>100 || f->threshold>100 || f->range>48 || f->ess_release>100 || f->listen>1 ||
       f->pitch>48 || f->cents>100 || f->window>100 || f->key_hp>100 || f->key_listen>1 ||
       f->division>6 || f->depth>100 || f->target>=CURVE_TARGETS || f->trigger>1 || f->trigger_level>100) return 0;
    for(int i=0;i<8;i++) if(f->points[i]>100) return 0;
    return 1;
}
static int valid_peak(PeakSettings p) {return p.input<=96 && p.ceiling<=240 && p.release<=100;}
static int valid_dynamics(Dynamics d) {return valid_peak(d.limiter) && d.attack<=100 && d.makeup<=96 && d.key<=TRACKS;}
int valid(const Project *p) {
    for(int i=0;i<6;i++) if(p->pad_x[i]>100 || p->pad_y[i]>100) return 0;
    if(!valid_peak(p->output_limiter)) return 0;
    if(p->room_size>100 || p->room_damping>100) return 0;
    for(int b=0;b<SEND_COUNT;b++) if(p->return_width[b]>100 || p->return_predelay[b]>100) return 0;
    for(int t=0;t<=TRACKS;t++) for(int i=0;i<RACK_SLOTS;i++) {
        if(p->rack_model[t][i]>2) return 0;
        const FxSlot *s=&p->rack[t][i];
        if(!valid_time(p->rack_time[t][i]) || !valid_dynamics(p->rack_dynamics[t][i]) || !valid_utility(p->rack_utility[t][i]) || !valid_creative(&p->rack_creative[t][i]) || s->device.type>SHAPER_DEVICE || s->device.amount>100 || s->device.mix>100 ||
           s->tone>100 || s->character>100 || s->release>100) return 0;
        for(int b=0;b<4;b++) if(s->eq[b].freq>100 || s->eq[b].gain>36 || s->eq[b].q>100) return 0;
    }
    for (int i=0;i<2;i++)
        if (p->master_ins[i].type >= FXCOUNT || p->master_ins[i].amount > 100 || p->master_ins[i].mix > 100) return 0;
    for (int b=0;b<4;b++)
        if (p->master_eq[b].freq > 100 || p->master_eq[b].gain > 36 || p->master_eq[b].q > 100) return 0;
    for (int k=0;k<PATCHES;k++) {
        const VoiceMod *m=&p->modulation[k];
        if(m->rate>100 || m->shape>3 || m->cutoff>100 || m->amplitude>100 || m->velocity>100 ||
           !memchr(p->user_sound[k],0,sizeof p->user_sound[k])) return 0;
        const Articulation *a=&p->articulation[k];
        const DrumVoice *dr=&p->percussion[k];
        if(dr->model>last_drum_model(p->patch[k].type) || dr->tune>48 || dr->contour>100 || dr->color>100) return 0;
        if(p->output_trim[k]>96 || a->grain_pairs<1 || a->grain_pairs>3 ||
           a->grain_width>100 || a->pick_position>100 || a->impact>100 || a->wave_motion>100 || a->acid_wave>2 ||
           a->acid_accent>100 || a->loop_snap>1 || a->arp_rate>60 || a->arp_third>24 || a->arp_fifth>24) return 0;
        for(int osc=0;osc<3;osc++) if(a->sid_pulse[osc]>100) return 0;
        if(p->pwm_rate[k]>100 || p->pwm_depth[k]>100 || p->keytrack[k]>100) return 0;
        if(p->timbre[k].feedback>100 || p->timbre[k].fine>100 || p->timbre[k].decay>100 || p->timbre[k].sub>100 || p->timbre[k].bend>100) return 0;
        const OscBank *o = &p->bank[k];
        for (int j=0;j<3;j++) if (o->wave[j]>3 || o->level[j]>100 || o->tune[j]>48 || o->fine[j]>100) return 0;
        if (o->pulse>100 || o->sync>1 || o->ring>1 || o->contour>100) return 0;
        for (int h=0;h<9;h++) if (p->pad[k][h].tune>48 || p->pad[k][h].level>100 || p->pad[k][h].decay>100) return 0;
    }
    for (int j=0;j<SEND_COUNT;j++) {
        if (p->bus_model[j]>2 || !valid_time(p->bus_time[j]) || !valid_dynamics(p->bus_dynamics[j]) || !valid_utility(p->bus_utility[j]) || !valid_creative(&p->bus_creative[j]) || p->returns[j].type>SHAPER_DEVICE || (j>=2 && p->returns[j].type==FXCOUNT) || p->returns[j].amount>100 || p->returns[j].mix>100 || p->return_tone[j]>100 || p->return_character[j]>100 || p->return_release[j]>100) return 0;
        for(int t=0;t<TRACKS;t++) if(project_send_gain(p,t,j)>100) return 0;
        if(j<2) for(int t=0;t<=TRACKS;t++)
            if(p->fx_tone[t][j]>100 || p->fx_character[t][j]>100 || p->fx_release[t][j]>100) return 0;
    }
    if (!sounds_ok(p))
        return 0;
    if (!p->order_length || p->order_length > 32 || p->arrange > 1)
        return 0;
    for (int i = 0; i < 32; i++)
        if (p->order[i] >= SCENES || !p->bars[i] || p->bars[i] > 16)
            return 0;
    if (p->bpm < 40 || p->bpm > 240 || p->quant > 2 || p->swing > 65 || p->master > 100 ||
        p->delaytype >= DELAYS || p->division >= 7 || p->feedback > 92 || p->damping > 100 ||
        p->return_a > 100 || p->room > 100 || p->return_b > 100)
        return 0;
    for (int k = 0; k < PATCHES; k++) {
        const Patch *a = &p->patch[k];
        if (p->filter_mode[k] > 3 || p->mono[k] > 1 || p->kit[k] >= KIT_COUNT || p->instrument_color[k] >= TRACK_COLORS || a->type >= ENGINES || a->tone > 100 || a->shape > 100 || a->attack > 100 || a->decay > 100 ||
            a->sustain > 100 || a->release > 100 || a->cutoff > 100 || a->resonance > 100 ||
            a->sample_start > 99 || !memchr(a->sample, 0, sizeof a->sample))
            return 0;
    }
    for (int t = 0; t < TRACKS; t++) {
        const Track *a = &p->track[t];
        if (p->track_color[t] >= TRACK_COLORS || a->patch >= PATCHES || a->free_mode > 1 || a->mute > 1 || a->solo > 1 || a->level > 100 ||
            a->pan > 100 || a->aux[0] > 100 || a->aux[1] > 100)
            return 0;
        for (int i = 0; i < 2; i++)
            if (a->ins[i].type >= FXCOUNT || a->ins[i].amount > 100 || a->ins[i].mix > 100)
                return 0;
        for (int i = 0; i < 4; i++)
            if (a->eq[i].freq > 100 || a->eq[i].gain > 36 || a->eq[i].q > 100)
                return 0;
        for (int s = 0; s < SCENES; s++) {
            const Clip *c = &p->clip[s][t];
            if (p->clip_state[s][t]>3 || c->length > STEPS || c->patch >= PATCHES)
                return 0;
            for (int i = 0; i < STEPS; i++) {
                Step v = c->steps[i];
                for (int j=0;j<3;j++) if (p->chord_velocity[s][t][i][j]>127) return 0;
                if (p->timing[s][t][i] >= 24 || v.note > 120 || v.vel > 127 || v.gate > 100 || v.chance > 100 || v.repeat > 4 ||
                    v.patch > PATCHES)
                    return 0;
            }
        }
    }
    return 1;
}
void slot_path(char *p, int slot) {
    snprintf(p, 64, "projects/session-%02d.rly", slot + 1);
}
static uint32_t checksum(const void *p, size_t len) {
    const unsigned char *b = (const unsigned char *)p;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; i++)
        h = (h ^ b[i]) * 16777619u;
    return h;
}
int slot_exists(int slot) {
    char p[64];
    slot_path(p, slot);
    return access(p, F_OK) == 0;
}
/* Earlier files stored 64 steps per clip. The other fields are byte-packed
   and retain their relative order. Process only fields present in that version. */
/* Historical formats had four inserts per row. Versions through 017 also
   stored only the first 64 steps. Offsets below describe the in-memory rows. */
enum { ROW_CLIP, ROW_RACK, ROW_SEND };
typedef struct {size_t start,stride,stored,count;int kind;} StoredRows;
#define ROW(member, width, count, kind) {offsetof(Project,member),sizeof(((Project*)0)->member[0]),width,count,kind}
#define CLIPS(member, width) {offsetof(Project,member),sizeof(((Project*)0)->member[0][0]),width,SCENES*TRACKS,ROW_CLIP}
#define RACK(member) ROW(member,4*sizeof(((Project*)0)->member[0][0]),TRACKS+1,ROW_RACK)
#define SEND(member) {offsetof(Project,member),sizeof(((Project*)0)->member),4*sizeof(((Project*)0)->member[0]),1,ROW_SEND}
static const StoredRows stored_rows[]={
    CLIPS(clip,2+64*sizeof(Step)),CLIPS(chord,64*3),CLIPS(lengths,64*4),CLIPS(timing,64),
    SEND(returns),ROW(send_cd,2,TRACKS,ROW_SEND),SEND(return_tone),SEND(return_character),SEND(return_release),
    RACK(rack),SEND(return_width),SEND(return_predelay),
    RACK(rack_time),SEND(bus_time),RACK(rack_dynamics),SEND(bus_dynamics),RACK(rack_utility),SEND(bus_utility),
    RACK(rack_creative),SEND(bus_creative),CLIPS(chord_velocity,64*3),RACK(rack_model),SEND(bus_model)
};
static size_t stored_width(const StoredRows *r,int short_clips,int full_rack) {
    if(r->kind==ROW_CLIP) return short_clips?r->stored:r->stride;
    if(r->kind==ROW_RACK && full_rack) return r->stored*3;
    return r->stored;
}
static size_t compact_layout(Project *p,unsigned char *wire,size_t end,int encode,int short_clips,int full_rack) {
    unsigned char *data=(unsigned char*)p;
    size_t cursor=0,offset=0;
    for(size_t i=0;i<=sizeof stored_rows/sizeof *stored_rows;i++) {
        const StoredRows *r=i<sizeof stored_rows/sizeof *stored_rows?&stored_rows[i]:NULL;
        size_t stop=r && r->start<end?r->start:end;
        size_t n=stop-cursor;
        if(wire) {
            if(encode) memcpy(wire+offset,data+cursor,n);
            else memcpy(data+cursor,wire+offset,n);
        }
        offset+=n;cursor=stop;
        if(stop==end) break;
        size_t width=stored_width(r,short_clips,full_rack);
        for(size_t row=0;row<r->count;row++) {
            if(wire) {
                if(encode) memcpy(wire+offset,data+cursor,width);
                else memcpy(data+cursor,wire+offset,width);
            }
            offset+=width;cursor+=r->stride;
        }
    }
    return offset;
}
size_t legacy_layout(Project *p,unsigned char *wire,size_t end,int encode) {
    return compact_layout(p,wire,end,encode,1,0);
}
static int expanded_rack(const Project *p,const Project *defaults,int full_rack) {
    for(size_t i=0;i<sizeof stored_rows/sizeof *stored_rows;i++) {
        const StoredRows *r=&stored_rows[i];
        if(r->kind==ROW_CLIP) continue;
        size_t width=stored_width(r,0,full_rack);
        for(size_t row=0;row<r->count;row++) {
            size_t offset=r->start+row*r->stride+width;
            if(memcmp((const char*)p+offset,(const char*)defaults+offset,r->stride-width)) return 1;
        }
    }
    return 0;
}
int read_file(const char *name, Project *out) {
    FILE *f = fopen(name, "rb");
    if (!f)
        return 0;
    char tag[8];
    uint32_t hash;
    size_t size = 0;int legacy=1,compact=1,full_rack=0;
    if (fread(tag, 1, 8, f) == 8) {
        if (!memcmp(tag, "RELAY001", 8))
            size = offsetof(Project, sound);
        if (!memcmp(tag, "RELAY002", 8))
            size = offsetof(Project, sample_opts);
        if (!memcmp(tag, "RELAY003", 8))
            size = offsetof(Project, instrument_color);
        if (!memcmp(tag, "RELAY004", 8))
            size = offsetof(Project, mono);
        if (!memcmp(tag, "RELAY005", 8))
            size = offsetof(Project, master_ins);
        if (!memcmp(tag, "RELAY006", 8))
            size = offsetof(Project, timing);
        if (!memcmp(tag, "RELAY007", 8)) size = offsetof(Project, bank);
        if (!memcmp(tag, "RELAY008", 8)) size = offsetof(Project, preset_ref);
        if (!memcmp(tag, "RELAY009", 8)) size = offsetof(Project,timbre);
        if (!memcmp(tag, "RELAY010", 8)) size=offsetof(Project,modulation);
        if (!memcmp(tag, "RELAY011", 8)) size=offsetof(Project,rack_time);
        if (!memcmp(tag, "RELAY012", 8)) size=offsetof(Project,rack_dynamics);
        if (!memcmp(tag, "RELAY013", 8)) size=offsetof(Project,sample_edit);
        if (!memcmp(tag, "RELAY014", 8)) size=offsetof(Project,chord_velocity);
        if (!memcmp(tag, "RELAY015", 8)) size=offsetof(Project,play);
        if (!memcmp(tag, "RELAY016", 8)) size=offsetof(Project,expression);
        if (!memcmp(tag, "RELAY017", 8))
            size = offsetof(Project,output_trim);
        if (!memcmp(tag,"RELAY018",8)) {size=offsetof(Project,articulation);legacy=0;}
        if (!memcmp(tag,"RELAY019",8)) {size=offsetof(Project,factory_id_high);legacy=0;}
        if (!memcmp(tag,"RELAY020",8)) {size=offsetof(Project,percussion);legacy=0;}
        if (!memcmp(tag,"RELAY022",8)) {size=sizeof(Project);legacy=0;full_rack=1;}
        if (!memcmp(tag,"RELAY023",8)) {size=sizeof(Project);legacy=compact=0;}
        if (!memcmp(tag,"RELAY021",8)) {size=offsetof(Project,rack_model);legacy=0;}
    }
    Project *tmp = calloc(1, sizeof *tmp);
    if (tmp)
        sound_defaults(tmp);
    if(tmp && size<=offsetof(Project,sample_edit)) for(int k=0;k<PATCHES;k++) tmp->sample_edit[k].stereo=0;
    size_t disk_size=compact?compact_layout(NULL,NULL,size,0,legacy,full_rack):size;
    unsigned char *wire=compact && disk_size?malloc(disk_size):(unsigned char*)tmp;
    int ok=tmp && wire && disk_size && fread(&hash,4,1,f)==1 &&
           fread(wire,1,disk_size,f)==disk_size && fgetc(f)==EOF && checksum(wire,disk_size)==hash;
    if(ok && compact) compact_layout(tmp,wire,size,0,legacy,full_rack);
    if(wire!=(unsigned char*)tmp) free(wire);
    if(ok) ok=valid(tmp);
    fclose(f);
    if(ok && size<=offsetof(Project,play))
        for(int k=0;k<PATCHES;k++) if(tmp->patch[k].type==GRANULAR) tmp->sample_edit[k].stereo=0;
    if (ok && size <= offsetof(Project,preset_ref)) {
        for(int t=0;t<=TRACKS;t++) {
            const Insert *devices=t==TRACKS?tmp->master_ins:tmp->track[t].ins;
            const Band *bands=t==TRACKS?tmp->master_eq:tmp->track[t].eq;
            for(int i=0;i<2;i++) {
                FxSlot *slot=&tmp->rack[t][i];
                slot->device=devices[i];slot->tone=tmp->fx_tone[t][i];
                slot->character=tmp->fx_character[t][i];slot->release=tmp->fx_release[t][i];
            }
            FxSlot *equalizer=&tmp->rack[t][2];
            memcpy(equalizer->eq,bands,sizeof equalizer->eq);
            for(int b=0;b<4;b++) if(bands[b].gain!=18) equalizer->device.type=EQ_DEVICE;
        }
    }
    if(ok && size<=offsetof(Project,chord_velocity)) {
        for(int s=0;s<SCENES;s++) for(int t=0;t<TRACKS;t++) for(int r=0;r<STEPS;r++)
            for(int j=0;j<3;j++) if(tmp->chord[s][t][r][j])
                tmp->chord_velocity[s][t][r][j]=tmp->clip[s][t].steps[r].vel;
    }
    if(ok && legacy) {
        for(int i=0;i<PATCHES;i++) {
            int preset=patch_preset(tmp,i);
            if(preset>=0 && !(tmp->preset_ref[i]&128) && !tmp->user_sound[i][0] &&
               (!tmp->patch[i].sample[0] || !strncmp(tmp->patch[i].sample,"Factory/",8)))
                tmp->output_trim[i]=preset_trim(preset);
        }
    }
    if (ok)
        *out = *tmp;
    free(tmp);
    return ok;
}
int read_slot(int slot, Project *out) {
    char p[64];
    slot_path(p, slot);
    return read_file(p, out);
}
int write_file(const char *dest, const Project *p) {
    char temp[600];
    if (snprintf(temp, sizeof temp, "%s.tmp-XXXXXX", dest) >= (int)sizeof temp)
        return 0;
    int fd=mkstemp(temp);
    if(fd<0) return 0;
    FILE *f=fdopen(fd,"wb");
    if(!f) {close(fd);unlink(temp);return 0;}
    size_t size=offsetof(Project,factory_id_high);
    const char *tag="RELAY019";
    for(int k=0;k<PATCHES;k++) {
        if(drum_voice_changed(p->percussion[k])) {size=offsetof(Project,rack_model);tag="RELAY021";break;}
        if(p->factory_id_high[k]) {size=offsetof(Project,percussion);tag="RELAY020";}
    }
    Project *defaults=calloc(1,sizeof *defaults);
    if(!defaults) {fclose(f);unlink(temp);return 0;}
    sound_defaults(defaults);
    unsigned char *wire=(unsigned char*)defaults;
    int new_format=memcmp(p->rack_model,defaults->rack_model,sizeof p->rack_model) || memcmp(p->bus_model,defaults->bus_model,sizeof p->bus_model) || memchr(p->kit,USER_KIT,PATCHES) || expanded_rack(p,defaults,0);
    if(expanded_rack(p,defaults,1)) {size=sizeof *p;tag="RELAY023";wire=(unsigned char*)p;}
    else {
        if(new_format) {size=sizeof *p;tag="RELAY022";}
        size=compact_layout((Project*)p,wire,size,1,0,new_format);
    }
    uint32_t hash = checksum(wire,size);
    int ok = fwrite(tag, 1, 8, f) == 8 && fwrite(&hash, 4, 1, f) == 1 &&
             fwrite(wire, size, 1, f) == 1 && fflush(f) == 0 && fsync(fileno(f)) == 0;
    free(defaults);
    if (fclose(f))
        ok = 0;
    if (ok)
        ok = rename(temp, dest) == 0;
    if (!ok)
        unlink(temp);
    return ok;
}
int save_slot(int slot, const Project *p) {
    char dest[64];
    slot_path(dest, slot);
    mkdir("projects", 0755);
    int ok = write_file(dest, p);
    if (ok) {
        int dir = open("projects", O_RDONLY);
        if (dir >= 0) {
            fsync(dir);
            close(dir);
        }
    }
    return ok;
}
int last_slot(void) {
    int i = -1;
    FILE *f = fopen("projects/last-slot", "r");
    if (f) {
        if (fscanf(f, "%d", &i) != 1)
            i = -1;
        fclose(f);
    }
    return i >= 0 && i < 32 ? i : 0;
}
void remember_slot(int slot) {
    FILE *f = fopen("projects/last-slot.tmp", "w");
    if (!f)
        return;
    int ok = fprintf(f, "%d\n", slot) > 0 && fflush(f) == 0 && fsync(fileno(f)) == 0;
    if (fclose(f) == 0 && ok)
        rename("projects/last-slot.tmp", "projects/last-slot");
}
