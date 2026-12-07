#include "relay.h"
#include "time_fx.h"
#include <stdio.h>
#include <string.h>

/* Each demo opens as an ordinary unsaved project. These scores are rebuilt
   when opened, so saving or deleting a personal copy cannot alter the master. */
const DemoInfo demos[DEMO_COUNT]={
    {"Redline Ritual","Acid techno",142}, {"Afterimage FM","Night-drive synthwave",94},
    {"Iron Matinee","Darksynth",126}, {"Glass Canopy","Jungle",168}
};
typedef struct {const char *name,*preset;int level,pan,delay,space;} LaneSound;
static const LaneSound instruments[DEMO_COUNT][7]={
    {{"Drums","909 Motor City",82,50,0,4},{"Machine HH","Acid Open Hat",45,59,3,7},
     {"Acid line","Psy Saw 303",74,49,22,4},{"Dub stabs","House Drawbars",58,43,35,18},
     {"Siren","Three VCO Solo",60,53,22,11},{"Warehouse","Orchestra Freeze",42,60,8,35},
     {"Steel","SID Ring Anvil",46,38,23,11}},
    {{"Drums","Linn Night Drive",81,50,0,16},{"Soft metal","Bossa Shaker",48,61,3,12},
     {"Motor bass","101 Rubber Bass",77,50,0,4},{"Keybed","Studio Tines",61,43,19,23},
     {"Night lead","Square Whistle",65,53,25,16},{"Strings","PWM Ensemble",57,47,5,33},
     {"Top line","Crystal Index",47,68,31,21}},
    {{"Drums","707 Jack House",83,50,0,7},{"Ride","Detroit Ride",48,64,5,12},
     {"VCO bass","Taurus Pedal",78,50,2,1},{"Power stab","Rave Orchestra",62,42,12,16},
     {"Lead stack","Rave Octaves",65,53,16,11},{"Wire arp","Bridge Sitar",53,66,21,15},
     {"Iron clap","Gated Arena",51,49,0,23}},
    {{"Break cuts","Stab cut",78,50,0,9},{"Tops","Motorik Pedal",42,68,2,11},
     {"Reese","Reese Pair",76,50,0,2},{"Ninths","Studio Tines",55,43,19,22},
     {"Mallets","Kalimba Gourd",56,57,28,21},{"Air","Flute Constellation",47,52,9,38},
     {"Dub rim","Dub Rim Shell",49,35,42,15}}
};
/* A dot is a rest. Hex digits encode chromatic offsets above the bar root
   (slice numbers on a jungle break). Each phrase is a sixteenth-note bar. */
