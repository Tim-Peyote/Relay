#include "relay.h"
#include <stdio.h>
#include <string.h>

// The clip bank and song chain belong to an individual performance.
void clear_performance(Project *p) {
    memset(p->clip_state, 0, sizeof p->clip_state);
    memset(p->clip, 0, sizeof p->clip);
    memset(p->chord, 0, sizeof p->chord);
    memset(p->timing, 0, sizeof p->timing);
    memset(p->chord_velocity, 0, sizeof p->chord_velocity);
    memset(p->lengths, 0, sizeof p->lengths);
    memset(p->scene_name, 0, sizeof p->scene_name);
    p->arrange = 0;
    p->order_length = 1;
    for (int i = 0; i < 32; i++) {
        p->bars[i] = 1;
        p->order[i] = i % SCENES;
    }
    for (int t = 0; t < TRACKS; t++) {
        for (int s = 0; s < SCENES; s++)
            p->clip[s][t].patch = p->track[t].patch;
    }
}

static void starter_levels(Project *p) {
    static const uint8_t level[ENGINES]={
        [ANALOG]=54,[FM]=54,[WAVE]=57,[PLUCK]=63,[KICK]=50,[SNARE]=64,[HAT]=70,
        [SAMPLE]=60,[DX]=48,[VECTOR]=60,[KIT]=54,[GRANULAR]=61,[CHIP]=56,[LADDER]=55
    };
    for(int id=0;id<PATCHES;id++) if(patch_preset(p,id)<0)
        p->output_trim[id]=level[p->patch[id].type]?level[p->patch[id].type]:48;
}

void new_empty_project(Project *p) {
    blank(p);
    clear_performance(p);
    load_preset(p,21,0);load_preset(p,22,3);
    p->patch[12].type=DX;p->patch[13].type=VECTOR;p->patch[14].type=GRANULAR;
    for(int k=0;k<KIT_COUNT;k++) {
        p->patch[15+k]=(Patch){KIT,52,40,0,24,15,12,90,10,0,""};
        p->kit[15+k]=k;
    }
    starter_levels(p);
    snprintf(p->patch[11].sample,sizeof p->patch[11].sample,"%s",factory_sources[0]);
}
