#include <stdint.h>
#pragma once
enum { CUE_BINS=160, CUE_FRAMES=36864 };
typedef struct { unsigned char peak[CUE_BINS]; signed char cycle[CUE_BINS]; } CueTrace;
int make_factory_cues(void);
int read_factory_cues(void);
const CueTrace *factory_trace(int preset);
int play_factory_cue(int preset);
void stop_factory_cue(void);
void mix_factory_cue(float *stereo,int frames);

void cue_trace(const int16_t *pcm,CueTrace *trace);
int render_patch_cue(int16_t *take);
void play_user_cue(const int16_t *pcm);
