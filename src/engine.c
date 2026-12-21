#include "relay.h"
#include "sample_filter.h"
#include "native_voice.h"
#include <math.h>
#include <string.h>
#define TABLE 2048
#define TAU 6.28318530718f
typedef struct {
    int kit,pad;
    float phase,body,sweep,fall,pitch_fall,frequency,metal_phase[6],metal_filter,output_filter;
} MachineVoice;

typedef struct {
    DrumVoice spec;
    int tone, burst_spacing, gate_frame;
    float base_inc, sweep, sweep_fall, transient, transient_fall, shell, shell_fall;
    float hp,lp,low,band,wire_low,phase[5],ramp;
} PercussionState;
typedef struct {
    int live, type, age, held, stage, plucklen, index, sample, program, uid, key, midi_sent,
        start_sample, end_sample, loop_sample, filter_ramp, unison, detune;
    float filter_mix[3], filter_delta[5], string_coeff, string_input, string_output;
    int timbre_ramp, mod_active, mod_wave;
    float mod_phase, mod_increment, mod_cutoff, mod_amp, mod_gain, mod_pole, target_gain, target_pole, velocity;
    float layer_rise[2],layer_fall[2],layer_attack[2],layer_decay[2];
    float layer_color[2],layer_step[2],layer_lfo_step,layer_detail[2],layer_cross,layer_blend,layer_filter,layer_filter_goal;
    LayerSettings layers;
    float fm_previous, fm_envelope, fm_fall, fm_feedback, fm_offset, sub_mix, wave_bend;
    float tone_step,shape_step,pwm_phase, pwm_inc, tracking, osc_phase[3], osc_inc[3], ladder[4], contour, contour_decay;
    float acid_sub_gain,acid_sub_ratio,acid_drive,acid_drive_mix;
    int acid_sub_wave;
    uint8_t native_panel[1024],native_tag[4];
    int native_key;float native_velocity;
    int model_chart,chart_wave[3],chart_mod_osc,chart_mod_filter,chart_eg_stage;
    float chart_noise,chart_mod_mix,chart_gain,chart_eg,chart_atk,chart_dec,chart_sustain,chart_mod;
    float trim_gain, trim_target, transient, transient_fall, shell_phase, body;
    int trim_setting, sample_tuning, sample_loop_controls, sample_gate_loop;
    float sample_side_gain, sample_side_target;
    NativeVoice native;
    MachineVoice machine;
    PercussionState percussion;
    DrumPad current_pad;
    int kit_origin,kit_tone,kit_shape;
    float sweep_depth, sweep_attack, sweep_decay, sweep_rise, sweep_tail;
    float kit_drive, kit_accent, kit_band, kit_side_band, kit_strike;
    float filter_rate;int filter_lo,filter_hi;SampleFilter playback_filter;
    float sample_base_rate, impact, fm_touch, fm_bandwidth, wave_motion, wave_target;
    float grain_gain[3], grain_width, grain_pitch[6], window_scale;
    int grain_position, grain_reverse;
    int grain_pairs, grain_render_pairs, grain_input_stereo;
    int arp_step;
    float arp_ratio[3], arp_clock, arp_speed, accent_env, accent_charge, accent_rise, accent_fall, acid_feedback_dc;
    uint64_t oscillator_frame;
    unsigned sid_noise[3];
    uint8_t noise_dac[3];
    const int16_t *drum;
    float output, steal_tail, grain_scan;
    double head, grain_read[6];
    int grain_size, grain_phase[6], external, key_up;
    const int16_t *wa[2], *wb[2];
    const float (*wave_table)[TABLE+1];
    int wt_band[2], wt_pitch_key[2];
    float wt_ratio[2], wt_hz[2], wtfrac[2], wavemorph, spread[4], ph[2][4], lfo, subphase;
    unsigned seed;
    float phase, mod, hz, increment, env, gain, attack, decay, sustain, release, tone, shape, freq, damp;
    float low, band, noise, last, rate;
    int loop_from,loop_to,loop_fade,one_shot,stereo_sample;
    float side_output,side_tail,side_low,side_band,side_last;
    float *wire;
    float bend, bend_target, bend_step, unbent_rate;
    float expression_gain, level_target, level_step, position_offset, position_target;
    int bend_raw, bend_ramp, level_ramp, dx_bend, key_pressure, string_seed;
    float string_period, string_goal, string_step;
    int string_ramp;
    float wt_envelope, wt_fall, pan_weight[4], stereo_width, width_target, glide_ratio, glide_step;
    int gliding, choke, beat_count, beat_index, beat_bounds[33], beat_left, beat_right;
    double beat_phase, beat_step;
} Voice;
typedef struct {
    int active, queued, stop_requested, pos, ratchets, when, spacing, length;
    int first_hit, hold[4];
    float clip_gain; int clip_blocked, midi_blocked;
    int solo_scene, solo_pos;
    Step hit;
    uint8_t prog, repeat_chord[3], repeat_velocity[3];
} Lane;
#ifndef DECK
#define DECK 0
#endif
static Voice voices[TRACKS][POLY];
#include "jp_echo.inc"
static float native_chorus[TRACKS*POLY][512];
typedef struct {int bend, pressure, wheel;} MidiExpression;
static MidiExpression expression[TRACKS];
void midi_expression(int track,int kind,int note,int value) {
    if(track<0 || track>=TRACKS) return;
    MidiExpression *m=&expression[track];
    if(kind==MIDI_BEND) m->bend=bound(value,-8192,8191);
    else if(kind==MIDI_PRESSURE) m->pressure=bound(value,0,127);
    else if(kind==MIDI_WHEEL) m->wheel=bound(value,0,127);
    else if(kind==MIDI_KEY_PRESSURE) {
        for(int i=0;i<POLY;i++) {
            Voice *v=&voices[track][i];
            if(v->live && v->key==note) v->key_pressure=bound(value,0,127);
        }
    }
}
/* Only string voices touch their delay lines. Keep other voices together in cache. */
static float string_lines[TRACKS][POLY][6144], pick_excitation[6144];
static Lane lane[TRACKS];
static Meter meter;
static Voice *scope_voice;
static float tempo_override;
float rack_tempo(void) {
    return tempo_override > 0 ? tempo_override : song.bpm;
}
void rack_set_tempo(float bpm) {
    tempo_override = bpm;
}
static unsigned seed = 379917;
static float waves[4][TABLE + 1], pitch[121], cutoff_freq[101];
/* Only the upper registers need reduced harmonic content. Each band retains
   the partials below the Nyquist margin for that voice's pitch and bend. */
/* Centered output of a twelve-bit, unterminated R/2R voice DAC.
   Solve the small resistor network at startup, outside the audio callback. */
