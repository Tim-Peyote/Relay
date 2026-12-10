#pragma once
#include "relay.h"

typedef struct {
    const char *name;
    uint8_t target, division, depth, points[8];
} CurvePreset;

const char *curve_target_name(int target);
const char *curve_cycle_name(int division);
int curve_preset_count(void);
const CurvePreset *curve_preset(int index);
int curve_preset_index(const CreativeFx *fx);
void curve_load(CreativeFx *fx,int index);
