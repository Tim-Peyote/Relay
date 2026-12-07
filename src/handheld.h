#pragma once
#include <SDL.h>

enum HandheldModel { GENERIC_HANDHELD, BRICK_PRO, RG40XX_H, RG_CUBEXX, RG35XX_PLUS, RG_DS_PLUS };
extern int brick_controls;
extern enum HandheldModel handheld_model;
enum HandheldModel identify_handheld(const char *text);
const char *handheld_name(void);
void handheld_init(void);
const char *card_root(void);
const char *grain_root(int recordings);
int main_display_index(void);
int touch_display_index(void);
int mapped_button(int button);
int mapped_axis(int axis);

typedef struct {
    SDL_Joystick *joy;
    SDL_GameController *mapped;
    SDL_JoystickID id;
    int dpad_axes;
} HandheldPad;
void open_handheld_pad(HandheldPad *pad);
void close_handheld_pad(HandheldPad *pad);

void ds_back_open(void);
void ds_back_close(void);
int ds_back_poll(Uint32 now);
void controls_open(void);
void controls_close(void);
int controls_event(SDL_Event event);
int controls_tick(Uint32 now);
