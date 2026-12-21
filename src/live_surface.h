#pragma once
#include "interface.h"

enum { SURFACE_IDLE, SURFACE_LIVE, SURFACE_EQ, SURFACE_PARAMETER, SURFACE_ROLL, SURFACE_MIXER, SURFACE_ENVELOPE, SURFACE_DX_ENV, SURFACE_DRIVE, SURFACE_CURVE, SURFACE_CONTEXT, SURFACE_GRAIN, SURFACE_CAPTURE };
enum { PAD_FIRST = 1, PAD_LAST = 6, LIVE_XY, LIVE_FADER, LIVE_MODE, EQ_GRAPH, EQ_Q, PARAM_SLIDER, PARAM_PREV, PARAM_NEXT, EQ_PIN, SHOW_NOTES, MIX_LEVEL, MIX_PAN, MIX_SEND_A, MIX_SEND_B, MIX_SEND_C, MIX_SEND_D, MIX_MUTE, MIX_SOLO, MIX_ALL_SENDS, MIX_RESET, ENV_HANDLE, FX_GRAPH, FX_AMOUNT, OPEN_BANKS, MIX_BANK_A, MIX_BANK_E, MIX_BANK_I, GRAIN_SEEK, GRAIN_SIZE, GRAIN_SCAN, GRAIN_SCATTER, GRAIN_WAV, GRAIN_MIC, GRAIN_RECORD, GRAIN_FREEZE, GRAIN_PLAY, TAKE_KEEP, TAKE_CANCEL };
typedef struct {
    SDL_Rect pads[6], xy, fader, mode, graph, slider, prev, next, strips[6], banks[3], grain_wave, grain_sliders[3], grain_buttons[5], take[2], mute, solo, reset_mix, all_sends, envelope;
} SurfaceLayout;

SurfaceLayout surface_layout(int height);
int surface_page(void);
typedef struct {
    Insert *device;
    uint8_t *model,*bias;
    CreativeFx *curve;
} SurfaceFx;
SurfaceFx surface_fx(void);
uint8_t *surface_dx_envelope(void);
void dx_points(SDL_Rect r,const uint8_t *eg,SDL_Point points[5]);
void envelope_points(SDL_Rect box,const Patch *patch,SDL_Point points[5]);
int surface_touch(Uint32 type, SDL_TouchID device_id, SDL_FingerID finger,
                  int x, int y, const SurfaceLayout *layout, int page);
void surface_cancel(void);
void surface_validate(void);
int surface_pad_held(void);
int surface_has_contacts(void);
int surface_check(void);
int surface_render_check(int width,int height,int dual);
int studio_slider(int *value, int *low, int *high, int set, int next);
void live_pad_down(int key, unsigned owner);
void live_pad_up(int key, unsigned owner);
extern const int live_keys[6];
int compact_live_view(void);
int surface_available(void);
void open_touch_window(void);
int handle_surface_event(const SDL_TouchFingerEvent *event);
void draw_touch_window(const Meter *meter);

typedef struct { int channel, slot, band; } SurfaceEq;
SurfaceEq surface_eq(void);
int surface_is_pinned(void);
int companion_active(void);
int internal_display_focus(Uint32 from_id);
void surface_unpin(void);
void surface_replace_slot(FxSlot *slot);