static float sid_dac[4096];
static void init_sid_dac(void) {
    double weights[12], total=0;
    for(int bit=0;bit<12;bit++) {
        double diagonal[12], rhs[12]={0};
        for(int i=0;i<12;i++) diagonal[i]=(i==0 || i==11?1.:2.)+1./2.2;
        rhs[bit]=1./2.2;
        for(int i=1;i<12;i++) {
            double inv=1./diagonal[i-1];
            diagonal[i]-=inv;rhs[i]+=rhs[i-1]*inv;
        }
        weights[bit]=rhs[11]/diagonal[11];total+=weights[bit];
    }
    for(int word=0;word<4096;word++) {
        double level=0;
        for(int bit=0;bit<12;bit++) if(word&(1<<bit)) level+=weights[bit];
        sid_dac[word]=(float)(2*level/total-1);
    }
}
static float high_waves[7][4][TABLE+1];
static int zone_ids[PATCHES][SAMPLE_ZONES][2];
static int sample_ids[PATCHES], playing, orderpos, barsleft;
static uint64_t tick, rendered_frames;
static double musical_beat;
static double remaining, step_frames;
typedef struct { double start; uint8_t scene_plus_one, row, key_up; } HeldNote;
static HeldNote recording_notes[TRACKS][121];
static int held_notes, take_changed;
typedef struct { uint8_t keys[120], velocity[121], count, patch; } MonoKeys;
static MonoKeys mono_keys[TRACKS];
static void forget_key(MonoKeys *m,int n) {
    for(int i=0;i<m->count;i++) if(m->keys[i]==n) {
        memmove(m->keys+i,m->keys+i+1,m->count-i-1);m->count--;return;
    }
}
int take_midi_edits(void) {
    int changed=take_changed;
    take_changed=0;
    return changed;
}
static double step_position(void) {
    return tick && step_frames > 0 ? tick - fmax(0, remaining) / step_frames : 0;
}
static int stamp_key(int t,int n) {
    HeldNote *key=&recording_notes[t][n];
    if(!key->scene_plus_one) return 0;
    int scene=key->scene_plus_one-1,row=key->row;
    for(int j=0;j<4;j++) {
        int pitch=j?song.chord[scene][t][row][j-1]:song.clip[scene][t].steps[row].note;
        if(pitch==n) {
            int length=bound((int)lround(step_position()-key->start),1,STEPS);
            if(song.lengths[scene][t][row][j]==length) return 0;
            song.lengths[scene][t][row][j]=length;
            return 1;
        }
    }
    return 0;
}
static int finish_key(int t,int n) {
    if(!recording_notes[t][n].scene_plus_one) return 0;
    int changed=stamp_key(t,n);
    recording_notes[t][n].scene_plus_one=0;
    held_notes--;
    return changed;
}
void stamp_midi_take(void) {
    if(!held_notes) return;
    for(int t=0;t<TRACKS;t++) for(int n=1;n<=120;n++)
        if(recording_notes[t][n].scene_plus_one) take_changed|=stamp_key(t,n);
}
static int sounding_scene(int t) {
    return lane[t].solo_scene>=0 ? lane[t].solo_scene : lane[t].active;
}
static int sounding_row(int t) {
    return lane[t].solo_scene>=0 ? lane[t].solo_pos : lane[t].pos;
}
int record_midi_event(int t, int s, int n, int v) {
    if (t<0 || t>=TRACKS || n<1 || n>120) return 0;
    HeldNote *key=&recording_notes[t][n];
    if(!v && midi_damper[t] && key->scene_plus_one) {
        key->key_up=1;
        return 0;
    }
    int changed=finish_key(t,n);
    int row = sounding_row(t);
    if (!v || !playing || s<0 || s>=SCENES || sounding_scene(t)!=s || row<0 || row>=song.clip[s][t].length)
        return changed;
    int empty = !song.clip[s][t].steps[row].note;
    if (!overdub_note(&song,t,s,row,(Step){n,v,100,100,1,0})) return changed;
    double pos = step_position();
    if (empty) song.timing[s][t][row] = bound((int)lround((pos-(tick-1))*24),0,23);
    *key = (HeldNote){.start=pos,.scene_plus_one=s+1,.row=row};
    held_notes++;
    return 1;
}
void finish_midi_take(void) {
    if (!held_notes) return;
    for (int t=0;t<TRACKS;t++) for (int n=1;n<=120;n++)
            if (recording_notes[t][n].scene_plus_one) take_changed|=finish_key(t,n);
}
static uint32_t random32(unsigned *s) {
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}
static float bipolar(unsigned *s) {
    return (int32_t)random32(s) * (1.f / 2147483648.f);
}
static float osc(const float *table, float phase) {
    float p = phase * TABLE;
    int i = (int)p;
    float frac = p - i;
    i &= TABLE - 1;
    return table[i] + frac * (table[i + 1] - table[i]);
}
/* The UI reads the same immutable single-cycle tables as the oscillator. */
float preview_wave(float phase,float position) {
    float morph=position*2.999f;
    int i=(int)morph;
    float left=osc(waves[i],phase);
    return left+(osc(waves[i+1],phase)-left)*(morph-i);
}
static float sine(float phase) {
    return osc(waves[0], phase - floorf(phase));
}
static float blep(float p, float d) {
    if (p < d) {
        float t = p / d;
        return t + t - t * t - 1;
    }
    if (p > 1 - d) {
        float t = (p - 1) / d;
        return t * t + t + t + 1;
    }
    return 0;
}
void pin_rack_samples(uint8_t pinned[BANK]) {
    for(int p=0;p<PATCHES;p++) {
        int id=sample_ids[p];
        for(int z=0;z<SAMPLE_ZONES;z++) for(int l=0;l<2;l++) {
            int asset=zone_ids[p][z][l];
            if(asset>=0) pinned[asset]=1;
        }
        if((song.patch[p].type==SAMPLE || song.patch[p].type==GRANULAR) && id>=0) pinned[id]=1;
    }
    for(int t=0;t<TRACKS;t++) for(int j=0;j<POLY;j++) {
        const Voice *v=&voices[t][j];
        if(v->live && (v->type==SAMPLE || v->type==GRANULAR) && v->sample>=0) pinned[v->sample]=1;
    }
}
void patch_samples(void) {
    for(int p=0;p<PATCHES;p++) {
        for(int z=0;z<SAMPLE_ZONES;z++) for(int l=0;l<2;l++) {
            int asset=sample_by_name(song.play[p].zone[z].wav[l]);
            zone_ids[p][z][l]=asset>=0 && samples[asset].pcm?asset:-1;
        }
        int id=sample_by_name(song.patch[p].sample);
        sample_ids[p]=id>=0 && samples[id].pcm ? id : -1;
    }
}
void reset_transport(void) {
    memset(expression,0,sizeof expression);
    memset(recording_notes, 0, sizeof recording_notes);
    memset(mono_keys,0,sizeof mono_keys);
    held_notes = 0;
    take_changed = 0;
    for (int t = 0; t < TRACKS; t++)
        for (int j = 0; j < POLY; j++)
            if (voices[t][j].midi_sent)
                midi_emit(t, voices[t][j].key, 0);
    reset_patch_echo();
    memset(voices, 0, sizeof voices);
    memset(lane, 0, sizeof lane);
    memset(&meter, 0, sizeof meter);
    scope_voice=NULL;
    tempo_override = 0;
    tick = 0;musical_beat=0;rendered_frames=0;
    remaining = 0;
    playing = 0;
    orderpos = -1;
    barsleft = 0;
    for (int t = 0; t < TRACKS; t++) {
        lane[t].clip_gain=1;
        lane[t].solo_scene=lane[t].solo_pos=-1;
        lane[t].queued = -2;
        lane[t].active = song.clip[0][t].length ? 0 : -1;
        lane[t].pos = -1;
    }
    reset_mix();
    patch_samples();
    for (int k = 0; k < PATCHES; k++)
        if(table_engine(song.patch[k].type)) vector_prepare(DECK,k,&song.sound[k]);
}
/* LM-2 style companding gives small signals finer resolution than loud hits. */
static float linn_dac[4097];
void engine_init(void) {
    for(int i=0;i<=4096;i++) {
        float magnitude=i/4096.f;
        int code=(int)lroundf(127.f*log1pf(255.f*magnitude)/logf(256.f));
        linn_dac[i]=expm1f(code*logf(256.f)/127.f)/255.f;
    }
    init_sample_filter();
    dx_init();
    init_sid_dac();
    static const float partials[4][12]={
        {[1]=1},{[1]=.72f,[3]=.23f,[5]=.05f},{[1]=.44f,[2]=.30f,[4]=.16f,[7]=.10f},
        {[1]=.5f,[3]=.25f,[6]=.15f,[11]=.1f}
    };
    for(int i=0;i<=TABLE;i++) {
        float phase=TAU*i/TABLE, harmonics[12];
        for(int h=1;h<=11;h++) harmonics[h]=sinf(phase*h);
        for(int frame=0;frame<4;frame++) {
            float sum=0;
            for(int h=1;h<=11;h++) {
                sum+=partials[frame][h]*harmonics[h];
                if(h<=7) high_waves[h-1][frame][i]=sum;
            }
            waves[frame][i]=sum;
        }
    }
    for (int i = 0; i <= 100; i++)
        cutoff_freq[i] = 2 * sinf(3.141593f * 50 * powf(160.f, i * .01f) / SR);
    for (int n = 0; n <= 120; n++)
        pitch[n] = 440 * exp2f((n - 69) / 12.f);
    reset_transport();
}
int clock_running(void) { return playing; }
void clock_play(int on) {
    playing = on;
    if (on) return;
    finish_midi_take();
    memset(mono_keys,0,sizeof mono_keys);
    for (int t = 0; t < TRACKS; t++)
        for (int i = 0; i < POLY; i++) {
            Voice *v = &voices[t][i];
            v->held = v->one_shot = 0;
            if (v->midi_sent) {
                midi_emit(t, v->key, 0);
                v->midi_sent = 0;
            }
        }
}
void transport(void) {
    int start = !playing;
    clock_play(0);
    playing = start;
    remaining = 0;
    tick = 0;musical_beat=0;
    orderpos = -1;
    barsleft = 0;
    for (int t = 0; t < TRACKS; t++) {
        Lane *v = &lane[t];
        v->pos = -1;
        v->ratchets = 0;
        if (!playing && v->queued != -2) {
            v->active = v->queued;
            v->queued = -2;
            v->stop_requested = 0;
        }
    }
}
void launch(int t, int s) {
    lane[t].stop_requested = 0;
    lane[t].queued = song.clip[s][t].length ? s : -1;
    if (!playing)
        transport();
}
int stop_track_clip(int t) {
    for(int s=0;s<SCENES;s++) song.clip_state[s][t]&=~2;
    Lane *l = &lane[t];
    if (!playing) {
        l->active = l->pos = -1;
        l->queued = -2;
        l->ratchets = l->stop_requested = 0;
        return 0;
    }
    if (l->active < 0 && l->queued < 0 && !l->stop_requested)
        return 0;
    l->queued = -1;
    l->stop_requested = 1;
    return 1;
}
void chain_splice(int pos, int delta) {
    if (orderpos==pos && delta<0) barsleft=0;
    if (orderpos >= pos) orderpos += delta;
}
void chain_swap(int a,int b) {
    if(orderpos==a) orderpos=b;
    else if(orderpos==b) orderpos=a;
}
void chain_resize(int pos,int delta) {
    if(orderpos==pos) barsleft=bound(barsleft+delta,0,15);
}
void scene_launch(int s) {
    for (int t = 0; t < TRACKS; t++) {
        lane[t].stop_requested = 0;
        lane[t].queued = song.clip[s][t].length ? s : -1;
    }
    if (!playing)
        transport();
}
static void release_midi(Voice *v) {
    if (v->midi_sent) {
        midi_emit((v->uid / POLY) % TRACKS, v->key, 0);
        v->midi_sent = 0;
    }
}
// Coefficients of input, low and damped band for the four outputs of the same SVF.
static const float filter_mix[4][3] = {{0,1,0}, {0,0,1}, {1,-1,-1}, {1,0,-1}};
static void tune_string(Voice *v) {
    float damping=.12f+.55f*(1-v->tone);
    v->plucklen=bound((int)(v->string_period-.67f),2,6144);
    float fraction=fmaxf(0,v->string_period-v->plucklen-damping);
    v->string_coeff=(1-fraction)/(1+fraction);
}
/* Sampled once per render block. Audio-rate work is limited to active ramps. */
static int prepare_expression(Voice *v,int onset,int cutoff) {
    const ExpressionMap *map=&song.expression[v->program];
    const MidiExpression *m=&expression[v->uid/POLY%TRACKS];
    int raw=m->bend*map->bend_range;
    if(onset || raw!=v->bend_raw) {
        float semi=raw/(raw<0?8192.f:8191.f);
        v->bend_raw=raw;
        v->dx_bend=(int)lrintf(semi*(16777216.f/12.f));
        v->bend_target=raw?exp2f(semi/12):1;
        if(onset) v->bend=v->bend_target;
        else {v->bend_ramp=64;v->bend_step=(v->bend_target-v->bend)/64;}

    }
    int pressure=m->pressure>v->key_pressure?m->pressure:v->key_pressure;
    float shift[4]={0};
    if(pressure) shift[map->pressure_target]=pressure*(map->pressure_depth-50)*(1.f/(127*50));
    if(m->wheel) shift[map->wheel_target]+=m->wheel*(map->wheel_depth-50)*(1.f/(127*50));
    float level=fmaxf(0,fminf(2,1+shift[EXPR_LEVEL]));
    if(onset) v->expression_gain=level;
    else if(level!=v->level_target) {v->level_ramp=64;v->level_step=(level-v->expression_gain)/64;}
    v->level_target=level;
    v->position_target=shift[EXPR_POSITION];
    if(onset) v->position_offset=v->position_target;
    return bound(cutoff+(int)lrintf(100*shift[EXPR_FILTER]),0,100);
}
/* Search at most 64 frames on either side, outside the per-sample loop.
   Side energy matters when a stereo recording cancels in mono. */
static int loop_crossing(const Sample *sample,int target,int low,int high) {
    int best=target;float score=1e9f;
    if(target<low || target>high) return target;
    for(int i=bound(target-64,low,high);i<=bound(target+64,low,high);i++) {
        float mid=sample->pcm[i], prior=sample->pcm[i-1];
        float side=sample->side?sample->side[i]:0, side_prior=sample->side?sample->side[i-1]:0;
        if(((mid+side>=0)==(prior+side_prior>=0)) && ((mid-side>=0)==(prior-side_prior>=0))) continue;
        float cost=fmaxf(fabsf(mid+side),fabsf(mid-side))+.00015f*fabsf((float)(i-target));
        if(cost<score) {score=cost;best=i;}
    }
    return best;
}
static void update_sample_loop(Voice *v,const SampleEdit *e,int snap) {
    int span=v->end_sample-v->start_sample;
    int first=v->start_sample+(int)((int64_t)span*e->loop_in/100);
    int end=bound(v->start_sample+(int)((int64_t)span*e->loop_out/100),first+1,v->end_sample);
    if(snap && span>3) {
        first=loop_crossing(&samples[v->sample],first,v->start_sample+1,end-1);
        end=loop_crossing(&samples[v->sample],end,first+1,v->end_sample-1);
    }
    v->loop_from=first;v->loop_to=end;v->loop_fade=bound(e->fade*48,0,(end-first)/2);
}
#include "percussion.inc"
#include "machine_voice.inc"

