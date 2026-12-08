#include "relay.h"

const char *const kit_names[KIT_COUNT] = {"Relay", "606", "707", "808", "909", "Linn", "User WAV"};
const int drumnotes[] = {36,38,39,37,41,45,42,46,49};
const char *const drumlabels[] = {"Kick","Snare","Clap","Rim","Low tom","Mid tom","Closed hat","Open hat","Crash"};
extern const int16_t relay_drum_pcm[];

enum {
#define DRUM(name,start,frames) name,
#include "../vendor/drums/machines.inc"
#undef DRUM
    HIT_COUNT
};
static const struct {unsigned offset,length;} hits[HIT_COUNT]={
#define DRUM(name,start,frames) [name]={start,frames},
#include "../vendor/drums/machines.inc"
#undef DRUM
};
const char *kit_pad_label(int kit,int pad) {
    if(kit==1) {
        if(pad==2) return "808 clap";
        if(pad==3) return "808 rim";
        if(pad==5) return "High tom";
        if(pad==8) return "Cymbal";
    }
    return drumlabels[pad];
}
int kit_pad_index(int note) {
    for(int i=0;i<9;i++) if(drumnotes[i]==note) return i;
    switch(note) {
    case 35: return 0;
    case 40: return 1;
    case 50: case 62: case 63: return 5;
    case 64: return 4;
    case 51: return 8;
    case 54: case 56: case 69: case 70: case 75: return 3;
    default: return note<40?0:note<48?5:8;
    }
}
typedef struct { uint8_t note,hit; const char *name; } ExtraHit;
static const ExtraHit extras[KIT_COUNT][7]={
    [2]={{35,H707_KICK2,"Kick 2"},{40,H707_SNARE2,"Snare 2"},{50,H707_HIGH,"High tom"},
         {51,H707_RIDE,"Ride"},{54,H707_TAMB,"Tambourine"},{56,H707_BELL,"Cowbell"}},
    [3]={{50,H808_HIGH,"High tom"},{56,H808_BELL,"Cowbell"},{62,H808_HCONGA,"Hi conga"},
         {63,H808_MCONGA,"Mid conga"},{64,H808_LCONGA,"Low conga"},{70,H808_MARACAS,"Maracas"},{75,H808_CLAVES,"Claves"}},
    [4]={{50,H909_HIGH,"High tom"},{51,H909_RIDE,"Ride"}},
    [5]={{50,HLINN_HIGH,"High tom"},{51,HLINN_RIDE,"Ride"},{54,HLINN_TAMB,"Tambourine"},
         {56,HLINN_BELL,"Cowbell"},{69,HLINN_CABASA,"Cabasa"}}
};
static const uint8_t extra_count[KIT_COUNT]={0,0,6,7,2,5};
int kit_rows(int kit) { return 9+extra_count[kit]; }
int kit_row_note(int kit,int row) {
    return row<9?drumnotes[row]:extras[kit][row-9].note;
}
const char *kit_row_name(int kit,int row) {
    return row<9?kit_pad_label(kit,row):extras[kit][row-9].name;
}
int kit_note_row(int kit,int note) {
    for(int row=0;row<kit_rows(kit);row++) if(kit_row_note(kit,row)==note) return row;
    return 0;
}
const int16_t *kit_voice(int kit,int note,int velocity,int decay,int *frames) {
    *frames=0;
    if(kit<1 || kit>=USER_KIT) return NULL;
    int pad=kit_pad_index(note), id=(kit-1)*9+pad;
    if(note!=drumnotes[pad]) {
        for(int i=0;i<extra_count[kit];i++) {
            if(extras[kit][i].note==note) {id=extras[kit][i].hit;break;}
        }
    } else if(kit==1 && velocity>=110) {
        static const int accent[]={H606_KICK_ACC,H606_SNARE_ACC,H606_CLAP,H606_RIM,H606_LOW_ACC,
                                   H606_MID_ACC,H606_CH_ACC,H606_OH_ACC,H606_CYM_ACC};
        id=accent[pad];
    } else if(kit==3 && pad==0) {
        if(decay<35) id=H808_KICK_SHORT;
        if(decay>=68) id=H808_KICK_LONG;
    }
    *frames=hits[id].length;
    return relay_drum_pcm+hits[id].offset;
}
const int16_t *kit_hit(int kit,int note,int *frames) {return kit_voice(kit,note,100,50,frames);}
