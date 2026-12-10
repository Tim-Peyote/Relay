#pragma once
#include "interface.h"

typedef struct {
    SDL_Rect grid,velocity,zoom,live,details,tracker,commands[6];
    int first,columns,rows,base,length,kit,single,model;
} RollGrid;
RollGrid roll_grid(int height);
int roll_lane_note(const RollGrid *grid,int lane);
int roll_voice(int row,int note);
int roll_touch_event(const SDL_TouchFingerEvent *f,int x,int y,int height);
int roll_same_lanes(int step);
int roll_gesture_active(void);
void roll_cancel_gesture(void);
void roll_validate_gesture(void);
int roll_gesture_length(int *row,int *note);
void roll_set_note(int row,int pitch,int duration,int erase);
int roll_move_note(int from,int pitch,int to,int target);
void set_voice_velocity(int row,int voice,int value);
void roll_set_velocity(int row,int pitch,int value);
int roll_display_velocity(int row,int voice);
int roll_note_velocity(int row,int voice);
void surface_show_notes(int enabled);
