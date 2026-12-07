#pragma once
#include <stddef.h>

enum { PREF_THEME, PREF_LANGUAGE, PREF_AUTO, PREF_CHECK, PREF_COUNT };
extern int relay_language, automatic_updates;
extern const char *const preference_names[PREF_COUNT];
const char *preference_option(int key,int option);
int preference_current(int key);
void settings_open(void);
void preference_apply(int key,int option);
void settings_input(int key);
void settings_load(void);
int settings_change(int key,int next);
const char *offered_version(void);
void settings_accept(void);
void settings_check(int automatic);
int settings_poll(void);
void settings_stop(void);
const char *update_status(void);
void settings_boot_init(void);
void settings_boot_ready(void);
const char *relay_asset(const char *relative,char *path,size_t cap);
const char *tr(const char *english);
int next_glyph(const unsigned char **text);
