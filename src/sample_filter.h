#ifndef RELAY_SAMPLE_FILTER_H
#define RELAY_SAMPLE_FILTER_H
#include "relay.h"

enum { SAMPLE_PHASES=96, SAMPLE_TAPS=40 };
typedef struct {
    const SampleLevel *level;
    int scale, band;
    float inverse_speed;
} SampleFilter;

int prepare_sample_levels(Sample *sample);
void init_sample_filter(void);
SampleFilter sample_filter(const Sample *sample,float rate,int lo,int hi);
float filtered_pcm(const Sample *sample,SampleFilter filter,int side,double position,
                   int lo,int hi,int wrap);
#endif
