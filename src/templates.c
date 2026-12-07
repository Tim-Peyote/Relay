#include "settings.h"
#include "relay.h"
#include <stdio.h>
#include <string.h>

const TemplateInfo templates[NTEMPLATES] = {
    [SETUP_DNB] = {"Drum and Bass", "Chopped break / Reese / plate", .bpm=174},
    [SETUP_LIQUID] = {"Liquid DnB", "Brush cuts / FM piano / chamber", .bpm=172},
    [SETUP_BIG_BEAT] = {"Big Beat", "Room break / acid riff / drive", .bpm=136},
    [SETUP_EMPTY] = {"Empty Session", "Start from scratch", 112, 0, PING, 3, 45, 65},
    [SETUP_TECHNO] = {"Techno", "Driven kick / dub chords / tape", 134, 4, TAPE, 3, 46, 42},
    [SETUP_TRANCE] = {"Trance", "Wide saws / pluck / ducked echo", 138, 0, DUCK, 3, 51, 75},
    [SETUP_PSYTRANCE] = {"Psytrance", "Short bass / acid / stereo taps", 146, 0, PING, 2, 38, 47},
    [SETUP_DEEP_HOUSE] = {"Deep House", "FM keys / organ / warm dub send", 122, 23, DUB, 3, 43, 62},
};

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

enum { THUD, PUNCH, SNAP, TICK, OPEN, DRUMS, SUB, ROLLING, ACID, STAB, SAWS, PICK,
       PAD, EP, ORGAN, METAL, AIR, VOX, BELL };
static const Patch voices[] = {
    [THUD] = {KICK, 58, 42, 0, 35, 4, 10, 82, 7, 0, ""},
    [PUNCH] = {KICK, 78, 23, 0, 19, 2, 6, 88, 8, 0, ""},
    [SNAP] = {SNARE, 67, 76, 0, 21, 6, 12, 89, 9, 0, ""},
    [TICK] = {HAT, 72, 21, 0, 8, 3, 5, 96, 6, 0, ""},
    [OPEN] = {HAT, 83, 67, 0, 34, 15, 19, 92, 10, 0, ""},
    [DRUMS] = {KIT, 52, 40, 0, 24, 15, 12, 90, 10, 0, ""},
    [SUB] = {WAVE, 8, 16, 1, 27, 73, 11, 48, 8, 0, ""},
    [ROLLING] = {ANALOG, 30, 8, 0, 11, 15, 5, 48, 29, 0, ""},
    [ACID] = {ANALOG, 37, 16, 0, 28, 28, 12, 62, 70, 0, ""},
    [STAB] = {ANALOG, 49, 46, 1, 26, 21, 21, 63, 32, 0, ""},
    [SAWS] = {VECTOR, 64, 22, 3, 37, 76, 33, 86, 14, 0, ""},
    [PICK] = {PLUCK, 58, 38, 0, 26, 26, 18, 79, 17, 0, ""},
    [PAD] = {VECTOR, 42, 57, 35, 51, 70, 51, 70, 13, 0, ""},
    [EP] = {DX, 42, 27, 0, 35, 48, 26, 83, 14, 0, ""},
    [ORGAN] = {DX, 36, 20, 1, 16, 90, 11, 76, 11, 0, ""},
    [METAL] = {FM, 74, 83, 0, 16, 7, 13, 91, 22, 0, ""},
    [AIR] = {WAVE, 89, 64, 27, 45, 45, 52, 81, 24, 0, ""},
    [VOX] = {SAMPLE, 96, 50, 0, 20, 100, 12, 98, 4, 0, ""},
    [BELL] = {FM, 54, 69, 0, 42, 18, 32, 88, 12, 0, ""}
};
typedef struct {
    const char *name;
    unsigned char voice, level, pan, echo, reverb;
} Channel;
static const Channel layouts[][TRACKS] = {
    [SETUP_TECHNO] = {{"Kick",THUD,78,50,0,0},{"Clap",SNAP,56,50,3,18},{"Hat",TICK,47,43,0,6},
     {"Sub",SUB,66,50,0,0},{"Dub chord",STAB,53,47,42,28},{"Rim FM",METAL,44,62,21,14},
     {"Ride",OPEN,40,58,3,15},{"Acid",ACID,48,48,16,6},{"Perc",DRUMS,45,38,9,12},
     {"Drone",PAD,35,50,18,41},{"Noise",AIR,34,64,26,33},{"Sample",VOX,50,50,12,20}},
    [SETUP_TRANCE] = {{"Kick",PUNCH,78,50,0,0},{"Clap",SNAP,54,50,4,26},{"Hat",TICK,45,43,0,8},
     {"Off bass",ROLLING,65,50,0,0},{"Saw lead",SAWS,54,50,28,30},{"Arp",PICK,49,58,40,21},
     {"Wide pad",PAD,40,50,15,48},{"Sub",SUB,49,50,0,0},{"Ride",OPEN,40,61,6,18},
     {"Bell",BELL,42,35,34,31},{"Uplift",AIR,35,56,22,41},{"Vocal",VOX,52,50,24,29}},
    [SETUP_PSYTRANCE] = {{"Kick",PUNCH,78,50,0,0},{"Snare",SNAP,54,50,1,11},{"Tick",TICK,44,42,1,4},
     {"Roll bass",ROLLING,68,50,0,0},{"Acid",ACID,53,50,20,8},{"FM squelch",METAL,48,56,31,9},
     {"Pluck",PICK,45,38,28,14},{"Open hat",OPEN,41,62,3,10},{"Perc",DRUMS,44,45,9,9},
     {"Formant",BELL,40,60,37,17},{"Mist",AIR,33,50,17,40},{"FX sample",VOX,46,50,29,24}},
    [SETUP_DEEP_HOUSE] = {{"Soft kick",THUD,74,50,0,0},{"Clap",SNAP,54,52,4,21},{"Shuffle",TICK,43,41,3,11},
     {"Sub bass",SUB,66,50,0,0},{"FM keys",EP,55,48,16,27},{"Organ",ORGAN,50,54,22,18},
     {"Guitar",PICK,44,38,25,22},{"Air pad",PAD,37,51,13,36},{"Ride",OPEN,39,60,6,16},
     {"Perc",DRUMS,47,44,9,15},{"Chime",BELL,41,63,28,24},{"Vocal",VOX,51,50,19,25}}
};

