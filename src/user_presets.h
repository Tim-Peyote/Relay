#pragma once
#include "relay.h"
#include "factory_cues.h"

void user_index(int engine);
int user_count(void);
const char *user_name(int row);
int user_find(const char *name);
int user_select(int engine,int row);
const Project *user_model(void);
const int16_t *user_audio(void);
void user_apply(Project *p,int id);
int user_store(const Project *p,int id,const char *name,int replace);
int render_user_file(const char *path,const char *sample_path);
const CueTrace *user_trace(void);
int user_remove(int engine,const char *name);
int preset_pinned(int id);
void read_pins(void);
int toggle_pin(int id);
int browser_presets(int engine,int *ids);