typedef struct {
    const char *drums[2],*hats,*bass[2],*hook[2],*answer;
    int root, progression[4],third[4],seventh[4];
    const char *sections[6];
    uint8_t active[6],bars[6];
} Score;
static const Score score[DEMO_COUNT]={
    {{"k...c...k...c.k.","k...c.k.k...c.sc"},"..o...o...o...ox",
     {".0.0..70.0.3..A.",".0.0..C..70.3.1."},{"C..7...A..3..1..","..C.7..3..1...7."},"...7..A......3..",
     38,{0,0,3,-2},{3,3,3,3},{10,10,10,10},{"Ignition","Pressure","Signal","Cutout","Redline","Runout"},
     {0x0f,0x4f,0x5f,0x34,0x7f,0x47},{4,4,4,2,8,2}},
    {{"k...s...k.k.s...","k..ks.....k.s..g"},"h.h.h.ohh.h.h.oh",
     {"0...0..7..C.7...","0..7..C.7...A.7."},{"7.....A.C...A...","3...7..5....3..."},"...7.....C...A..",
     42,{0,-5,3,-2},{3,3,4,4},{10,10,11,10},{"Streetlit","Mirrors","Overpass","Coast","Last light","Dawn"},
     {0x2d,0x3f,0x7f,0x38,0x7f,0x2d},{4,4,8,4,8,4}},
    {{"k...s..kk.k.s...","k.k.s.k...k.s.ss"},"..o.h.o...o.h.hh",
     {"0.0.7.00.3.0.A..","0.0.C.07..1.0.7."},{"C..7.3..1...7...","F..C.A..7.3..1.."},"07C7.7A7.37A7.3.",
     40,{0,1,-2,-5},{3,4,3,3},{10,11,10,10},{"The gate","Overdrive","Floodlit","Blackout","Full beam","Credits"},
     {0x2d,0x4f,0x7f,0x28,0x7f,0x55},{4,4,4,2,8,2}},
    {{"0.234.6789ABC.EF","0A.347.9A3.BC7F4"},"..h....hh..h..oh",
     {"0......7..0...A.","0..C.....7..3..."},{"7..A...C.....3..","..C..7....A..5.."},".......x.....x..",
     39,{0,5,-2,3},{3,3,4,4},{10,10,10,11},{"Canopy","Ghosts","Switch","Still air","Break run","Distant"},
     {0x2d,0x4f,0x7f,0x38,0x7f,0x29},{4,4,4,4,8,4}}
};
static void hit(Project *p,int scene,int t,int row,int note,int velocity,int duration) {
    Clip *c=&p->clip[scene][t];c->length=64;
    c->steps[row]=(Step){note,velocity,duration>1?96:77,100,1,0};
    if(duration>1) p->lengths[scene][t][row][0]=duration;
}
static int digit(char c) {return c>='A'?10+c-'A':c-'0';}
static void harmony(Project *p,int song_id,int sc,int lane,int row,int root,int third,int seventh,int length) {
    hit(p,sc,lane,row,root,82,length);
    uint8_t *notes=p->chord[sc][lane][row];
    notes[0]=root+third;notes[1]=root+7;notes[2]=root+(song_id==3?14:seventh);
    for(int j=0;j<3;j++) {
        p->chord_velocity[sc][lane][row][j]=78-5*j;
        p->lengths[sc][lane][row][j+1]=length;
    }
}
int make_demo(Project *p,int id) {
    if(id<0 || id>=DEMO_COUNT) return 0;
    const Score *s=&score[id];
    blank(p);
    snprintf(p->name,sizeof p->name,"%s",demos[id].name);
    p->bpm=demos[id].bpm;p->swing=(int[]){3,5,0,9}[id];
    p->order_length=6;p->arrange=1;
    p->master=(int[]){82,84,82,84}[id];
    p->delaytype=(int[]){PING,TAPE,DUCK,DUB}[id];p->division=id==3?2:3;
    p->feedback=(int[]){43,36,32,49}[id];p->bus_time[1].space=id==3?CHAMBER_SPACE:PLATE_SPACE;
    for(int t=0;t<7;t++) {
        const LaneSound *a=&instruments[id][t];int patch=preset_by_name(a->preset);
        if(patch<0) return 0;
        load_preset(p,t,patch);
        snprintf(p->lane_name[t],sizeof p->lane_name[t],"%s",a->name);
        p->track[t].level=a->level;p->track[t].pan=a->pan;
        p->track[t].aux[0]=a->delay;p->track[t].aux[1]=a->space;
        p->track_color[t]=(int[]){1,1,2,3,4,5,6}[t];
    }
    if(id==1) p->rack[5][0].device=(Insert){CHORUS,39,29};
    if(id==2) p->rack[2][0].device=(Insert){DRIVE,37,29};
    if(id==3) {
        strcpy(p->patch[0].sample,"Factory/Relay spring break.wav");
        p->sample_edit[0]=SAMPLE_EDIT_DEFAULT;p->sample_edit[0].mode=SAMPLE_SLICES;p->sample_edit[0].slices=3;
        p->patch[0].sample_start=0;p->sample_opts[0].end=100;p->sample_opts[0].root=60;
        p->patch[0].cutoff=97;p->patch[0].resonance=4;p->patch[0].sustain=100;p->output_trim[0]=57;
        mark_preset_edit(p,0);
    }
    for(int sc=0;sc<6;sc++) {
        snprintf(p->scene_name[sc],sizeof p->scene_name[sc],"%s",s->sections[sc]);
        p->order[sc]=sc;p->bars[sc]=s->bars[sc];
        for(int bar=0;bar<4;bar++) {
            int alt=(bar==3 || (sc==4 && bar==1)),degree=id==0 && sc<2?0:bar;
            int root=s->root+s->progression[degree];
            for(int step=0;step<16;step++) {
                int row=bar*16+step,accent=step%4==0?109:step%2?78:94;
                char drum=s->drums[alt][step],hat=s->hats[step],bass=s->bass[alt][step];
                char lead=s->hook[(bar+sc)%2][step],answer=s->answer[step];
                int active=s->active[sc];
                if((active&1) && drum!='.') {
                    int note=id==3?60+digit(drum):drum=='k'?36:drum=='c'?39:38;
                    hit(p,sc,0,row,note,drum=='g'?55:step%4==0?114:89,1);
                }
                if((active&2) && hat!='.') hit(p,sc,1,row,hat=='o'?79:73,hat=='x'?61:accent-9,1);
                if((active&4) && bass!='.') {
                    hit(p,sc,2,row,root+digit(bass),accent,id==1 || id==3?2:1);
                    if(id==0 && step<15 && s->bass[alt][step+1]!='.') p->clip[sc][2].steps[row].gate=100;
                }
                int chord=id==0?(step==3 || step==11):id==2?(step==0 || (alt && step==10)):
                    (step==0 || (bar%2 && step==10));
                if((active&8) && chord)
                    harmony(p,id,sc,3,row,root+12,s->third[degree],s->seventh[degree],id==0?1:id==2?2:6);
                if((active&16) && lead!='.') hit(p,sc,4,row,root+24+digit(lead),accent,id==1?4:2);
                if(active&32) {
                    if(id==2 && answer!='.') hit(p,sc,5,row,root+24+digit(answer),accent-11,1);
                    else if(id!=2 && step==0)
                        harmony(p,id,sc,5,row,root+24,s->third[degree],s->seventh[degree],14);
                }
                if((active&64) && (id==2 || answer!='.')) {
                    if(id==2) {if(step==4 || step==12 || (alt && step==15)) hit(p,sc,6,row,50,104,1);}
                    else hit(p,sc,6,row,id==3?52:root+24+digit(answer),accent-10,2);
                }
            }
        }
    }
    return valid(p);
}