static float analog_wave(float phase,float increment,float width,float blend) {
    float saw=2*phase-1-blep(phase,increment),offset=phase-width;
    if(offset<0) offset+=1;
    float pulse=(phase<width?1.f:-1.f)+blep(phase,increment)-blep(offset,increment)-(2*width-1);
    /* Both waves fall at phase zero so the fundamental survives the morph. */
    return saw+(-pulse-saw)*blend;
}
static void grain_transport(Voice *v,int id,int onset) {
    const Articulation *a=&song.articulation[id];
    int reverse=song.sample_opts[id].reverse;
    int total=samples[v->sample].count;
    int lo=bound((int)((int64_t)total*song.patch[id].sample_start/100),0,total-2);
    int hi=bound((int)((int64_t)total*song.sample_opts[id].end/100),lo+2,total);
    if(!onset && reverse!=v->grain_reverse) {
        v->rate=-v->rate;v->sample_base_rate=-v->sample_base_rate;v->unbent_rate=-v->unbent_rate;
    }
    if(onset || lo!=v->start_sample || hi!=v->end_sample || a->grain_position!=v->grain_position) {
        /* Seek the emitter only. Grains already in flight finish their windows. */
        int pos=reverse?100-a->grain_position:a->grain_position;
        v->head=lo+(hi-lo-1)*(.01*pos);
    }
    v->grain_position=a->grain_position;v->grain_reverse=reverse;
    v->start_sample=lo;v->end_sample=hi;v->loop_sample=song.sample_opts[id].loop;
    v->grain_scan=a->grain_freeze?0:song.sound[id].lfo_rate*(reverse?-.02f:.02f);
    v->window_scale=(float)TABLE/v->grain_size;
}
static void prepare_voice(Voice *v, int onset) {
    int id = v->program;
    const Patch *p = &song.patch[id];
    if(onset || v->trim_setting!=song.output_trim[id]) {
        v->trim_setting=song.output_trim[id];v->trim_target=exp2f((v->trim_setting-48)/12.0412f);
        if(onset) v->trim_gain=v->trim_target;
    }
    if(v->type==BASS303) {
        const uint8_t *d=song.sound[id].osc[0].native.data;
        v->acid_sub_gain=v->acid_drive_mix=0;
        if(!memcmp(d,"ACV2",4)) {
            v->acid_sub_wave=d[4];v->acid_sub_ratio=.25f*(1u<<bound(d[5],0,2));
            v->acid_sub_gain=exp2f((-70.f+.76f*d[6])/6.0206f);
            v->acid_drive=1.f+15*d[7]*d[7]*.0001f;
            v->acid_drive_mix=d[7]?d[8]*.01f:0;
        }
    }
    if(v->type>=PCM_KEYS && v->type<=D50 && v->type==p->type) {
        const WaveBank *bank=&song.sound[id].osc[0];
        if(onset || v->key!=v->native_key || v->velocity!=v->native_velocity ||
           memcmp(v->native_tag,bank->native.tag,sizeof v->native_tag) ||
           memcmp(v->native_panel,bank->native.data,sizeof v->native_panel)) {
            native_prepare(&v->native,&song,id,v->key,v->velocity,onset,v->seed);
            memcpy(v->native_panel,bank->native.data,sizeof v->native_panel);
            memcpy(v->native_tag,bank->native.tag,sizeof v->native_tag);
            v->native_key=v->key;v->native_velocity=v->velocity;
        }
        if(onset && v->native.chorus) {
            double cycles=(double)rendered_frames*(v->native.chorus==1?.47:.81)/SR;
            v->native.chorus_phase=(float)(cycles-floor(cycles));
        }
        if(onset && (v->type==JUNO || v->type==JUNO60 || v->type==JX8P || v->type==JP8000 || (v->type==PCM_KEYS && v->native.drum_pan))) v->stereo_sample=1;
        if(onset && (v->type==JUNO || v->type==JUNO60 || v->type==JX8P || v->type==JP8000)) memset(native_chorus[v->uid%(TRACKS*POLY)],0,sizeof native_chorus[0]);
    }
    int cutoff=prepare_expression(v,onset,p->cutoff);
    if(p->type==v->type && p->type!=KIT) {
        if(p->type>=KICK && p->type<=HAT) {
            v->impact=.02f*song.articulation[id].impact;
            if(onset || v->percussion.spec.model==song.percussion[id].model) {
                if(song.percussion[id].model) prepare_drum(v,song.percussion[id],p->tone,onset);
                else v->release=(v->type==KICK?.00018f:v->type==SNARE?.00030f:.00065f)/(.25f+p->tone*.02f);
            }
        } else {
            v->attack=1.f/(1+SR*.00014f*p->attack*p->attack);
            v->decay=1.f/(1+SR*(.008f+.00017f*p->decay*p->decay));
            v->sustain=p->sustain*.01f;
            float seconds=v->type>=PCM_KEYS && v->type<=D50?3.8f:v->type==DX?.12f+.00019f*p->release*p->release:.006f+.00023f*p->release*p->release;
            v->release=1.f/(1+SR*seconds);
            if(ladder_model(v->type)) v->contour_decay=1.f/(1+SR*(.018f+.00012f*p->decay*p->decay));
        }
    }
    if(!onset && p->type==DX && v->type==DX) dx_refresh(v->uid,song.sound[id].dx);
    if(!onset && p->type==v->type && (p->type==SAMPLE || p->type==GRANULAR)) {
        const SampleEdit *e=&song.sample_edit[id];
        if(v->type==SAMPLE) {
            v->sample_side_target=e->stereo && samples[v->sample].side;
            if(v->sample_gate_loop) {
                int snap=song.articulation[id].loop_snap;
                int controls=e->loop_in|(e->loop_out<<7)|(e->fade<<14)|(snap<<21);
                if(controls!=v->sample_loop_controls) {
                    update_sample_loop(v,e,snap);
                    v->sample_loop_controls=controls;
                }
                v->loop_sample=song.sample_opts[id].loop;
            }
        }
        int tuning=((int)e->tune-24)*100+(int)e->fine-50;
        if(tuning!=v->sample_tuning) {
            v->sample_tuning=tuning;
            v->unbent_rate=v->sample_base_rate*exp2f(tuning/1200.f);
            v->rate=v->unbent_rate*v->bend;
        }
    }
    if(!onset && p->type==v->type && p->type!=KIT) {
        float tone=p->tone*.01f, shape=p->shape*.01f;
        if(fabsf(tone-v->tone)>.00001f || fabsf(shape-v->shape)>.00001f) {
            v->timbre_ramp=64;v->tone_step=(tone-v->tone)/64;v->shape_step=(shape-v->shape)/64;
        }
    }
    if(!onset && v->kit_origin && p->type==KIT) {
        DrumPad pad=song.pad[id][kit_pad_index(v->key)],old=v->current_pad;
        if(old.tune!=pad.tune || v->kit_shape!=p->shape) {
            float ratio=exp2f(((int)pad.tune-old.tune)/12.f);
            v->increment*=ratio;v->hz*=ratio;v->unbent_rate*=ratio;
            if(v->type==KIT) v->unbent_rate*=exp2f(((int)p->shape-v->kit_shape)*.008f);
            v->rate=v->unbent_rate*v->bend;
        }
        if(pad.level!=old.level) v->gain=.42f*v->velocity*pad.level/80.f*(v->type==KIT?1.7f:1);
        if(pad.decay!=old.decay || v->kit_tone!=p->tone) {
            if(v->type==KIT) {
                float damping=1-.01f*p->tone,shorten=fmaxf(0,(50-(int)pad.decay)*.02f);
                v->release=.00022f*damping*damping*exp2f((50-(int)pad.decay)/18.f)+.001f*shorten*shorten;
            } else if(v->type==SAMPLE) v->release=1.f/(SR*(.035f+.0004f*pad.decay*pad.decay));
            else v->release*=exp2f(((int)old.decay-pad.decay)/18.f);
        }
        v->current_pad=pad;v->kit_tone=p->tone;v->kit_shape=p->shape;
    }
    if(v->type==PLUCK && p->type==PLUCK) {
        float period=fmaxf(2.67f,fminf(6144.67f,SR/(v->hz*v->bend_target)));
        if(onset) v->string_period=period;
        else if(period!=v->string_goal) {v->string_step=(period-v->string_period)/96;v->string_ramp=96;}
        v->string_goal=period;tune_string(v);
    }
    if(v->type==GRANULAR && !onset && p->type==GRANULAR) {
        int size=2*(240+(int)(p->tone*.01f*3900));
        if(size!=v->grain_size) {
            for(int j=0;j<2*v->grain_render_pairs;j++) v->grain_phase[j]=v->grain_phase[j]*size/v->grain_size;
            v->grain_size=size;
        }
        grain_transport(v,id,0);
        v->grain_input_stereo=song.sample_edit[id].stereo && samples[v->sample].side;
        v->grain_pairs=song.articulation[id].grain_pairs;
        for(int pair=v->grain_render_pairs;pair<v->grain_pairs;pair++) {
            for(int j=2*pair;j<2*pair+2;j++) {
                v->grain_phase[j]=(v->grain_phase[0]+size*(pair+(j%2)*3)/6)%size;
                v->grain_read[j]=v->head;v->grain_pitch[j]=1;
            }
        }
        if(v->grain_render_pairs<v->grain_pairs) v->grain_render_pairs=v->grain_pairs;
    }
    if(v->type==FM) {
        float ratio=1+(int)(p->tone*.07f)+song.timbre[id].fine*.01f;
        float carrier=v->hz*v->bend_target, mod_hz=ratio*carrier;
        float room=fmaxf(0,(SR*.46f-carrier)/mod_hz);
        v->fm_bandwidth=fminf(1,room/(1+6.f*p->shape*.01f));
        v->fm_touch=.24f+1.09f*v->velocity*v->velocity;
        v->fm_feedback=song.timbre[id].feedback*.0045f*v->fm_bandwidth*(.50f+.50f*v->velocity);
        v->fm_offset=song.timbre[id].fine*.01f;
        int decay=song.timbre[id].decay;
        v->fm_fall=decay?1.f/(1+SR*(.008f+.00018f*decay*decay)):0;
        if(onset) v->fm_envelope=1;
    } else if(v->type==ANALOG) {
        v->sub_mix=song.timbre[id].sub*.008f;
        v->width_target=song.play[id].width*.01f;
        v->osc_inc[1]=1.f+.000075f*song.sound[id].detune;
        if(onset) {
            v->stereo_width=v->width_target;
            v->osc_phase[1]=.5f+.45f*bipolar(&v->seed);
        }
        v->pwm_inc=(.05f+.0012f*song.pwm_rate[id]*song.pwm_rate[id])/SR;
    }
    else if(v->type==WAVE) {
        v->wave_bend=song.timbre[id].bend*.00145f;
        int limit=(int)(SR*.46f/(v->hz*v->bend_target*(1.f+TAU*v->wave_bend)));
        v->wave_table=limit>=11?waves:high_waves[bound(limit,1,7)-1];
    }
    if(p->type==ANALOG || p->type==VECTOR || p->type==WAVE) {
        const int depth=song.timbre[id].filter_env.depth;
        v->sweep_depth=depth*.064f*(.35f+.65f*v->velocity);
        if(depth) {
            float rise=song.timbre[id].filter_env.attack,fall=song.timbre[id].filter_env.decay;
            v->sweep_attack=1.f/(1+SR*(.00035f+.0001f*rise*rise));
            v->sweep_decay=1.f/(1+SR*(.009f+.00019f*fall*fall));
        }
        if(onset) {v->sweep_rise=0;v->sweep_tail=1;}
    } else if(p->type==CHIP) {
        float depth=song.timbre[id].pitch_env.depth*.01f,time=song.timbre[id].pitch_env.time;
        v->sweep_depth=7*depth*depth;
        v->sweep_decay=1.f/(1+SR*(.001f+.000025f*time*time));
        if(onset) v->sweep_tail=1;
    } else if(p->type==KIT) {
        v->kit_drive=song.timbre[id].drum_color.drive*.025f;
        v->kit_accent=song.timbre[id].drum_color.accent*.01f;
        if(onset) v->kit_strike=1;
    }
    const VoiceMod *m=&song.modulation[id];
    v->mod_active=m->cutoff || m->amplitude || (v->type==WAVE && song.articulation[id].wave_motion);
    v->mod_wave=m->shape;
    v->mod_increment=(.05f+.001995f*m->rate*m->rate)*16.f/SR;
    v->mod_cutoff=m->cutoff*.0095f;
    v->mod_amp=m->amplitude*.01f;
    if(onset || !v->mod_active) v->mod_gain=v->mod_pole=v->target_gain=v->target_pole=1.f;
    static const float direct[3]={1,0,0};
    const float *mix = filter_mix[song.filter_mode[id]];
    /* Its cutoff and resonance already drive the four-pole ladder in trio().
       Keep the post filter available for explicit modulation and other modes. */
    if(ladder_model(v->type) && !song.filter_mode[id] &&
       (song.articulation[id].acid_wave || !m->cutoff)) mix=direct;
    if(p->type==KIT && song.kit[id] && !song.filter_mode[id] && cutoff==100 && !p->resonance &&
       !m->cutoff && !m->velocity) mix=direct;
    /* The patch filter is an optional stage after a native voice or recording.
       Crossfade its last octave to dry when the panel is neutral. Filter
       modulation and resonance keep the filter engaged at full travel. */
    float open_mix[3];
    int source_filter=v->type==DX || v->type==SAMPLE || v->type==GRANULAR ||
        table_engine(v->type) || (v->type>=PCM_KEYS && v->type<=D50);
    int routed_filter=0;
    if(modern_engine(v->type) && song.sound[id].layers.tag==LAYER_TAG) {
        const LayerRoute *r=song.sound[id].routes;
        for(int j=0;j<2;j++) if(r[j].source && r[j].target==MOD_FILTER && r[j].amount!=49) routed_filter=1;
    }
    if(source_filter && !routed_filter && cutoff>86 && !song.filter_mode[id] && !p->resonance && !m->cutoff && !m->velocity) {
        float open=(cutoff-86)/14.f;
        open_mix[0]=open*open*(3-2*open);open_mix[1]=1-open_mix[0];open_mix[2]=0;
        mix=open_mix;
    }
    float freq = cutoff_freq[cutoff], damp = 1.5f - p->resonance * .012f;
    freq*=1.f-m->velocity*.0095f*(1.f-v->velocity);
    if (onset) {
        v->freq = freq; v->damp = damp;
        memcpy(v->filter_mix, mix, sizeof v->filter_mix);
    } else if (fabsf(freq - v->freq) > .00001f || fabsf(damp - v->damp) > .00001f ||
               fabsf(mix[0]-v->filter_mix[0]) + fabsf(mix[1]-v->filter_mix[1]) +
               fabsf(mix[2]-v->filter_mix[2]) > .00001f) {
        v->filter_delta[0] = (freq - v->freq) / 64;
        v->filter_delta[1] = (damp - v->damp) / 64;
        for (int i=0; i<3; i++) v->filter_delta[2+i] = (mix[i]-v->filter_mix[i]) / 64;
        v->filter_ramp = 64;
    }
    if (v->type==CHIP || ladder_model(v->type)) {
        const Articulation *art=&song.articulation[id];
        if(v->type==CHIP && art->arp_rate) {
            v->arp_ratio[0]=1;v->arp_ratio[1]=pitch[60+art->arp_third]/pitch[60];
            v->arp_ratio[2]=pitch[60+art->arp_fifth]/pitch[60];
        }
        v->arp_speed=art->arp_rate*(1.f/SR);
        v->pwm_inc=(.05f+.0012f*song.pwm_rate[id]*song.pwm_rate[id])/SR;
        if(art->acid_wave) {
            float res=p->resonance*.01f;
            v->accent_rise=1.f/(1+SR*(.0012f+.013f*res*res));
            v->accent_fall=1.f/(1+SR*(.032f+.145f*res+.000006f*p->decay*p->decay));
        }
        v->tracking=exp2f((v->key-60)*song.keytrack[id]/1200.f);
        const OscBank *o=&song.bank[id];
        for (int j=0;j<3;j++)
            v->osc_inc[j]=fminf(.45f,v->increment*exp2f(((int)o->tune[j]-24 + ((int)o->fine[j]-50)*.01f)/12));
        if(v->type==MINID) {
            const WaveBank *w=&song.sound[id].osc[0];
            v->model_chart=!memcmp(w->native.tag,"RBN1",4);
            if(v->model_chart) {
                const uint8_t *d=w->native.data;
                for(int j=0;j<3;j++) {
                    v->chart_wave[j]=d[4+j];
                    if(!d[1+j]) v->osc_inc[j]=.5f/SR*exp2f(((int)d[7+j]-70)/24.f);
                }
                float ta=.002f*expm1f(d[20]/26.f),td=.002f*expm1f(d[21]/26.f);
                v->attack=1.f/(1+SR*ta);v->decay=1-expf(-5.f/(1+SR*td));
                v->sustain=p->sustain*.01f;v->release=d[25]?v->decay:.004f;
                v->chart_atk=1.f/(1+SR*.002f*expm1f(d[17]/26.f));
                v->chart_dec=1-expf(-5.f/(1+SR*.002f*expm1f(d[18]/26.f)));
                v->chart_sustain=d[19]*.01f;v->chart_noise=d[13]*.006f;v->chart_gain=d[23]*.014f;
                v->chart_mod_mix=d[27]*.01f;v->chart_mod_osc=d[28];v->chart_mod_filter=d[29];
            }
        }
    }
    if(v->beat_count) v->beat_step=rack_tempo()*v->beat_count/(60.*SR*(1<<song.play[id].beat_length));
    if (table_engine(v->type)) {
        v->width_target=song.play[id].width*.01f;
        int decay=song.play[id].wt_decay;
        v->wt_fall=expf(-32.f/(SR*(.005f+.00025f*decay*decay)));
        if(onset) v->wt_envelope=1;
        if(onset) v->stereo_width=v->width_target;
        const Sound *s = &song.sound[id];
        const OscBank *bank=&song.bank[id];
        for(int o=0;o<2;o++) {
            int cents=((int)bank->tune[o]-24)*100+(int)bank->fine[o]-50;
            if(onset || cents!=v->wt_pitch_key[o]) {
                v->wt_pitch_key[o]=cents;v->wt_ratio[o]=exp2f(cents/1200.f);
            }
        }
        for(int o=0;o<2;o++) {
            float hz=v->hz*v->bend_target*v->wt_ratio[o]*(1+.0085f*s->warp)*(o?1.012f:1);
            if(modern_engine(v->type)) {
                LayerSettings m=s->layers.tag==LAYER_TAG?s->layers:LAYER_DEFAULT;
                if(v->type==PRISM && m.mode[o]==2) {
                    float mod_ratio=o?2.f:v->wt_ratio[1]/v->wt_ratio[0];
                    hz*=1+2*mod_ratio*(o?m.detail_b:s->warp)*.01f;
                }
            }
            if(onset || hz!=v->wt_hz[o]) {
                v->wt_hz[o]=hz;v->wt_band[o]=bound((int)ceilf(log2f(hz*127.f/(SR*.39f))),0,6);
            }
        }
        if(modern_engine(v->type)) {
            v->layers=s->layers.tag==LAYER_TAG?s->layers:LAYER_DEFAULT;
            v->layer_lfo_step=(.06f+.001f*s->lfo_rate*s->lfo_rate)*32/SR;
            for(int j=0;j<2;j++) {
                float a=v->layers.attack[j]*.01f,c=v->layers.decay[j]*.01f;
                v->layer_attack[j]=1-expf(-1.f/(SR*(.0006f+1.6f*a*a*a)));
                v->layer_decay[j]=expf(-1.f/(SR*(.009f+3.4f*c*c*c)));
                if(onset) {v->layer_rise[j]=0;v->layer_fall[j]=1;}
            }
        }
        if (v->unison == s->unison && v->detune == s->detune) return;
        v->unison = s->unison; v->detune = s->detune;
        for(int u=0;u<s->unison;u++)
            v->pan_weight[u]=s->unison>1?2.f*u/(s->unison-1)-1.f:0;
        for (int u = 0; u < s->unison; u++)
            v->spread[u] = exp2f((u - .5f * (s->unison - 1)) * s->detune * .00022f);
    }
}
static int key_zone(int prog,int note) {
    int best=-1, distance=128;
    for(int i=0;i<SAMPLE_ZONES;i++) {
        if(zone_ids[prog][i][0]<0 && zone_ids[prog][i][1]<0) continue;
        int delta=note-song.play[prog].zone[i].root;
        if(delta<0) delta=-delta;
        if(delta<distance) {best=i;distance=delta;}
    }
    return best;
}
int sampler_has_zones(int patch) {
    return song.play[patch].keymap && key_zone(patch,60)>=0;
}
static void glide_to(Voice *v,int note,int held,int vel) {
    float previous=v->gliding?v->hz*v->glide_ratio:v->hz;
    v->key=note;v->hz=pitch[note];v->increment=v->hz/SR;
    v->held=held;v->key_up=0;v->external=0;v->key_pressure=0;
    v->velocity=vel/127.f;
    if(song.articulation[v->program].acid_wave && vel>=104)
        v->accent_env=fminf(1.65f,v->accent_env+.98f);
    v->gliding=glide_ms(song.play[v->program].glide)*(SR/1000);
    v->glide_ratio=v->gliding?previous/v->hz:1;
    if(v->gliding) v->glide_step=expf(-logf(v->glide_ratio)/v->gliding);
    prepare_voice(v,0);
}
static Voice *note_on(int t, int prog, Step step, int held) {
    if (!step.note)
        return NULL;
    Patch *p = &song.patch[prog];
    const SampleEdit *edit=&song.sample_edit[prog];
    const PlaySettings *play=&song.play[prog];
    int zone=-1,asset=-1;
    if(p->type==KIT) {
        int pad=kit_pad_index(step.note);
        if(drumnotes[pad]==step.note) zone=pad;
    } else if(p->type==SAMPLE && play->keymap) zone=key_zone(prog,step.note);
    if(zone>=0) {
        int layer=step.vel>=play->zone[zone].split;
        asset=zone_ids[prog][zone][layer];
        if(asset<0) asset=zone_ids[prog][zone][1-layer];
    }
    int mapped=asset>=0;
    if(p->type==KIT && song.kit[prog]==USER_KIT && !mapped) return NULL;
    int slice=step.note-song.sample_opts[prog].root;
    if(p->type==SAMPLE && !mapped && edit->mode==SAMPLE_SLICES && (slice<0 || slice>=(2<<edit->slices))) return NULL;
    Voice *v = &voices[t][0];
    for (int i = 0; i < POLY; i++) {
        Voice *c = &voices[t][i];
        if (!c->live) {
            v = c;
            break;
        }
        if (c->age > v->age)
            v = c;
    }
    int acid=ladder_model(p->type) && song.articulation[prog].acid_wave;
    if ((song.mono[prog] || acid) && p->type != KIT && !(p->type >= KICK && p->type <= HAT)) {
        for (int i = 0; i < POLY; i++) {
            Voice *prior = &voices[t][i];
            if (prior->live && prior->program == prog) {
                release_midi(prior);
                if (prior != v && v->live && v->program == prog) v->live = 0;
                v = prior;
            }
        }
    }
    if(ladder_model(p->type) && (song.mono[prog] || acid) && play->legato && v->live && v->program==prog &&
       ladder_model(v->type) && v->stage!=2 && (v->held || !v->external)) {
        glide_to(v,step.note,held,step.vel);
        if(song.midi_out && !lane[t].midi_blocked && DECK==deck_id()) {midi_emit(t,step.note,step.vel);v->midi_sent=1;}
        return v;
    }
    if(p->type==HAT && song.percussion[prog].model==2) {
        /* A pedal closes the cymbals on this lane, including free-mode steps
           using a different patch. Ride bells and shakers ring independently. */
        for(int i=0;i<POLY;i++) {
            Voice *hat=&voices[t][i];
            if(hat->live && hat->type==HAT && hat->percussion.spec.model==1)
                hat->release=fmaxf(hat->release,.008f);
        }
    }
    if(p->type==KIT && zone>=0 && play->zone[zone].choke) {
        for(int i=0;i<POLY;i++) {
            Voice *other=&voices[t][i];
            if(other->live && other->program==prog && other->choke==play->zone[zone].choke) {
                other->held=other->one_shot=0;other->stage=2;other->release=.016f;
            }
        }
    }
    if (p->type == KIT && step.note == 42)
        for (int i = 0; i < POLY; i++) {
            Voice *hat = &voices[t][i];
            if (hat->live && hat->program == prog && hat->key == 46) {
                hat->held = hat->one_shot = 0; hat->release = .016f;
            }
        }
    if(v==scope_voice) scope_voice=NULL;
    float starting_phase[3]={0,.13f,.37f};
    if(ladder_model(p->type) && ladder_model(v->type) && v->program==prog) {
        /* Advance a silent oscillator bank only when this voice plays again. */
        double idle=(double)(rendered_frames-v->oscillator_frame);
        for(int osc=0;osc<3;osc++) {
            double phase=v->osc_phase[osc]+idle*fminf(.45f,v->osc_inc[osc]*v->bend);
            starting_phase[osc]=(float)(phase-floor(phase));
        }
    }
    float reservoir=0,accent_tail=0;
    if(acid && ladder_model(v->type) && v->program==prog && v->accent_fall>0) {
        double idle=(double)(rendered_frames-v->oscillator_frame);
        float recovery=expf(-idle*v->accent_fall);
        reservoir=v->accent_charge*recovery;accent_tail=v->accent_env*recovery;
    }
    float tail = v->live ? v->output : 0;
    float side_tail=v->live?v->side_output:0;
    release_midi(v);
    memset(v, 0, sizeof *v);
    if (p->type == PLUCK) v->wire = string_lines[t][v - voices[t]];
    v->steal_tail = tail;v->side_tail=side_tail;
    v->live = 1;
    v->type = p->type;
    v->held = held;
    v->seed = random32(&seed) | 1;
    v->velocity=step.vel/127.f;
    /* These programs already map strike velocity in their operators,
       amplifier or individual partials. A second linear VCA flattened
       soft attacks and defeated zero and inverse velocity sensitivity. */
    int native_velocity=p->type==DX || p->type==PCM_KEYS || p->type==D50 ||
                        p->type==OB_SIX || p->type==PROPHET || p->type==JX8P;
    v->gain=.42f*(native_velocity?100.f/127.f:v->velocity);
    v->hz = pitch[step.note];
    v->increment = v->hz / SR;
    v->tone = p->tone * .01f;
    v->shape = p->shape * .01f;
    v->sustain = p->sustain * .01f;
    v->impact=1;
    v->program = prog;
    if (v->type==CHIP || ladder_model(v->type)) {
        for(int j=0;j<3;j++) {v->sid_noise[j]=0x7ffff8;v->noise_dac[j]=252;} v->contour=1;
        memcpy(v->osc_phase,starting_phase,sizeof starting_phase);
        if(ladder_model(p->type)) {
            v->contour=acid?1:.38f+.62f*v->velocity;
            v->accent_env=fminf(1.65f,accent_tail+(acid && step.vel>=104));
            v->accent_charge=reservoir;
        }
    }
    v->key = step.note;
    v->uid = DECK * TRACKS * POLY + t * POLY + (int)(v - voices[t]);
    prepare_voice(v, 1);
    if (song.midi_out && !lane[t].midi_blocked && DECK == deck_id()) {
        midi_emit(t, step.note, step.vel);
        v->midi_sent = 1;
    }
    if (v->type == DX) {
        dx_trigger(v->uid, song.sound[prog].dx, step.note, step.vel,rendered_frames);
    }
    if (table_engine(v->type)) {
        for (int u = 0; u < 4; u++) {
            /* Keep the centre pair locked. The outer voices enter at
               independent phases so successive chords do not share a comb. */
            v->ph[0][u]=u?.5f+.5f*bipolar(&v->seed):0;
            v->ph[1][u]=u?.5f+.5f*bipolar(&v->seed):0;
        }
    }
    if(p->type==KIT && zone>=0) v->choke=play->zone[zone].choke;
    if(v->type==KIT && mapped) {
        v->type=SAMPLE;v->tone=1;v->shape=0;v->env=v->sustain=1;v->stage=1;
    } else if (v->type == KIT && song.kit[prog]) {
        int pad=kit_pad_index(step.note);
        if(song.timbre[prog].drum_color.machine && step.note==drumnotes[pad])
            start_machine(&v->machine,song.kit[prog],pad,song.pad[prog][pad].decay,v->velocity);
        v->drum=kit_voice(song.kit[prog],step.note,step.vel,song.pad[prog][pad].decay,&v->end_sample);
        v->gain*=1.7f;
        v->rate=exp2f((v->shape-.5f)*.8f);
        v->env=1;v->stage=2;
        float damp=1-v->tone;
        v->release=.00022f*damp*damp;
    } else if (v->type == KIT) {
        int n = step.note;
        if (n == 36 || n == 41 || n == 45) {
            v->type = KICK;
            v->tone = (n == 36 ? .65f : .23f);
            v->shape = .75f;
        } else if (n == 38 || n == 39 || n == 37) {
            v->type = SNARE;
            v->tone = n == 37 ? .08f : n == 39 ? .82f : .48f;
            v->shape = n == 37 ? .15f : .78f;
        } else {
            v->type = HAT;
            v->tone = n == 46 ? .97f : .1f;
            v->shape = n == 49 ? .95f : .48f;
        }
        v->tone = fmaxf(.01f, fminf(1.f, v->tone * (.5f + p->tone * .01f)));
        v->shape = fmaxf(0.f, fminf(1.f, v->shape + (p->shape * .01f - .5f) * .45f));
    }
    if (v->type == PLUCK) {
        v->string_seed=v->plucklen;v->index=v->plucklen%6144;
        for(int i=0;i<v->plucklen;i++) v->wire[i]=bipolar(&v->seed);
        int position=song.articulation[prog].pick_position;
        if(position) {
            /* The distance between the two excitations determines the missing
               harmonics, as it does along a plucked string. */
            int offset=bound((v->plucklen*position+100)/200,1,v->plucklen-1);
            memcpy(pick_excitation,v->wire,v->plucklen*sizeof(float));
            for(int i=0;i<v->plucklen;i++) {
                int prev=i-offset;if(prev<0) prev+=v->plucklen;
                v->wire[i]=.74f*(pick_excitation[i]-pick_excitation[prev]);
            }
        }
    }
    if (v->type == SAMPLE || v->type == GRANULAR) {
        v->sample = mapped?asset:sample_ids[prog];
        if (v->sample < 0) {
            release_midi(v);
            v->live = 0;
            return NULL;
        }
        int total = samples[v->sample].count;
        v->start_sample = bound(total * (p->sample_start * .01f), 0, total - 2);
        v->end_sample = bound(total * (song.sample_opts[prog].end * .01f), v->start_sample + 2, total);
        v->loop_sample = song.sample_opts[prog].loop;
        int reverse = song.sample_opts[prog].reverse;
        v->head = reverse ? v->end_sample - 1 : v->start_sample;
        v->rate = v->hz / pitch[song.sample_opts[prog].root] * (reverse ? -1 : 1);
        v->stereo_sample=edit->stereo && samples[v->sample].side;
        if(p->type==KIT && mapped) {
            v->start_sample=0;v->end_sample=total;v->head=0;v->rate=1;
            v->loop_sample=0;v->one_shot=1;v->stereo_sample=samples[asset].side!=NULL;
        } else if(v->type==SAMPLE) {
            if(mapped) v->rate=v->hz/pitch[play->zone[zone].root]*(reverse?-1:1);
            int span=v->end_sample-v->start_sample;
            v->one_shot=!mapped && (edit->mode==SAMPLE_SHOT || edit->mode==SAMPLE_SLICES);
            if(!mapped && edit->mode==SAMPLE_SLICES) {
                int base=v->start_sample;
                v->start_sample=base+slice_boundary(edit,span,slice);
                v->end_sample=base+slice_boundary(edit,span,slice+1);
                if(v->end_sample<=v->start_sample) {release_midi(v);v->live=0;return NULL;}
                v->rate=reverse?-1:1;
            }
            if(v->one_shot) v->loop_sample=0;

            v->head=reverse?v->end_sample-1:v->start_sample;
            span=v->end_sample-v->start_sample;
            v->sample_gate_loop=mapped || edit->mode==SAMPLE_GATE;
            int snap=song.articulation[prog].loop_snap;
            v->sample_loop_controls=edit->loop_in|(edit->loop_out<<7)|(edit->fade<<14)|(snap<<21);
            update_sample_loop(v,edit,snap);
            if(!mapped && edit->mode==SAMPLE_BEATS) {
                v->beat_count=2<<edit->slices;
                for(int i=0;i<=v->beat_count;i++) v->beat_bounds[i]=v->start_sample+slice_boundary(edit,span,i);
                v->beat_index=-1;
                v->beat_step=rack_tempo()*v->beat_count/(60.*SR*(1<<play->beat_length));
            }
        }
        v->sample_side_target=v->sample_side_gain=v->stereo_sample;
        if(p->type!=KIT) {
            v->sample_base_rate=v->rate;
            v->sample_tuning=((int)edit->tune-24)*100+(int)edit->fine-50;
            v->rate*=exp2f(v->sample_tuning/1200.f);
        }
        if (v->type == GRANULAR) {
            v->grain_size = 2 * (240 + (int)(v->tone * 3900));
            v->grain_pairs=v->grain_render_pairs=song.articulation[prog].grain_pairs;
            v->grain_input_stereo=v->stereo_sample;
            v->grain_width=song.articulation[prog].grain_width*.01f;
            grain_transport(v,prog,1);
            for(int j=0;j<2*v->grain_pairs;j++) {
                v->grain_phase[j]=v->grain_size*(j/2+(j%2)*3)/6;
                v->grain_read[j]=v->head;
                v->grain_gain[j/2]=1;v->grain_pitch[j]=1;
            }
        }
    }
    if (v->type >= KICK && v->type <= HAT) {
        v->transient=v->velocity;
        v->transient_fall=expf(-1.f/(SR*(v->type==KICK?.0035f:v->type==SNARE?.038f:.012f)));
        v->env = 1;
        v->stage = 2;
        v->held = 0;
        if(!v->percussion.spec.model) v->release = (v->type == KICK    ? .00018f
                      : v->type == SNARE ? .00030f
                                         : .00065f) /
                     (0.25f + v->tone * 2);
        if (v->type == KICK)
            v->hz = 38 + step.note * .42f;
    }
    if (p->type==KIT) {
        v->kit_origin=1;
        int h=kit_pad_index(step.note);
        DrumPad pad=song.pad[prog][h];
        v->current_pad=pad;v->kit_tone=p->tone;v->kit_shape=p->shape;
        float ratio=exp2f(((int)pad.tune-24)/12.f);
        v->gain *= pad.level/80.f; v->hz*=ratio; v->increment*=ratio; v->rate*=ratio;
        v->release *= exp2f((50-(int)pad.decay)/18.f);
        if(v->type==SAMPLE && mapped) {
            v->stage=2;
            float seconds=.035f+.0004f*pad.decay*pad.decay;
            v->release=1.f/(seconds*SR);
        }
        if(v->type==KIT && pad.decay<50) {
            float damp=(50-(int)pad.decay)*.02f;
            v->release+=.001f*damp*damp;
        }
    }
    v->unbent_rate=v->rate;v->rate*=v->bend;
    return v;
}
static int noise_edges(float from,float to) {
    /* Rising edges of accumulator bit 19 in a 24-bit oscillator cycle. */
    return (int)(16*to+.5f)-(int)(16*from+.5f);
}
static void advance_sid_noise(Voice *v,int osc,int edges) {
    if (!edges) return;
    unsigned state=v->sid_noise[osc];
    do {
        state=((state<<1)|(((state>>22)^(state>>17))&1))&0x7fffff;
    } while(--edges);
    v->sid_noise[osc]=state;
    static const uint8_t tap[]={0,2,5,9,11,14,18,20};
    unsigned dac=0;
    for(int bit=0;bit<8;bit++) dac|=((state>>tap[bit])&1u)<<bit;
    v->noise_dac[osc]=dac;
}
static float trio(Voice *v) {
    const OscBank *o=&song.bank[v->program];
    const Articulation *art=&song.articulation[v->program];
    float mix=0, pwm=0;
    if(song.pwm_depth[v->program]) {
        pwm=.0045f*song.pwm_depth[v->program]*sine(v->pwm_phase);
        v->pwm_phase+=v->pwm_inc; if(v->pwm_phase>=1) v->pwm_phase-=1;
    }
    float pitch_ratio=v->bend;
    if(v->gliding) {
        pitch_ratio*=v->glide_ratio;
        v->glide_ratio*=v->glide_step;v->gliding--;
    }
    const int sid=v->type==CHIP;
    int acid=!sid && art->acid_wave;
    if(sid && v->sweep_depth>0) {
        pitch_ratio*=1+v->sweep_depth*v->sweep_tail;
        v->sweep_tail-=v->sweep_tail*v->sweep_decay;
    }
    if(sid && v->arp_speed>0) {
        pitch_ratio*=v->arp_ratio[v->arp_step];
        v->arp_clock+=v->arp_speed;
        if(v->arp_clock>=1) {v->arp_clock-=1;v->arp_step=(v->arp_step+1)%3;}
    }
    float before_reset=-1;
    if(sid && o->sync) {
        float master=v->osc_phase[2], inc=fminf(.45f,v->osc_inc[2]*pitch_ratio);
        if(master<.5f && master+inc>=.5f)
            before_reset=(.5f-master)/inc;
    }
    /* Ring sources and carriers must observe the same instant. */
    int source_low[3]={v->osc_phase[2]<.5f,v->osc_phase[0]<.5f,v->osc_phase[1]<.5f};
    for(int j=0;j<(acid?1:3);j++) {
        float phase=v->osc_phase[j], inc=fminf(.45f,v->osc_inc[j]*pitch_ratio), y;
        if(v->model_chart) {
            int wave=v->chart_wave[j];
            if(j<2 && v->chart_mod_osc) inc=fminf(.45f,inc*(1+v->chart_mod*.13f));
            float tri=1-4*fabsf(phase-.5f),saw=2*phase-1-blep(phase,inc);
            if(wave==0) y=tri;
            else if(wave==1) y=.55f*tri+.45f*saw;
            else if(wave<=3) y=wave==2?saw:-saw;
            else {
                float width=wave==4?.5f:wave==5?.33f:.16f,edge=phase-width;if(edge<0) edge++;
                y=(phase<width?1.f:-1.f)+blep(phase,inc)-blep(edge,inc)-(2*width-1);
            }
            if(j==2) v->chart_mod=y*(1-v->chart_mod_mix)+bipolar(&v->seed)*v->chart_mod_mix;
        } else switch(acid?art->acid_wave:o->wave[j]) {
        case 0:
            y=1-4*fabsf(phase-.5f);
            if(sid && o->ring && source_low[j]) y=-y;
            break;
        case 1: y=2*phase-1-blep(phase,inc); break;
        case 2: {
            int width=sid && art->sid_pulse[j]?art->sid_pulse[j]:o->pulse;
            /* The comparator threshold changes the bass-register pulse width.
               Follow instantaneous pitch through a slide. */
            float pulse=acid?.45f+.29f/(1+inc*(SR/115.f)):fminf(.98f,fmaxf(.02f,trio_pulse_width(width)+pwm));
            float edge=phase-pulse; if(edge<0) edge++;
            y=(phase<pulse?1.f:-1.f)+blep(phase,inc)-blep(edge,inc);
            if(sid || acid) y-=2*pulse-1;
            break;
        }
        default:
            y=sid ? v->noise_dac[j]/127.5f-1 : bipolar(&v->seed);
        }
        /* A pulse already spans both DAC rails; retain its fractional edge
           and DC correction. Other waveforms traverse the DAC code ladder. */
        if(sid && o->wave[j]!=2)
            y=sid_dac[bound((int)((y+1.f)*2047.5f+.5f),0,4095)];
        mix+=acid?y*.75f:y*(o->level[j]*.005f);
        float next=phase+inc;
        if(sid) {
            int edges;
            if(j==0 && before_reset>=0) {
                next=inc*(1-before_reset);
                edges=noise_edges(phase,phase+inc*before_reset)+noise_edges(0,next);
            } else edges=noise_edges(phase,next);
            advance_sid_noise(v,j,edges);
        }
        v->osc_phase[j]=next-floorf(next);
    }
    if(acid && v->acid_sub_gain) {
        float inc=fminf(.45f,v->osc_inc[0]*pitch_ratio*v->acid_sub_ratio);
        float phase=v->subphase,sub;
        if(v->acid_sub_wave==0) sub=sine(phase);
        else if(v->acid_sub_wave==1) sub=2*phase-1-blep(phase,inc);
        else {
            float edge=phase-.5f;if(edge<0) edge+=1;
            sub=(phase<.5f?1.f:-1.f)+blep(phase,inc)-blep(edge,inc);
        }
        mix+=v->acid_sub_gain*sub;v->subphase=phase+inc-floorf(phase+inc);
    }
    if(v->type==CHIP) return mix;
    v->contour-=v->contour*v->contour_decay;
    float accent=0;
    float g=fminf(.73f,.02f+v->tracking*v->freq*(.50f+v->contour*o->contour*.025f));
    if(v->model_chart) {
        mix=(mix+v->chart_noise*bipolar(&v->seed))*v->chart_gain;
        if(!v->chart_eg_stage) {
            v->chart_eg+=v->chart_atk;if(v->chart_eg>=1) {v->chart_eg=1;v->chart_eg_stage=1;}
        } else v->chart_eg+=v->chart_dec*((v->held?v->chart_sustain:0)-v->chart_eg);
        float fm=v->chart_mod_filter?.20f*v->chart_mod:0;
        g=fminf(.76f,fmaxf(.001f,v->tracking*v->freq*(.35f+v->chart_eg*o->contour*.057f+fm)));
    }
    if(acid) {
        /* Accent opens the filter and VCA together. The accent circuit relaxes
           across a slide while the main contour continues from its current level. */
        v->accent_charge+=(v->accent_env-v->accent_charge)*v->accent_rise;
        v->accent_env-=v->accent_fall*v->accent_env;
        accent=v->accent_charge*art->acid_accent*.01f;
        g=fminf(2.8f,.009f+v->freq*(.38f+v->contour*o->contour*.063f+accent*5.5f));
    }
    float resonance=fmaxf(0,1.5f-v->damp);
    float input=mix*(1+v->shape*1.6f+.42f*resonance);
    float driven=input/(1+.40f*fabsf(input));
    if(acid) {
        /* The 303 diode ladder loads adjacent stages. Its equivalent
           small-signal poles are unequal, unlike the transistor ladder.
           Factor the normalized denominator into four real first-orders,
           then close the nonlinear, AC-coupled feedback loop at this sample. */
        static const float rates[4]={.1284f,1.0386f,2.3252f,3.2350f};
        float coeff[4],memory=0,feed=1;
        for(int j=0;j<4;j++) {
            float t=g*rates[j];coeff[j]=t/(1+t);
            memory+= (1-coeff[j])*(v->ladder[j]-memory);
            feed*=coeff[j];
        }
        v->acid_feedback_dc+=.005f*(v->ladder[3]-v->acid_feedback_dc);
        memory-=.52f*v->acid_feedback_dc;
        float feedback=10.4f*resonance/(1+.72f*resonance*fabsf(memory));
        float z=(driven-feedback*memory)/(1+feedback*feed);
        for(int j=0;j<4;j++) {
            float dv=coeff[j]*(z-v->ladder[j]);
            z=v->ladder[j]+dv;v->ladder[j]=z+dv;
        }
        z*= (1.48f+.73f*accent)*(1+.70f*resonance);
        if(v->acid_drive_mix) {
            float hot=z*v->acid_drive;
            float saturated=hot/(1+fabsf(hot));
            z+=v->acid_drive_mix*(saturated-z);
        }
        return z;
    }
    float pole=.5f*g,g2=pole*pole,feedback=2.85f*resonance;
    float memory=(1-pole)*(v->ladder[3]+pole*v->ladder[2]+g2*(v->ladder[1]+pole*v->ladder[0]));
    float z=(driven-feedback*memory)/(1+feedback*g2*g2);
    for(int stage=0;stage<4;stage++) {
        float change=pole*(z-v->ladder[stage]);
        z=v->ladder[stage]+change;v->ladder[stage]=z+change;
    }
    return z*1.7f;
}
static float pcm_at(const float *pcm,int i,int next,float frac,int lo,int hi) {
    float a=pcm[i],b=pcm[next];
    if(frac==0 || i<=lo || next!=i+1 || next+1>=hi) return a+frac*(b-a);
    float m=.5f*(b-pcm[i-1]),n=.5f*(pcm[next+1]-a),d=b-a;
    return a+frac*(m+frac*(3*d-2*m-n+frac*(m+n-2*d)));

}
static SampleFilter playback_filter(Voice *v,const Sample *s,int lo,int hi) {
    if(v->rate!=v->filter_rate || lo!=v->filter_lo || hi!=v->filter_hi) {
        v->filter_rate=v->rate;v->filter_lo=lo;v->filter_hi=hi;
        v->playback_filter=sample_filter(s,v->rate,lo,hi);
    }
    return v->playback_filter;
}
static void sampler_frame(Voice *v,float *mid,float *side) {
    Sample *s=&samples[v->sample];
    v->sample_side_gain+=.02f*(v->sample_side_target-v->sample_side_gain);
    v->stereo_sample=s->side && v->sample_side_gain>.0001f;
    int reverse=v->rate<0;
    if(v->beat_count) {
        if(v->beat_index<0 || v->beat_phase>=1) {
            if(v->beat_index>=0) v->beat_phase-=1;
            if(++v->beat_index>=v->beat_count) {
                if(!v->loop_sample) {v->live=0;return;}
                v->beat_index=0;
            }
            int slice=reverse?v->beat_count-1-v->beat_index:v->beat_index;
            v->beat_left=v->beat_bounds[slice];v->beat_right=v->beat_bounds[slice+1];
            v->head=reverse?v->beat_right-1:v->beat_left;
        }
        v->beat_phase+=v->beat_step;
        if(v->head<v->beat_left || v->head>=v->beat_right) return;
    } else if(v->loop_sample) {
        double length=v->loop_to-v->loop_from-v->loop_fade;
        if(reverse && v->head<v->loop_from)
            v->head+=length*ceil((v->loop_from-v->head)/length);
        if(!reverse && v->head>=v->loop_to)
            v->head-=length*(1+floor((v->head-v->loop_to)/length));
    }
    if(v->head<v->start_sample || v->head>=v->end_sample) {v->live=0;return;}
    int i=(int)v->head,next=i+1<v->end_sample?i+1:i;
    if(v->beat_count && next>=v->beat_right) next=i;
    if(!v->beat_count && v->loop_sample && !v->loop_fade && i==v->loop_to-1) next=v->loop_from;
    float frac=(float)(v->head-i);
    int lo=v->beat_count?v->beat_left:v->loop_sample && i>=v->loop_from?v->loop_from:v->start_sample;
    int hi=v->beat_count?v->beat_right:v->loop_sample && i<v->loop_to?v->loop_to:v->end_sample;
    SampleFilter filter=playback_filter(v,s,lo,hi);
    int wrap=v->loop_sample && !v->loop_fade && !v->beat_count && i>=v->loop_from && i<v->loop_to;
    float m=filter.band<0?pcm_at(s->pcm,i,next,frac,lo,hi):filtered_pcm(s,filter,0,v->head,lo,hi,wrap);
    float d=0;
    if(v->stereo_sample) d=filter.band<0?pcm_at(s->side,i,next,frac,lo,hi):filtered_pcm(s,filter,1,v->head,lo,hi,wrap);
    if(!v->beat_count && v->loop_sample && v->loop_fade) {
        double pos=v->head;
        float weight=reverse?(float)(v->loop_from+v->loop_fade-pos)/v->loop_fade:
            (float)(pos-(v->loop_to-v->loop_fade))/v->loop_fade;
        if(weight>0) {
            double alt=pos+(reverse?1:-1)*(v->loop_to-v->loop_from-v->loop_fade);
            int j=bound((int)alt,v->loop_from,v->loop_to-1);
            int k=j+1<v->loop_to?j+1:j;
            SampleFilter loop_filter=sample_filter(s,v->rate,v->loop_from,v->loop_to);
            float other=loop_filter.band<0?pcm_at(s->pcm,j,k,(float)(alt-j),v->loop_from,v->loop_to):
                filtered_pcm(s,loop_filter,0,alt,v->loop_from,v->loop_to,0);
            m+=weight*(other-m);
            if(v->stereo_sample) {
                other=loop_filter.band<0?pcm_at(s->side,j,k,(float)(alt-j),v->loop_from,v->loop_to):
                    filtered_pcm(s,loop_filter,1,alt,v->loop_from,v->loop_to,0);
                d+=weight*(other-d);
            }
        }

    }
    if(v->beat_count) {
        double remain=reverse?(v->head-v->beat_left+1):(v->beat_right-v->head);
        float taper=fmaxf(0,fminf(1,fmin(remain/fabs(v->rate),(1-v->beat_phase)/v->beat_step)/48));
        m*=taper;d*=taper;
    }
    float coeff=.03f+.97f*v->tone;
    v->last+=coeff*(m-v->last);*mid=v->last+(m-v->last)*v->shape;
    if(v->stereo_sample) {v->side_last+=coeff*(d-v->side_last);*side=(v->side_last+(d-v->side_last)*v->shape)*v->sample_side_gain;}
    v->head+=v->rate;
}
#include "modern_voice.inc"
static float voice_sample(Voice *v) {
    if(v->timbre_ramp) {v->tone+=v->tone_step;v->shape+=v->shape_step;v->timbre_ramp--;}
    float side=0;v->side_output=0;
    if(v->bend_ramp) {
        v->bend+=v->bend_step;
        if(!--v->bend_ramp) v->bend=v->bend_target;
        v->rate=v->unbent_rate*v->bend;
    }
    if(v->level_ramp) {
        v->expression_gain+=v->level_step;
        if(!--v->level_ramp) v->expression_gain=v->level_target;
    }
    float x = 0, p = v->phase, inc = fminf(.45f,v->increment*v->bend);
    if (v->held > 0) {
        if(!v->external) v->held--;
    } else if(!v->one_shot)
        v->stage = 2;
    if (v->stage == 0) {
        v->env += v->attack;
        if (v->env >= 1) {
            v->env = 1;
            v->stage = 1;
        }
    } else if (v->stage == 1)
        v->env += (v->sustain - v->env) * v->decay;
    else {
        v->env -= v->env * v->release;
        if (v->env < .0004f) {
            v->live = 0;
            return 0;
        }
    }
    switch (v->type) {
    case CHIP: case LADDER: case BASS303: case MINID: x=trio(v); break;
    case PCM_KEYS: case JUNO: case PROPHET: case OB_SIX: case JUNO60: case JX8P: case JP8000: case JUPITER: case D50:
        x=native_sample(&v->native,v->bend,v->held>0,&side,native_chorus[v->uid%(TRACKS*POLY)]);
        if(v->stage==2 && !(v->age&63) && native_released(&v->native)) v->live=0;
        break;
    case DX:
        x = dx_sample(v->uid,v->held>0,v->dx_bend);
        break;
    case PRISM: case ALLOY: x=modern_frame(v,inc,&side);break;
    case VECTOR: {
        Sound *s = &song.sound[v->program];
        v->lfo += (.06f + s->lfo_rate * s->lfo_rate * .001f) / SR;
        v->lfo -= floorf(v->lfo);
        if (!(v->age & 31)) {
            v->position_offset+=.25f*(v->position_target-v->position_offset);
            float motion=v->wt_envelope*((int)song.play[v->program].wt_env-50)*.02f;
            v->wt_envelope*=v->wt_fall;
            float morph=fmaxf(0,fminf(.99999f,v->tone+v->position_offset+motion+sine(v->lfo)*s->lfo_depth*.005f));
            for (int o = 0; o < 2; o++)
                vector_tables(DECK, v->program, o, v->wt_band[o], s->osc[o].frames,
                              o ? 1 - morph : morph, &v->wa[o], &v->wb[o], &v->wtfrac[o]);
        }
        float acc=0, side_sum=0;
        v->stereo_width+=.015625f*(v->width_target-v->stereo_width);
        v->stereo_sample=s->unison>1 && v->stereo_width>.00001f;
        for (int u = 0; u < s->unison; u++)
            for (int o = 0; o < 2; o++) {
                float q = v->ph[o][u], warp = q;
                if (s->warp) {
                    warp += s->warp * .00135f * sine(q);
                    warp -= floorf(warp);
                }
                float ip = warp * WTSIZE;
                int wi = (int)ip;
                float frac = ip - wi;
                wi &= WTSIZE - 1;
                const int16_t *a = v->wa[o], *b = v->wb[o];
                float first = a[wi] + frac * (a[wi + 1] - a[wi]),
                      second = b[wi] + frac * (b[wi + 1] - b[wi]);
                float oscval = (first + (second - first) * v->wtfrac[o]) / 32768.f;
                float component=oscval*(o?s->blend*.01f:1-s->blend*.01f);
                acc+=component;
                if(v->stereo_sample) side_sum+=component*v->pan_weight[u];
                q += fminf(.49f,inc*v->spread[u]*v->wt_ratio[o]*(o?1+v->shape*.012f:1));
                v->ph[o][u] = q - floorf(q);
            }
        v->subphase += inc * .5f;
        v->subphase -= floorf(v->subphase);
        side=side_sum*(v->stereo_width/s->unison);
        x = acc / s->unison + sine(v->subphase) * s->sub * .006f;
        break;
    }
    case ANALOG: {
        float pw=.16f+v->tone*.68f;
        if(song.pwm_depth[v->program]) {
            pw=fmaxf(.03f,fminf(.97f,pw+.0045f*song.pwm_depth[v->program]*sine(v->pwm_phase)));
            v->pwm_phase+=v->pwm_inc;if(v->pwm_phase>=1) v->pwm_phase-=1;
        }
        x=analog_wave(p,inc,pw,v->shape);
        /* A second band-limited VCO beats against the first. Keep the sub in
           the centre and crossfade the extra voice when editing a held note. */
        if(v->width_target>0 || v->stereo_width>.0001f) {
            v->stereo_width+=.004f*(v->width_target-v->stereo_width);
            float detuned=fminf(.45f,inc*v->osc_inc[1]),phase=v->osc_phase[1];
            float other=analog_wave(phase,detuned,.82f*pw+.09f,v->shape);
            v->osc_phase[1]=phase+detuned-floorf(phase+detuned);
            float difference=(other-x)*(.42f*v->stereo_width);
            x+=difference;side=-difference*(1-v->sub_mix);
            v->stereo_sample=1;
        } else v->stereo_sample=0;
        if(v->sub_mix>0) {
            x+=(sine(v->subphase)-x)*v->sub_mix;
        }
        v->subphase+=.5f*inc;if(v->subphase>=1) v->subphase-=1;
        break;
    }
    case FM:
        v->fm_previous=sine(v->mod+v->fm_previous*v->fm_feedback);
        v->fm_envelope-=v->fm_envelope*v->fm_fall;
        x=sine(p+v->shape*(.4f+v->env)*v->fm_touch*v->fm_bandwidth*v->fm_envelope*v->fm_previous);
        v->mod+=inc*(1+(int)(v->tone*7)+v->fm_offset);
        v->mod -= floorf(v->mod);
        break;
    case WAVE: {
        float m=fminf(2.999f,fmaxf(0,(v->tone+v->wave_motion)*2.999f));
        int i = (int)m;
        float wave_phase=p;
        if(v->wave_bend>0) wave_phase+=v->wave_bend*sine(p);
        float u = osc(v->wave_table[i], wave_phase), w = osc(v->wave_table[i + 1], wave_phase);
        x = (u + (w - u) * (m - i)) * (1 - .3f * v->shape) + .3f * v->shape * sine(v->mod);
        v->mod += inc * 1.004f;
        v->mod -= floorf(v->mod);
        break;
    }
    case PLUCK: {
        if(v->string_ramp) {
            v->string_period+=v->string_step;
            if(!--v->string_ramp) v->string_period=v->string_goal;
            tune_string(v);
        }
        int read=v->index-v->plucklen;
        if(read<0) read+=6144;
        x=v->age>=v->plucklen-v->string_seed?v->wire[read]:0;
        float blend = .12f + .55f * (1 - v->tone);
        float damped = x + blend * (v->last - x);
        v->last = x;
        float delayed = v->string_input + v->string_coeff * (damped - v->string_output);
        v->string_input = damped; v->string_output = delayed;
        v->wire[v->index] = delayed * (.972f + .0275f * v->shape);
        /* Body radiation follows the string without retuning its delay loop. */
        v->body+=(.045f+.14f*v->tone)*(x-v->body);
        x=1.6f*x+.72f*v->body;
        if(++v->index==6144) v->index=0;
        break;
    }
    case KICK:
        if(v->percussion.spec.model) {x=drum_kick(v,p,&inc);break;}
        inc = v->hz*v->bend / SR * (1 + 5 * v->env * v->env * v->shape);
        v->transient*=v->transient_fall;
        x = sine(p)*1.5f + v->impact*v->transient*(.08f+.23f*v->shape)*sine(4*p);
        break;
    case SNARE:
    case HAT: {
        if(v->percussion.spec.model) {x=v->type==SNARE?drum_snare(v,p,&inc):drum_hat(v,p,&inc);break;}
        float n = bipolar(&v->seed);
        v->noise += .22f * (n - v->noise);
        v->transient*=v->transient_fall;
        float wires=n-v->noise;
        if (v->type == SNARE) {
            v->shell_phase+=inc*1.58f;v->shell_phase-=floorf(v->shell_phase);
            float shell=sine(p)+.52f*sine(v->shell_phase);
            x=wires*(.38f+.85f*v->shape)+shell*(.25f+.57f*(1-v->shape))*v->impact*v->transient;
        } else {
            v->mod+=inc*2.731f;v->mod-=floorf(v->mod);
            v->shell_phase+=inc*4.167f;v->shell_phase-=floorf(v->shell_phase);
            float metal=sine(v->mod)*sine(p)+.58f*sine(v->shell_phase);
            x=wires*(.72f-.32f*v->shape)+metal*(.18f+.41f*v->shape)*(.56f+v->impact*v->transient);
        }
        break;
    }
    case GRANULAR: {
        const float *src = samples[v->sample].pcm;
        int span = v->end_sample - v->start_sample;
        float weight=0;
        v->grain_width+=.01f*(song.articulation[v->program].grain_width*.01f-v->grain_width);
        v->stereo_sample=v->grain_input_stereo || v->grain_width>.0001f;
        for(int pair=0;pair<v->grain_render_pairs;pair++) {
            v->grain_gain[pair]+=.005f*((pair<v->grain_pairs)-v->grain_gain[pair]);
            weight+=v->grain_gain[pair];
        }
        const Sample *asset=&samples[v->sample];
        SampleFilter grain_filter=playback_filter(v,asset,v->start_sample,v->end_sample);
        for (int j=0;j<2*v->grain_render_pairs;j++) {
            double pos = v->grain_read[j];
            if(v->loop_sample && (pos<v->start_sample || pos>=v->end_sample))
                pos-=span*floor((pos-v->start_sample)/span);
            if(pos>=v->start_sample && pos<v->end_sample) {
                int ix=(int)pos, next=ix+1<v->end_sample?ix+1:v->loop_sample?v->start_sample:ix;
                float window=.5f-.5f*waves[0][((int)(v->grain_phase[j]*v->window_scale)+TABLE/4)&(TABLE-1)];
                float fraction=(float)(pos-ix);
                float mid=grain_filter.band<0?pcm_at(src,ix,next,fraction,v->start_sample,v->end_sample):
                    filtered_pcm(asset,grain_filter,0,pos,v->start_sample,v->end_sample,v->loop_sample);
                float diff=0;
                if(v->grain_input_stereo) diff=grain_filter.band<0?pcm_at(asset->side,ix,next,fraction,v->start_sample,v->end_sample):
                    filtered_pcm(asset,grain_filter,1,pos,v->start_sample,v->end_sample,v->loop_sample);
                float pan=(j%2?1.f:-1.f)*v->grain_width;
                window*=v->grain_gain[j/2];
                x+=window*(mid+pan*diff);
                side+=window*(diff+pan*mid);

            }
            v->grain_read[j] = pos + v->rate*v->grain_pitch[j];
            if (++v->grain_phase[j] >= v->grain_size) {
                v->grain_phase[j] = 0;
                float drift=song.articulation[v->program].grain_drift;
                v->grain_pitch[j]=drift?exp2f(bipolar(&v->seed)*drift/1200.f):1;
                double from=v->head+v->grain_scan+bipolar(&v->seed)*v->shape*fminf(span*.45f, SR*.18f);
                if(!v->loop_sample) {
                    /* Keep the useful part of the window inside a one-shot. */
                    double room=fmin(span-1,fabs(v->rate)*v->grain_size);
                    from=fmax(v->start_sample+(v->grain_reverse?room:0),
                              fmin(v->end_sample-1-(v->grain_reverse?0:room),from));
                }
                v->grain_read[j]=from;
            }
        }
        x/=weight;side/=weight;
        while(v->grain_render_pairs>v->grain_pairs && v->grain_gain[v->grain_render_pairs-1]<.0001f)
            v->grain_gain[--v->grain_render_pairs]=0;
        v->head += v->grain_scan;
        if (v->head >= v->end_sample || v->head < v->start_sample) {
            if (v->loop_sample) v->head -= span * floor((v->head-v->start_sample)/span);
            else { v->head = v->grain_scan < 0 ? v->start_sample : v->end_sample - 1; v->held = 0; }
        }
        break;
    }
    case KIT: {
        int i = (int)v->head;
        if (i + 1 >= v->end_sample) {
            v->live = 0; return 0;
        }
        x = (v->drum[i] + (v->drum[i+1] - v->drum[i]) * (v->head-i)) / 32768.f;
        if(v->machine.kit) x=machine_frame(&v->machine,x,v->rate);
        v->head += v->rate;
        break;
    }
    case SAMPLE:
        sampler_frame(v,&x,&side);
        if(!v->live) return 0;
        break;
    }
    v->phase += inc;
    v->phase -= floorf(v->phase);
    v->age++;
    if (v->filter_ramp) {
        v->filter_ramp--;
        v->freq += v->filter_delta[0]; v->damp += v->filter_delta[1];
        for (int i=0; i<3; i++) v->filter_mix[i] += v->filter_delta[2+i];
    }
    if(v->type==WAVE) v->wave_motion+=.04f*((v->mod_active?v->wave_target:0)-v->wave_motion);
    float pole=v->freq;
    if(modern_engine(v->type)) {
        v->layer_filter+=.09f*(v->layer_filter_goal-v->layer_filter);
        pole=fminf(1.30f,pole*v->layer_filter);
    }
    if(v->mod_active) {
        if((v->age&15)==1) {
            float p=v->mod_phase;
            float lfo=v->mod_wave==0?.5f+.5f*sine(p):v->mod_wave==1?1.f-fabsf(2.f*p-1.f):
                      v->mod_wave==2?p:(p<.5f?1.f:0.f);
            v->mod_phase+=v->mod_increment;
            if(v->mod_phase>=1.f) v->mod_phase-=1.f;
            v->target_gain=1.f-v->mod_amp*(1.f-lfo);
            if(v->type==WAVE) v->wave_target=(lfo-.5f)*song.articulation[v->program].wave_motion*.01f;
            v->target_pole=1.f-v->mod_cutoff*(1.f-lfo);
        }
        v->mod_gain+=.09f*(v->target_gain-v->mod_gain);
        v->mod_pole+=.09f*(v->target_pole-v->mod_pole);
        pole*=v->mod_pole;
    }
    if(v->sweep_depth>0 && (v->type==ANALOG || v->type==VECTOR || v->type==WAVE)) {
        v->sweep_rise+=(1-v->sweep_rise)*v->sweep_attack;
        v->sweep_tail-=v->sweep_tail*v->sweep_decay;
        pole=fminf(1.30f,pole*(1+v->sweep_depth*v->sweep_rise*v->sweep_tail));
    }
    if(v->kit_origin && (v->kit_accent>0 || v->kit_drive>0)) {
        /* Soften the stick on a ghost hit; preserve its body. The short
           accent envelope lifts high-frequency attack on hard hits. */
        float edge=v->kit_accent*(-.84f*(1-v->velocity)+.76f*v->velocity*v->kit_strike);
        /* A light snare stroke excites less wire. Preserve the pitched shell
           and let the wire open on backbeats, with the original PCM timing. */
        if(v->key==38 || v->key==40) {
            float force=v->velocity;
            edge=v->kit_accent*(-1.16f*(1-force*force)+1.55f*force*force*v->kit_strike);
        }
        v->kit_strike*=.9983f;
        v->kit_band+=.16f*(x-v->kit_band);
        x+=edge*(x-v->kit_band);
        if(v->stereo_sample) {
            v->kit_side_band+=.16f*(side-v->kit_side_band);side+=edge*(side-v->kit_side_band);
        }
        if(v->kit_drive>0) {
            float left=x+side,right=x-side,drive=v->kit_drive,gain=1+.38f*drive;
            left*=gain/(1+drive*fabsf(left));right*=gain/(1+drive*fabsf(right));
            x=.5f*(left+right);side=.5f*(left-right);
        }
    }
    // Two half-rate coefficient updates keep the state-variable filter stable at high cutoff.
    for (int i = 0; i < 2; i++) {
        v->low += .5f * pole * v->band;
        v->band += .5f * pole * (x - v->low - v->damp * v->band);
    }
    float filtered = v->filter_mix[0]*x + v->filter_mix[1]*v->low + v->filter_mix[2]*v->damp*v->band;
    v->trim_gain+=(v->trim_target-v->trim_gain)*.015625f;
    float modulation=v->mod_gain*v->expression_gain*v->trim_gain;
    if(v->stereo_sample) {
        for(int i=0;i<2;i++) {
            v->side_low+=.5f*pole*v->side_band;
            v->side_band+=.5f*pole*(side-v->side_low-v->damp*v->side_band);
        }
        v->side_output=(v->filter_mix[0]*side+v->filter_mix[1]*v->side_low+v->filter_mix[2]*v->damp*v->side_band)*v->env*v->gain*modulation;
    }
    if(v->age<64 && v->side_tail!=0) v->side_output+=(v->side_tail-v->side_output)*(1-v->age/64.f);
    v->output = filtered * v->env * v->gain * modulation;
    if (v->age < 64 && v->steal_tail != 0)
        v->output += (v->steal_tail - v->output) * (1 - v->age / 64.f);
    return v->output;
}
void audition_patch(int t,int patch,int n) {audition_velocity(t,patch,n,105);}
void audition_velocity(int t,int patch,int n,int vel) {
    scope_voice=note_on(t,patch,(Step){n,vel,90,100,1,0},SR/3);
    meter.scope=(AttackScope){.track=t,.program=patch};
}
void preview(int t, int s, int row) {
    Clip *c = &song.clip[s][t];
    Step st = c->steps[row];
    if (!st.note)
        return;
    int p = song.track[t].free_mode ? (st.patch ? st.patch - 1 : c->patch) : song.track[t].patch;
    note_on(t, p, st, SR / 5);
    for (int j = 0; j < 3; j++) {
        st.note = song.chord[s][t][row][j];
        int velocity=song.chord_velocity[s][t][row][j];
        st.vel=velocity ? velocity : c->steps[row].vel;
        if (st.note) note_on(t, p, st, SR / 5);
    }
}
int play_pad(int t, int s, int note, int record) {
    Clip *c = &song.clip[s][t];
    Step st = {(uint8_t)note, 101, 78, 100, 1, 0};
    int prog = song.track[t].free_mode ? c->patch : song.track[t].patch;
    int row = -1;
    if (record && playing && sounding_scene(t) == s && sounding_row(t) >= 0 && c->length) {
        row = sounding_row(t) % c->length;
        if (!overdub_note(&song, t, s, row, st)) row = -1;
    }
    note_on(t, prog, st, SR / 4);
    return row;
}
static void release_clip_voices(int track,int stop_shots) {
    for(int i=0;i<POLY;i++) {
        Voice *v=&voices[track][i];
        if(v->external) continue;
        v->held=0;
        if(stop_shots) v->one_shot=0;
    }
}
/* The ordinary scene and playhead keep following the chain while a different
   clip is auditioned, so releasing Solo rejoins the current song position. */
