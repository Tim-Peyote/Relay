#pragma once
#include "relay.h"

/* The three stored controls are division/feedback/tone for delay and
   decay/size/damping for reverb. Routing and wet levels belong to the rack. */
enum { TIME_ECHO, TIME_STEREO, TIME_SPACE };
enum { CLEAN_ECHO, BUCKET_ECHO, TAPE_ECHO, HEAD_ECHO, ECHO_MODELS };
enum { ROOM_SPACE, HALL_SPACE, PLATE_SPACE, SPRING_SPACE, CHAMBER_SPACE, SPACE_MODELS };
typedef struct {
    const char *name;
    uint8_t first, second, third;
} TimePreset;
typedef struct {
    int family;
    uint8_t *model, *first, *second, *third;
    TimeModel *settings;
} TimeView;
int first_stereo_modulation(const Project *p,int track);
float modulation_hz(int type,int dial);
const char *time_model_name(int family,int model);
TimeView time_view(Project *p,int channel,int slot,int bus);
int time_preset_index(TimeView view);
const TimePreset *time_preset(int family,int model,int i);
void time_load(TimeView view,int i);

static inline float echo_ms(int dial) {return 10.f+.199f*dial*dial;}
