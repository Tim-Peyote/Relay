#pragma once
#include "interface.h"
#include "time_fx.h"
typedef struct {
    const char *label;
    uint8_t *value;
    int max, format, index;
} Knob;
enum { K_LFO_RATE,K_PERCENT,K_EFFECT,K_BAND_FREQ,K_BAND_GAIN,K_Q,K_DIV,K_TRACK,K_BOOL,K_INPUT,K_FIELD,K_BAND,K_MS,K_SEND,K_TIME_MODEL,K_FX_PRESET,K_ECHO_DIV,K_RT60,K_ECHO_CLOCK,K_ECHO_MS,K_QUARTER_DB,K_CEILING,K_LIMIT_RELEASE,K_COMP_ATTACK,K_SIDECHAIN,K_TRIM,K_POLARITY,K_ESS_FREQ,K_KEY_LEVEL,K_ESS_RANGE,K_ESS_RELEASE,K_PITCH,K_CENTS,K_WINDOW,K_SHAPE_TARGET,K_TRIGGER,K_CYCLE,K_POINT,K_KEY_HP,K_DRIVE_MODEL,K_COMP_MODEL,K_REMOVE_EFFECT };
extern const int engine_order[ENGINES];
int engine_selection(void);
void instrument_editor_open(void);
int has_native_library(int engine);
void remember_bank_program(void);
int shown_presets(int engine,int *ids);
int bank_cursor(const int *ids,int count);
FxSlot *edit_slot(void);
const char *device_label(int type,int bus);
int studio_rows(void);
int studio_selected_row(void);
int studio_row_slot(int row);
int instrument_section(void);
const char *studio_row(int row,char *buf,int cap);
int studio_knobs(Knob *out);
int surface_parameter_action(Knob knob);
void knob_text(Knob k,char *buf,int cap);
uint8_t *send_amount(int track,int bus);
const char *mix_parameter(int i);

TimeView current_time_fx(void);
int picker_device(int choice,int bus);

typedef struct {
    const char *title;
    int count, selected;
} FxChoices;
FxChoices fx_choices(int models);
const char *fx_choice_name(int models,int index);
