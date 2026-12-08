#pragma once
#include <stdint.h>
typedef struct {
    int16_t *samples;
    unsigned frames, rate, loop_start, loop_end, root;
    float fine;
    int modeled;
} NativePCM;
enum { PCM_M1_DRUM = 256 };
void native_pcm_load(void);
const NativePCM *native_pcm_source(int model,int id);
float native_pcm_read(const NativePCM *wave,double *cursor,float ratio);
