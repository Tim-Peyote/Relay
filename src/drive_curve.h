#pragma once
#include <math.h>

static inline float shaper(float x) {
    return x / (1.f + fabsf(x));
}

static inline float drive_curve(float x,int circuit) {
    if(circuit==1) { /* anti-parallel diodes with unequal forward drops */
        float limit=x<0?.55f:.82f;
        return fminf(limit,fmaxf(-limit,x));
    }
    if(circuit==2) {
        float first=shaper(x+.24f)-.19354839f;
        return shaper(3.2f*first);
    }
    return shaper(x);
}

static inline float drive_gain(int amount) {return 1.f+.14f*amount;}

static inline float drive_transfer(float input,int amount,int character,int model) {
    float bias=(character-50)*.02f;
    float gain=drive_gain(amount)*(model?1+.03f*amount:1);
    return (drive_curve(input*gain+bias,model)-drive_curve(bias,model))*(1+.0025f*amount);
}
