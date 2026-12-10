#pragma once
#include "relay.h"
enum { BROWSE_PROJECT, BROWSE_SAMPLE, BROWSE_WTA, BROWSE_WTB, BROWSE_DX, BROWSE_TEMPLATE, BROWSE_DELETED, BROWSE_DRAFT };
typedef struct {
    char name[256];
    int dir;
} Entry;
extern Entry *entries;
extern int nentries, entry_index, browse_kind, browse_sd;
extern char browdir[512];
int browser_start(int kind, int sd);
int browser_instrument(int engine);
int browser_enter(void);
int browser_parent(void);
int browser_path(char *buf, int cap);
void drop_samples_after(int keep);
int ingest_wav(const char *file);
int read_pack(const char *folder, Project *out);
extern char library_slots[32][21];
void library_refresh(void);
extern int local_demo_count;
void refresh_local_demos(void);
DemoInfo library_demo_info(int index);
const char *library_demo_path(int index,char *buf,size_t cap);
int library_load_demo(Project *out,int index);
void start_live_draft(const Project *p,int slot);
int finish_live_draft(void);
typedef struct { uint16_t tracks[SCENES]; int clips; } LibraryPatternMap;
extern LibraryPatternMap library_patterns[32];
extern int project_slots[32], project_count;
extern int library_bpm[32], has_deleted, has_drafts;
int available_slot(void);
int trash_project(int slot);
int trash_selected_draft(void);
int restore_selected_project(void);
int purge_selected_project(void);
int save_template(Project *snapshot, const char *name);
int remove_selected_template(void);