static void sync_clip_solos(void) {
    for(int t=0;t<TRACKS;t++) {
        Lane *l=&lane[t];
        int selected=project_solo_clip(&song,t);
        if(selected==l->solo_scene) continue;
        int previous=l->solo_scene>=0?l->solo_scene:l->active;
        int previous_pos=l->solo_scene>=0?l->solo_pos:l->pos;
        int next=selected>=0?selected:l->active;
        if(previous!=next || (selected<0 && previous_pos!=l->pos)) {
            l->ratchets=0;
            release_clip_voices(t,1);
        }
        l->solo_pos=selected>=0 && selected==l->active?l->pos:-1;
        l->solo_scene=selected;
    }
}
static void advance(void) {
    int grid = (int[]){1, 4, 16}[song.quant];
    if (!song.arrange) {
        orderpos = -1;
        barsleft = 0;
    } else if (tick % 16 == 0 && barsleft-- <= 0) {
        orderpos = (orderpos + 1) % song.order_length;
        barsleft = song.bars[orderpos] - 1;
        int s = song.order[orderpos];
        for (int t = 0; t < TRACKS; t++)
            if (!lane[t].stop_requested)
                lane[t].queued = song.clip[s][t].length ? s : -1;
    }
    double base = SR * 15. / rack_tempo();
    double duration = base * (1 + ((tick & 1) ? -1 : 1) * song.swing * .005);
    step_frames = duration;
    remaining += duration;
    for (int t = 0; t < TRACKS; t++) {
        Lane *l = &lane[t];
        Track *a = &song.track[t];
        l->ratchets = 0;
        if (l->queued != -2 && tick % grid == 0) {
            l->active = l->queued;
            l->queued = -2;
            l->stop_requested = 0;
            l->pos = -1;
            if(l->solo_scene<0) release_clip_voices(t,l->active<0);
        }
        if(l->active>=0) {
            int length=song.clip[l->active][t].length;
            if(length) l->pos=(l->pos+1)%length;
            else l->active=l->pos=-1;
        }
        int scene=l->solo_scene>=0?l->solo_scene:l->active;
        if(scene<0) continue;
        Clip *c=&song.clip[scene][t];
        int row=l->pos;
        if(l->solo_scene>=0) row=l->solo_pos=(l->solo_pos+1)%c->length;
        Step st=c->steps[row];
        if (!st.note || random32(&seed) % 100 >= st.chance)
            continue;
        l->prog = a->free_mode ? (st.patch ? st.patch - 1 : c->patch) : a->patch;
        int repeats = bound(st.repeat, 1, 4);
        l->hit = st;
        memcpy(l->repeat_chord, song.chord[scene][t][row], sizeof l->repeat_chord);
        memcpy(l->repeat_velocity, song.chord_velocity[scene][t][row], sizeof l->repeat_velocity);
        l->ratchets = repeats;
        l->first_hit = 1;
        l->when = (int)(duration * song.timing[scene][t][row] / 24.);
        l->spacing = (int)((duration - l->when) / repeats);
        /* A timing offset moves the whole note. Ratchets share the space left in the step. */
        int gate_frames = repeats == 1 ? (int)duration : l->spacing;
        l->length = bound(gate_frames * st.gate / 100, 2, SR * 2);
        if(st.gate==100 && ladder_model(song.patch[l->prog].type) && song.articulation[l->prog].acid_wave)
            l->length+=2;
        for (int j = 0; j < 4; j++) {
            int steps = song.lengths[scene][t][row][j];
            l->hold[j] = l->length + (steps > 1 ? (int)(duration * (steps - 1)) : 0);
        }
    }
    tick++;
}
static void clip_routing(void) {
    int solo=0,track_solo=0;
    for(int t=0;t<TRACKS;t++) track_solo |= song.track[t].solo;
    for(int t=0;t<TRACKS;t++) solo |= lane[t].solo_scene>=0;
    for(int t=0;t<TRACKS;t++) {
        int flags=lane[t].active>=0?song.clip_state[lane[t].active][t]:0;
        lane[t].clip_blocked=solo ? lane[t].solo_scene<0 : (flags&1);
        lane[t].midi_blocked=lane[t].clip_blocked || (track_solo ? !song.track[t].solo : song.track[t].mute && lane[t].solo_scene<0);
        if(lane[t].clip_blocked) lane[t].ratchets=0;
        if(lane[t].midi_blocked) {
            for(int j=0;j<POLY;j++) release_midi(&voices[t][j]);
        }
    }
}
typedef struct {
    float lanes[TRACKS*MIX_FRAMES],sides[TRACKS*MIX_FRAMES];
    unsigned stereo_tracks;
    double beat;int clock_on;
    float *output, *peaks;
    int frames;
} MixJob;

