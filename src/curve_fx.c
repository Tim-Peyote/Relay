#include "curve_fx.h"
#include <string.h>

static const CurvePreset bank[]={
    {"Pump",         CURVE_VOLUME, 3, 85,{  0, 12, 66, 95,100,100,100,100}},
    {"Deep pump",    CURVE_VOLUME, 3,100,{  0,  0,  9, 36, 73, 95,100,100}},
    {"Offbeat lift", CURVE_VOLUME, 3, 90,{ 12,  8, 24, 66,100, 98, 76, 35}},
    {"Trance gate",  CURVE_VOLUME, 4,100,{100,100,  0,  0,100,  0, 98,  0}},
    {"Soft tremolo", CURVE_VOLUME, 1, 62,{ 50, 85,100, 85, 50, 15,  0, 15}},
    {"Filter wobble",CURVE_LOWPASS,2,100,{ 18, 30, 59, 85, 96, 78, 47, 26}},
    {"Filter steps", CURVE_LOWPASS,5, 96,{ 32, 32, 69, 69, 46, 46, 91, 91}},
    {"High-pass rise",CURVE_HIGHPASS,6,96,{  0,  6, 14, 26, 42, 63, 81, 94}},
    {"Auto pan",     CURVE_PAN,    5, 86,{ 50, 85,100, 85, 50, 15,  0, 15}},
    {"Pan bounce",   CURVE_PAN,    4, 94,{  4,  4, 48, 96, 96, 52,  4, 50}},
    {"Drive pulse",  CURVE_DRIVE,  3, 70,{  0,  5, 32, 82,100, 75, 35,  8}},
    {"Bit cascade",  CURVE_CRUSH,  5, 90,{  0, 18, 18, 50, 50, 79,100, 12}},
    {"Beat repeat",  CURVE_REPEAT, 5,100,{  0,  0,  0,  0,100,100,100,  0}},
    {"Fill roll",    CURVE_REPEAT, 4, 95,{  0,  0,100,  0,  0,100,100,100}}
};

const char *curve_target_name(int target) {
    static const char *const names[CURVE_TARGETS]={"Volume","Low-pass","High-pass","Pan","Drive","Bit crush","Beat repeat"};
    return names[target];
}
const char *curve_cycle_name(int division) {
    static const char *const names[]={"1/16","1/8","1/8 dotted","1/4","1/2","1 bar","2 bars"};
    return names[division];
}
int curve_preset_count(void) {return (int)(sizeof bank/sizeof bank[0]);}
const CurvePreset *curve_preset(int index) {return &bank[index];}

int curve_preset_index(const CreativeFx *fx) {
    if(fx->trigger) return -1;
    for(int i=0;i<curve_preset_count();i++) {
        const CurvePreset *p=&bank[i];
        if(fx->target==p->target && fx->division==p->division && fx->depth==p->depth &&
           !memcmp(fx->points,p->points,sizeof p->points)) return i;
    }
    return -1;
}
void curve_load(CreativeFx *fx,int index) {
    const CurvePreset *p=&bank[index];
    fx->target=p->target;fx->division=p->division;fx->depth=p->depth;fx->trigger=0;
    memcpy(fx->points,p->points,sizeof p->points);
}