/* These are starting patches for factory sets only. Project and user-template
   recall must preserve a musician's own width, envelope and MIDI mappings. */
static void starter_levels(Project *p) {
    static const uint8_t level[ENGINES]={
        [ANALOG]=54,[FM]=54,[WAVE]=57,[PLUCK]=63,[KICK]=50,[SNARE]=64,[HAT]=70,
        [SAMPLE]=60,[DX]=48,[VECTOR]=60,[KIT]=54,[GRANULAR]=61,[CHIP]=56,[LADDER]=55
    };
    for(int id=0;id<PATCHES;id++) if(patch_preset(p,id)<0)
        p->output_trim[id]=level[p->patch[id].type];
}
static void setup_performance(Project *p,int genre) {
    starter_levels(p);
    for(int t=0;t<TRACKS;t++) {
        int id=p->track[t].patch;
        const Patch *patch=&p->patch[id];
        PlaySettings *play=&p->play[id];
        ExpressionMap *map=&p->expression[id];
        if(patch->type==VECTOR) {
            int bass=p->mono[id];
            play->width=bass?24:genre==SETUP_LIQUID?78:62;
            map->pressure_target=EXPR_FILTER;map->pressure_depth=67;
            /* The Reese uses two static saws, with no alternate table frames. */
            int static_pair=p->sound[id].osc[0].frames==1 && p->sound[id].osc[1].frames==1;
            map->wheel_target=static_pair?EXPR_FILTER:EXPR_POSITION;
            if(!static_pair && patch_preset(p,id)<0) {play->wt_env=60;play->wt_decay=38;}
            mark_preset_edit(p,id);
        } else if(patch->type==LADDER && p->mono[id]) {
            play->legato=1;if(!p->articulation[id].acid_wave) play->glide=genre==SETUP_BIG_BEAT?24:18;
            mark_preset_edit(p,id);
        } else if(patch->type==GRANULAR) {
            p->sample_edit[id].stereo=1;
        }
    }
}
int make_template(Project *p, int id) {
    if (id < 0 || id >= NTEMPLATES) return 0;
    if (id >= SETUP_DNB) {
        char path[96];
        snprintf(path,sizeof path,"factory/templates/%s.rlt",templates[id].name);
        char full[4096];
        if (!read_file(relay_asset(path,full,sizeof full),p)) return 0;
        clear_performance(p);
        snprintf(p->name,sizeof p->name,"Untitled");
        setup_performance(p,id);
        return 1;
    }
    blank(p);
    clear_performance(p);
    load_preset(p,21,0); load_preset(p,22,3);
    p->patch[12].type = DX;
    p->patch[13].type = VECTOR;
    p->patch[14].type = GRANULAR;
    for (int k=0;k<KIT_COUNT;k++) {
        p->patch[15+k] = voices[DRUMS];
        p->kit[15+k] = k;
    }
    if (id == SETUP_EMPTY) {
        starter_levels(p);
        snprintf(p->patch[11].sample,sizeof p->patch[11].sample,"%s",factory_sources[0]);
        return 1;
    }
    const TemplateInfo *g = &templates[id];
    p->bpm = g->bpm;
    p->swing = g->swing;
    p->delaytype = g->delay;
    p->division = g->division;
    p->feedback = g->feedback;
    p->room = g->room;
    for (int t = 0; t < TRACKS; t++) {
        const Channel *c = &layouts[id][t];
        Track *tr = &p->track[t];
        Sound *s = &p->sound[t];
        p->patch[t] = voices[c->voice];
        if(c->voice==VOX)
            snprintf(p->patch[t].sample,sizeof p->patch[t].sample,"%s",factory_sources[4]);
        if (c->voice == DRUMS)
            p->kit[t] = id == SETUP_DEEP_HOUSE ? 2 : id == SETUP_PSYTRANCE ? 1 : 4;
        if (c->voice == ROLLING || c->voice == SUB || c->voice == ACID) p->mono[t] = 1;
        snprintf(p->lane_name[t], sizeof p->lane_name[t], "%s", c->name);
        tr->level = c->level;
        tr->pan = c->pan;
        tr->aux[0] = c->echo;
        tr->aux[1] = c->reverb;
        const char *factory_voice=NULL;
        if(c->voice==EP) factory_voice="Suitcase tine";
        if(c->voice==ACID) factory_voice=id==SETUP_PSYTRANCE?"Dry acid":"Rubber sequence";
        if(c->voice==PAD && id==SETUP_DEEP_HOUSE) factory_voice="Orbit pad";
        if(c->voice==PAD && id==SETUP_TRANCE) factory_voice="Polar choir";
        if(factory_voice) {
            int preset=preset_by_name(factory_voice);
            if(preset<0) return 0;
            load_preset(p,t,preset);
        } else if (c->voice == SAWS || c->voice == PAD) {
            s->unison = c->voice == SAWS ? 4 : 2;
            s->detune = c->voice == SAWS ? 48 : 31;
            s->lfo_rate = c->voice == SAWS ? 10 : 7;
            s->lfo_depth = c->voice == SAWS ? 15 : 41;
            s->sub = 0;
        }
        if (c->voice == ORGAN) {
            s->dx[134]=31;s->dx[135]=0;
            const int ratios[]={1,2,3,4,6,8};
            for(int op=0;op<6;op++) {
                uint8_t *o=s->dx+21*op;
                o[18]=ratios[op];o[16]=98-op*8;
                o[1]=85;o[5]=96;o[6]=96;o[3]=83;
            }
        }
    }
    if (id == SETUP_TECHNO) {
        p->rack[0][0].device = (Insert){DRIVE, 19, 23};
        p->rack[4][0].device = (Insert){CHORUS, 23, 18};
    } else if (id == SETUP_TRANCE) {
        p->rack[6][0].device = (Insert){CHORUS, 31, 21};
    } else if (id == SETUP_PSYTRANCE) {
        p->patch[3].cutoff = 44;
        p->patch[3].release = 3;
        p->rack[4][0].device = (Insert){DRIVE, 22, 20};
        p->rack[5][0].device = (Insert){PHASER, 38, 29};
    } else {
        p->rack[4][0].device = (Insert){TREMOLO, 19, 17};
        p->rack[5][0].device = (Insert){CHORUS, 27, 24};
    }
    setup_performance(p,id);
    return 1;
}
