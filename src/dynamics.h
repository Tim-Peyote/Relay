#pragma once
#include <math.h>
#include "relay.h"

/* Steady-state gain for a hard-knee compressor with a ratio in dB. */
static inline float compression_gain(float level, int amount, int character) {
    float threshold = .58f - .0054f * amount;
    float inverse_ratio = 1.f / (1.f + .1f * character);
    return level <= threshold ? 1.f : powf(threshold / level, 1.f - inverse_ratio);
}

typedef struct {float input, ceiling, release;} PeakCoeffs;
static inline float quarter_db_gain(int steps) {return exp2f(steps*.25f/6.020599913f);}
static inline float comp_attack_ms(int dial) {return (1.f/.045f-1.f)*1000.f/SR+.02f*dial*dial;}
static inline float peak_release_ms(int dial) {return (199.f+2.f*dial*dial)*1000.f/SR;}
static inline PeakCoeffs peak_coeffs(PeakSettings p) {
    /* The original safety ceiling and release are exact at the migrated defaults. */
    float ceiling=p.ceiling==231?.95f:exp2f(((int)p.ceiling-240)*.05f/6.020599913f);
    return (PeakCoeffs){quarter_db_gain(p.input),ceiling,1.f/(200.f+2.f*p.release*p.release)};
}
static inline PeakCoeffs peak_interpolate(PeakCoeffs a,PeakCoeffs b,float x) {
    return (PeakCoeffs){a.input+x*(b.input-a.input),a.ceiling+x*(b.ceiling-a.ceiling),
                        a.release+x*(b.release-a.release)};
}
/* One envelope controls both channels. Instant downward gain bounds every sample. */
static inline float peak_gain(PeakCoeffs p,float *gain,float amplitude) {
    float driven=amplitude*p.input;
    float target=driven>p.ceiling?p.ceiling/driven:1.f;
    *gain=target<*gain?target:*gain+(target-*gain)*p.release;
    return p.input*(*gain);
}
float master_fx(float *out,int frames,float bpm,PeakCoeffs start,PeakCoeffs end);