static void mix_chunk(void *arg) {
    MixJob *job=arg;
    mix_sources(job->lanes,job->sides,job->stereo_tracks,MIX_FRAMES,job->output,job->frames,job->peaks,job->beat,job->clock_on);
}

static void fire_ratchet(int t) {
    Lane *l=&lane[t];
    Step hit=l->hit;
    note_on(t,l->prog,hit,l->first_hit ? l->hold[0] : l->length);
    for(int h=0;h<3;h++) {
        hit.note=l->repeat_chord[h];
        hit.vel=l->repeat_velocity[h] ? l->repeat_velocity[h] : l->hit.vel;
        if(hit.note) note_on(t,l->prog,hit,l->first_hit ? l->hold[h+1] : l->length);
    }
    l->ratchets--;
    l->first_hit=0;
    l->when=l->spacing;
}

static void trace_sample(Voice *v) {
    AttackScope *s=&meter.scope;
    int bin=s->frames/SCOPE_STRIDE;
    float x=v->live ? v->output : 0;
    if(!(s->frames%SCOPE_STRIDE)) s->low[bin]=s->high[bin]=x;
    else {s->low[bin]=fminf(s->low[bin],x);s->high[bin]=fmaxf(s->high[bin],x);}
    if(++s->frames==SCOPE_BINS*SCOPE_STRIDE || !v->live) scope_voice=NULL;
}

