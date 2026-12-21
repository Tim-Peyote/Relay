#pragma once
#include "relay.h"
#include "native_pcm.h"
typedef struct {float level,slope[5],target[5];int stage;} PartialEnvelope;
/* Shared by the two M1 oscillators or the two D-50 tones. Levels are octaves. */
typedef struct {
    float level, target[4], coefficient[4], ratio;
    int stage, active;
} NativePitchEnvelope;
typedef struct {
    NativePitchEnvelope pitch_curve[2];
    double read[2];
    const NativePCM *external[2];
    float rate[2],phase[2],pitch[2],width[2],mix[2],amp,sub,noise,lfo,delta,fade,age;
    float cutoff,res,filter_env,key_track,filter_lfo,vibrato,pwm,level,drive,poly,poly_b,blend[2],filter_mode,filter_g,filter_q;
    float amp_env,fenv,amp_adsr[4],filter_adsr[4],state[4],highpass,highpass_rate;
    struct {float level, slope[4],target[4];int stage;} vda[2],vdf[2];
    float drum_pan,jupiter_mod;int pcm_hold;
    float layer_base[2],layer_depth[2],filter_increment,res_phase,chorus_level,bass_gain,treble_gain,bass_state,treble_state;
    float layer_level[2],layer_dial[2],layer_cut[2],layer_state[2],smooth_pole,chorus_phase,chorus_lp,jp_norm[2],subphase;
    int mask[2],source[2],offset[2],period[2],length[2],delay[2];
    int type,amp_stage,filter_stage,chorus,flags,ring_pos;
    float stack_center,stack_sides,stack_low,stack_hp;
    float noise_lp,noise_bp,noise_g,noise_k,noise_norm;
    float drift,drift_target,filter_target,filter_step;
    float stack_phase[7], stack_spread[7], stack_mix, feedback, memory;
    float pitch_env, pitch_coeff[4], osc_lfo[2], osc_env[2], ring, amp_lfo;
    float jx_mix_env,jx_mix_coeff[4],jx_mix_depth;
    int jx_mix_stage;
    int pitch_stage, lfo_shape, slope, filter_select, osc_kind[2], mod_mode;
    struct {float phase,inc,amp,filter,cut,pulse;int saw,pitch_mode;const NativePCM *wave;double cursor;float rate,res,depth,band,filter_g;PartialEnvelope filter_eg,amp_eg;} partial[4];
    int structure[2];
    unsigned noise_state;
} NativeVoice;
int native_released(const NativeVoice *voice);
void native_prepare(NativeVoice *voice,const Project *project,int id,int key,float velocity,int onset,unsigned seed);
float native_sample(NativeVoice *v,float bend,int gate,float *side,float *delay_line);