typedef struct { int frame,track,note; } NoteOff;

static int render_sources(MixJob *job,int length,int capture) {
    float *lanes=job->lanes;
    job->stereo_tracks=0;
    memset(job->sides,0,sizeof job->sides);
    int live=0;
    for(int offset=0;offset<length;) {
        int span=length-offset;
        if(playing) {
            if(remaining<=0) {advance();clip_routing();}
            if(remaining<span) span=(int)ceil(remaining);
            for(int t=0;t<TRACKS;t++) {
                Lane *l=&lane[t];
                if(l->ratchets && l->when<span) span=l->when>0 ? l->when : 1;
            }
        }
        NoteOff releases[TRACKS*POLY];
        int release_count=0;
        live=0;
        for(int t=0;t<TRACKS;t++) {
            Lane *l=&lane[t];
            if(playing && l->ratchets) {
                if(l->when<=0) fire_ratchet(t);
                l->when-=span;
            }
            float *dst=lanes+t*MIX_FRAMES+offset;
            memset(dst,0,(size_t)span*sizeof *dst);
            for(int j=0;j<POLY;j++) {
                Voice *v=&voices[t][j];
                if(!v->live) {
                    if(v==scope_voice) trace_sample(v);
                    continue;
                }
                PatchEcho *echo=v->type==JP8000?echo_for(t,v->program,span):NULL;
                int i=0;
                while(i<span && v->live) {
                    float sample=voice_sample(v);dst[i]+=sample;
                    if(echo) echo->in[i]+=sample;
                    if(v->stereo_sample || v->side_tail!=0) {
                        job->stereo_tracks|=1u<<t;
                        job->sides[t*MIX_FRAMES+offset+i]+=v->side_output;
                    }
                    if(v==scope_voice) trace_sample(v);
                    if(v->midi_sent && (!v->held || !v->live)) {
                        /* On an onset frame keep the original track order. Between
                           onsets each voice can release just once. Emit in time order. */
                        if(span==1) release_midi(v);
                        else {
                            int pos=release_count++;
                            while(pos && releases[pos-1].frame>i) {
                                releases[pos]=releases[pos-1];
                                pos--;
                            }
                            releases[pos]=(NoteOff){i,t,v->key};
                            v->midi_sent=0;
                        }
                    }
                    i++;
                }
                if(ladder_model(v->type)) v->oscillator_frame=rendered_frames+i;
                if(i==span) live++;
            }
            for(int s=0;s<2;s++)
                if(echo_span(&patch_echo[t][s],dst,job->sides+t*MIX_FRAMES+offset,span)) job->stereo_tracks|=1u<<t;
            if(l->clip_blocked || l->clip_gain<1.f) {
                float target=l->clip_blocked ? 0.f : 1.f;
                for(int i=0;i<span;i++) {
                    l->clip_gain+=.025f*(target-l->clip_gain);
                    if(fabsf(target-l->clip_gain)<.00001f) l->clip_gain=target;
                    dst[i]*=l->clip_gain;job->sides[t*MIX_FRAMES+offset+i]*=l->clip_gain;
                }
            }
        }
        for(int i=0;i<release_count;i++) midi_emit(releases[i].track,releases[i].note,0);
        if(capture) {
            float *dst=lanes+song.mic_track*MIX_FRAMES+offset;
            for(int i=0;i<span;i++) dst[i]+=mic_frame()*song.mic_gain*.01f;
        }
        rendered_frames+=span;
        if(playing) remaining-=span;
        offset+=span;
    }
    return live;
}
void render_deck(float *stereo, int n, int parallel) {
    sync_clip_solos();
    clip_routing();
    prepare_mix();
    int busy_tracks=0;
    for(int t=0;t<TRACKS;t++) {
        int busy=playing && (sounding_scene(t)>=0 || lane[t].queued>=0);
        for(int j=0;j<POLY;j++) {
            if(voices[t][j].live) {
                prepare_voice(&voices[t][j],0);
                busy=1;
            }
        }
        busy_tracks+=busy;
    }
    int pipeline=parallel && busy_tracks>=4 && n>=2*MIX_FRAMES;
    int capture=DECK==deck_id() && mic_on();
    float peaks[TRACKS+1]={0};
    static MixJob jobs[2];
    int pending=0,live=0;
    for(int offset=0,slot=0;offset<n;offset+=MIX_FRAMES,slot^=1) {
        MixJob *job=&jobs[slot];
        job->frames=n-offset<MIX_FRAMES ? n-offset : MIX_FRAMES;
        job->output=stereo+2*offset;
        job->peaks=peaks;
        job->beat=musical_beat;job->clock_on=playing;
        live=render_sources(job,job->frames,capture);
        if(playing) musical_beat+=job->frames*rack_tempo()/(60.*SR);
        /* The previous chunk can mix while its successor synthesizes. Join
           before handing the stateful effects the next chunk in time order. */
        if(pending) audio_worker_wait();
        pending=pipeline && offset+job->frames<n && audio_worker_start(mix_chunk,job);
        if(!pending) mix_chunk(job);
    }
    float fall=peak_fall(n);
    for(int t=0;t<TRACKS;t++) track_peak(&meter.channels[t],peaks[t],n,fall);
    meter.outpeak=fmaxf(peaks[TRACKS],meter.outpeak*fall);
    meter.voices=live;
}
void meters(Meter *m) {
    *m = meter;
    mix_reduction(m);
    m->order_pos = orderpos;
    m->tick = tick;
    m->running = playing;
    m->bpm = rack_tempo();
    for (int t = 0; t < TRACKS; t++) {
        m->active[t] = sounding_scene(t);
        m->queued[t] = lane[t].queued;
        m->position[t] = sounding_row(t);
        int youngest=0x7fffffff;
        for(int i=0;i<POLY;i++) {
            Voice *v=&voices[t][i];
            if(!v->live || v->type!=GRANULAR || v->age>=youngest) continue;
            youngest=v->age;
            float norm=1.f/(v->end_sample-v->start_sample);
            m->cloud[t].program=v->program;m->cloud[t].count=2*v->grain_render_pairs;
            m->cloud[t].head=(v->head-v->start_sample)*norm;
            for(int j=0;j<m->cloud[t].count;j++) {
                m->cloud[t].read[j]=(v->grain_read[j]-v->start_sample)*norm;
                m->cloud[t].window[j]=.5f-.5f*waves[0][((int)(v->grain_phase[j]*v->window_scale)+TABLE/4)&(TABLE-1)];
            }
        }
    }
}

int midi_patch(int t) {
    if(!song.track[t].free_mode) return song.track[t].patch;
    int scene=sounding_scene(t);
    if(scene<0) scene=0;
    return song.clip[scene][t].patch;
}
int midi_keys_control(int t,int cc) {
    if(cc==121) {
        expression[t]=(MidiExpression){0};
        for(int j=0;j<POLY;j++) voices[t][j].key_pressure=0;
    }
    if(cc==120 || cc==123) mono_keys[t].count=0;
    int changed=0;
    for(int j=0;j<POLY;j++) {
        Voice *v=&voices[t][j];
        if(!v->live) continue;
        if(cc==120) {
            release_midi(v);
            v->live=0;
        } else if(v->external) {
            if(cc==123) {v->key_up=1;v->one_shot=0;}
            if(v->key_up && !midi_damper[t]) v->held=0;
        }
    }
    if(held_notes) for(int n=1;n<=120;n++) {
        HeldNote *key=&recording_notes[t][n];
        if(!key->scene_plus_one) continue;
        if(cc==123) key->key_up=1;
        if(cc==120 || (key->key_up && !midi_damper[t])) changed|=finish_key(t,n);
    }
    return changed;
}
void midi_note(int t, int n, int vel) {
    if(t<0 || t>=TRACKS || n<1 || n>120) return;
    int p=midi_patch(t);
    int legato=ladder_model(song.patch[p].type) && (song.mono[p] || song.articulation[p].acid_wave) && song.play[p].legato;
    MonoKeys *keys=&mono_keys[t];
    if(!legato || keys->patch!=p) keys->count=0;
    keys->patch=p;
    forget_key(keys,n);
    if(legato && vel) {
        keys->keys[keys->count++]=n;keys->velocity[n]=vel;
    }
    for(int j=0;j<POLY;j++) {
        Voice *v=&voices[t][j];
        if(v->live && v->external && v->key==n) {
            if(!vel && legato && keys->count && v->program==p) {
                int next=keys->keys[keys->count-1];
                glide_to(v,next,1,keys->velocity[next]);v->external=1;
            } else {
                v->key_up=1;
                if(vel || !midi_damper[t]) v->held=0;
            }
        }
    }
    if(!vel) return;
    Step hit = {n, vel, 90, 100, 1, 0};
    int emit = song.midi_out;
    song.midi_out = 0;
    Voice *voice = note_on(t, p, hit, 1);
    if (voice) voice->external = 1;
    song.midi_out = emit;
}
int until_bar(void) {
    if (!playing || !tick)
        return 0;
    double n = remaining;
    for (uint64_t i = tick; i % 16; i++)
        n += SR * 15. / rack_tempo() * (1 + ((i & 1) ? -1 : 1) * song.swing * .005);
    return (int)ceil(n);
}
