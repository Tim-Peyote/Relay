#include "relay.h"
#include "time_fx.h"
#include <stdio.h>
#include <string.h>

/* Original four-bar phrases. Pitches are concert MIDI notes and durations are
   in sixteenths. Keeping absolute pitches allows a melody to cross a chord
   change without being mechanically transposed with the bass. */
const DemoInfo demos[DEMO_COUNT]={
    {"Redline Ritual","Acid techno",142}, {"Afterimage FM","Night-drive synthwave",94},
    {"Iron Matinee","Darksynth",126}, {"Glass Canopy","Jungle",168}
};
enum { DRUMS, TOPS, BASS, KEYS, LEAD, BED, ANSWER, LANES };
typedef struct {const char *name,*preset;int level,pan,delay,space;} LaneSound;
static const LaneSound instruments[DEMO_COUNT][LANES]={
    {{"Kick","Warehouse 909",94,50,0,0},{"909 tops","909 Motor City",72,54,0,30},
     {"Acid line","Psy Saw 303",65,50,9,0},{"Dub keys","House Drawbars",58,42,62,32},
     {"Signal","Three VCO Solo",49,51,30,18},{"Air","Vox Humana",45,56,0,35},
     {"Rim throw","Drum Machine Rim",54,63,69,11}},
    {{"Linn","Linn Night Drive",87,50,0,16},{"Shaker","Bossa Shaker",47,62,0,10},
     {"Motor bass","101 Rubber Bass",73,50,0,0},{"Dyno keys","Studio Tines",61,43,14,24},
     {"Neon lead","Poly Brass 1-1",65,50,27,19},{"String bed","PWM Ensemble",49,56,0,33},
     {"Chimes","Kalimba Gourd",49,65,41,20}},
    {{"707","707 Jack House",91,50,0,9},{"Ride","Detroit Ride",48,61,0,10},
     {"VCO bass","Taurus Pedal",72,50,0,0},{"Brass hit","Rave Orchestra",56,42,9,26},
     {"Octaves","Rave Octaves",69,52,28,21},{"Wire","Phase Clavinet",49,65,33,13},
     {"Gate snare","Gated Arena",55,49,9,53}},
    {{"Break cuts","Stab cut",89,50,0,6},{"Pedal","Motorik Pedal",48,65,0,12},
     {"Reese","Reese Pair",73,50,0,0},{"Rhodes","Studio Tines",62,43,16,24},
     {"Reed","Vox Humana",58,52,37,28},{"Breath","Tape Flute Trio",43,62,0,42},
     {"Rim echo","Dub Rim Shell",53,37,73,23}}
};
typedef struct {uint8_t row,pitch,velocity,length;} Note;
static const Note acid[]={
    {2,38,113,1},{5,38,79,1},{7,50,108,2},{11,41,84,1},{14,38,96,1},
    {18,38,111,1},{21,38,76,1},{23,50,106,2},{29,45,91,1},
    {34,38,112,1},{37,38,78,1},{39,50,110,2},{43,41,86,1},{46,36,99,1},
    {50,38,114,1},{53,45,83,1},{55,50,109,2},{59,48,90,1},{62,41,94,1}
};
static const Note motor[]={
    {0,42,106,3},{6,42,89,2},{10,49,94,2},{14,42,79,1},
    {16,38,107,4},{23,45,93,2},{27,38,88,2},{30,49,73,1},
    {32,45,104,4},{38,45,86,2},{42,52,91,3},{47,44,74,1},
    {48,40,107,4},{54,40,89,2},{59,47,94,2},{62,44,84,1}
};
static const Note iron[]={
    {2,40,106,2},{6,40,90,1},{9,47,101,2},{14,40,83,1},
    {18,40,106,2},{22,40,91,1},{25,47,98,2},{30,43,86,1},
    {34,36,109,2},{38,36,92,1},{41,43,100,2},{46,43,79,1},
    {50,38,106,2},{54,38,92,1},{57,45,100,2},{62,39,88,1}
};
static const Note jungle[]={
    {2,38,110,7},{11,45,87,3},{17,34,105,6},{26,41,93,4},
    {33,43,107,8},{44,38,84,2},{50,33,107,6},{58,45,93,3},{63,37,77,1}
};
static const Note alarm[]={{0,74,103,3},{10,72,81,1},{24,69,89,2},{32,74,104,4},{58,77,89,3}};
static const Note neon[]={{2,73,99,6},{10,71,82,2},{13,69,92,4},{22,66,97,5},{30,69,79,2},
    {34,73,101,6},{42,76,91,3},{47,73,78,2},{52,71,97,6},{60,68,85,3}};
static const Note octaves[]={{0,64,106,3},{6,67,86,2},{10,71,99,5},{20,69,88,3},{26,67,91,4},
    {32,64,104,3},{38,67,84,2},{42,72,103,5},{52,69,92,3},{58,66,85,3}};
static const Note reed[]={{3,69,94,7},{12,65,80,3},{20,69,92,5},{28,72,79,3},
    {35,70,95,6},{44,67,84,3},{52,64,90,5},{61,61,79,2}};
typedef struct {const Note *data;int count;} Phrase;
#define PHRASE(a) {a,sizeof(a)/sizeof(*(a))}
static const Phrase bass_lines[]={PHRASE(acid),PHRASE(motor),PHRASE(iron),PHRASE(jungle)};
static const Phrase hooks[]={PHRASE(alarm),PHRASE(neon),PHRASE(octaves),PHRASE(reed)};
/* Upper voices only. The bass supplies the root; each column can move
   independently and common tones stay in the same register. */
static const uint8_t chords[DEMO_COUNT][4][3]={
    {{65,69,76},{65,69,76},{65,69,74},{64,67,72}},
    {{57,61,68},{57,61,66},{59,61,64},{56,59,66}},
    {{55,59,64},{55,59,64},{55,60,64},{54,57,62}},
    {{53,60,64},{53,57,62},{53,58,62},{55,61,64}}
};
typedef struct {const char *name;uint8_t bars,lanes;} Section;
/* Bit order follows the seven mixer channels: drums through answer. */
static const Section arrangements[DEMO_COUNT][6]={
    {{"Ignition",4,0x0b},{"Pressure",8,0x0f},{"Signal",4,0x57},{"Cutout",4,0x2c},{"Redline",8,0x5f},{"Runout",4,0x4b}},
    {{"Streetlit",4,0x29},{"Mirrors",8,0x0f},{"Overpass",8,0x37},{"Coast",4,0x68},{"Last light",8,0x7f},{"Dawn",4,0x29}},
    {{"The gate",4,0x2d},{"Overdrive",8,0x0f},{"Floodlit",4,0x57},{"Blackout",4,0x28},{"Full beam",8,0x7f},{"Credits",4,0x19}},
    {{"Canopy",4,0x29},{"Ghosts",8,0x0f},{"Switch",4,0x57},{"Still air",4,0x38},{"Break run",8,0x5f},{"Distant",4,0x69}}
};
static void hit(Project *p,int sc,int lane,int row,int note,int velocity,int length) {
    Clip *c=&p->clip[sc][lane];
    if(!c->length) c->length=64;
    c->steps[row]=(Step){note,velocity,length>1?96:73,100,1,0};
    p->lengths[sc][lane][row][0]=length>1?length:0;
}
static void phrase(Project *p,int sc,int lane,Phrase line) {
    for(int i=0;i<line.count;i++) {
        Note n=line.data[i];
        if(sc==5 && n.row>=48) continue;
        hit(p,sc,lane,n.row,n.pitch,n.velocity,n.length);
    }
}
static void chord(Project *p,int sc,int lane,int row,const uint8_t *notes,int count,int velocity,int length) {
    hit(p,sc,lane,row,notes[0],velocity,length);
    for(int j=1;j<count;j++) {
        p->chord[sc][lane][row][j-1]=notes[j];
        p->chord_velocity[sc][lane][row][j-1]=velocity-5*j;
        p->lengths[sc][lane][row][j]=length;
    }
}
static void drums(Project *p,int id,int sc,int bar,int active) {
    static const char *breaks[]={"0123456789ABCDEF","012345.789ABC.ED","0123456709ABCDEF","012345.789A.C7F4"};
    int fill=bar==3 && sc!=0 && sc!=5;
    for(int beat=0;beat<16;beat++) {
        int row=bar*16+beat;
        if(sc==5 && bar==3 && beat>0) break;
        if(active&1) {
            if(id==0 && beat%4==0) hit(p,sc,DRUMS,row,36,beat?114:120,1);
            if(id==1 || id==2) {
                int snare=beat==4 || beat==12;
                int kick=beat==0 || beat==8 || (beat==10 && (bar&1)) || (id==2 && (beat==6 || (fill && beat==14)));
                if(kick || snare) hit(p,sc,DRUMS,row,snare?38:36,snare?107:kick && beat%4?87:116,1);
                if(fill && beat==15) hit(p,sc,DRUMS,row,38,55,1);
            }
            if(id==3) {
                char c=breaks[sc==0?0:bar][beat];
                if(c!='.') {
                    int slice=c<='9'?c-'0':10+c-'A';
                    int ghost=slice==7 || slice==9 || slice==15;
                    int vel=(slice==0 || slice==4 || slice==12)?115:ghost?74:slice==3 || slice==10?102:88;
                    hit(p,sc,DRUMS,row,60+slice,vel,1);
                    p->clip[sc][DRUMS].steps[row].gate=100;
                    if(ghost) p->timing[sc][DRUMS][row]=1;
                }
            }
        }
        if(!(active&2)) continue;
        if(id==0) {
            if(beat==4 || beat==12) hit(p,sc,TOPS,row,39,beat==4?101:109,1);
            else if(beat%4==2) hit(p,sc,TOPS,row,sc>=2 && beat==14?46:42,beat==6?82:96,1);
            else if(fill && beat==15) hit(p,sc,TOPS,row,42,64,1);
        } else if(id==1 && beat%2==0) {
            hit(p,sc,TOPS,row,76,beat%4?86:57,1);
            p->timing[sc][TOPS][row]=beat%4?2:0;
        } else if(id==2 && (beat==2 || beat==10 || (fill && beat==14))) {
            hit(p,sc,TOPS,row,76,beat==2?88:69,1);
        } else if(id==3 && (beat==6 || beat==14 || (bar%2 && beat==3)))
            hit(p,sc,TOPS,row,76,beat==3?62:86,1);
    }
}
static void upper_parts(Project *p,int id,int sc,int bar,int active) {
    int r=bar*16;
    const uint8_t *notes=chords[id][bar];
    if(active&8) {
        if(id==0) {
            chord(p,sc,KEYS,r+(bar%2?7:3),notes,3,bar%2?76:88,1);
            if(bar==2) chord(p,sc,KEYS,r+13,notes,2,70,1);
        } else if(id==2) {
            if(bar==0 || bar==2 || (sc==3 && bar==3)) hit(p,sc,KEYS,r,notes[2]-12,102,3);
        } else {
            chord(p,sc,KEYS,r+(id==3?2:0),notes,3,sc==3?89:83,id==3?6:8);
            if((bar==1 || bar==3) && !(active&16)) chord(p,sc,KEYS,r+11,notes,2,68,2);
        }
    }
    if(active&32) {
        if(id==2) {
            /* The clav answers the lead during its held note. */
            hit(p,sc,BED,r+5,notes[0]+12,82,1);
            if(bar%2==0) hit(p,sc,BED,r+13,notes[1]+12,72,1);
        } else if(id==3) {
            if(!(bar%2)) hit(p,sc,BED,r+8,bar==0?77:74,77,10);
        } else {
            uint8_t pair[2]={notes[0]+12,notes[1]+12};
            chord(p,sc,BED,r+(sc==4?6:0),pair,2,sc==4?59:74,sc==4?7:13);
        }
    }
    if(active&64) {
        if(id==0 && (bar==1 || bar==3)) hit(p,sc,ANSWER,r+14,50,91,1);
        if(id==1 && bar%2) hit(p,sc,ANSWER,r+10,bar==1?78:76,69,2);
        if(id==2 && (bar==1 || bar==3)) hit(p,sc,ANSWER,r+12,50,94,1);
        if(id==3 && bar%2==0) hit(p,sc,ANSWER,r+14,50,86,1);
    }
}
/* Eight-bar sections get a second phrase and a turnaround before the next
   scene. Other sections keep their original four-bar loop for live launching. */
static void second_phrase(Project *p,int id,int sc,int active) {
    for(int t=0;t<LANES;t++) {
        Clip *c=&p->clip[sc][t];
        if(!c->length) continue;
        memcpy(c->steps+64,c->steps,64*sizeof(Step));
        memcpy(p->timing[sc][t]+64,p->timing[sc][t],64);
        memcpy(p->chord[sc][t]+64,p->chord[sc][t],sizeof p->chord[sc][t][0]*64);
        memcpy(p->chord_velocity[sc][t]+64,p->chord_velocity[sc][t],sizeof p->chord_velocity[sc][t][0]*64);
        memcpy(p->lengths[sc][t]+64,p->lengths[sc][t],sizeof p->lengths[sc][t][0]*64);
        c->length=128;
    }
    if(active&16) {
        static const Note endings[][3]={
            {{96,77,102,3},{106,74,85,2},{121,69,87,3}},
            {{98,76,101,6},{106,73,93,4},{116,68,95,6}},
            {{96,72,102,3},{106,67,99,5},{116,66,95,6}},
            {{99,74,96,7},{108,70,83,3},{116,64,92,5}}
        };
        /* Single-note lead: leave air around the final response. */
        memset(p->clip[sc][LEAD].steps+96,0,32*sizeof(Step));
        for(int i=0;i<3;i++) {
            Note n=endings[id][i];hit(p,sc,LEAD,n.row,n.pitch,n.velocity,n.length);
        }
    }
    static const int pickup[]={45,49,47,45};
    if(active&4) {
        for(int r=120;r<128;r++) p->clip[sc][BASS].steps[r]=(Step){0};
        hit(p,sc,BASS,122,pickup[id],82,2);
    }
    if(active&1) {
        if(id==0) p->clip[sc][DRUMS].steps[124]=(Step){0};
        else if(id==3) {
            hit(p,sc,DRUMS,123,67,69,1);hit(p,sc,DRUMS,124,72,113,1);
            hit(p,sc,DRUMS,126,69,70,1);
            p->clip[sc][DRUMS].steps[127]=(Step){0};
        } else {
            hit(p,sc,DRUMS,122,45,73,1);hit(p,sc,DRUMS,124,38,110,1);
            if(id==2) hit(p,sc,DRUMS,126,41,84,1);
        }
    }
}
static void resolve(Project *p,int id,int sc) {
    static const uint8_t endings[][3]={{62,65,69},{57,61,66},{52,59,64},{53,60,64}};
    if(id==2) hit(p,sc,KEYS,48,52,80,3);
    else chord(p,sc,KEYS,48,endings[id],id==0?2:3,76,id==0?2:7);
    if(id==3) hit(p,sc,BASS,48,38,81,4);
}
static void voices(Project *p,int id) {
    /* Make the bass transient leave room for the downbeat. Restrict harmonics
       and sustain according to the part, including the underlying generators. */
    Patch *bass=&p->patch[BASS],*lead=&p->patch[LEAD];
    if(id==0) {
        bass->cutoff=36;bass->resonance=69;bass->decay=29;p->articulation[BASS].acid_accent=73;
        p->bank[BASS].contour=72;p->play[BASS].glide=20;
        lead->cutoff=46;lead->attack=5;lead->release=18;
        p->bank[LEAD].level[1]=27;p->bank[LEAD].level[2]=0;p->bank[LEAD].fine[1]=55;
        p->patch[KEYS].release=9;p->patch[KEYS].cutoff=63;
    } else if(id==1) {
        bass->cutoff=43;bass->release=8;p->timbre[BASS].sub=23;
        lead->cutoff=61;lead->attack=7;lead->release=24;lead->shape=33;
        p->pwm_depth[LEAD]=18;p->play[LEAD].width=52;p->sound[LEAD].detune=39;
        p->patch[BED].attack=25;p->patch[BED].cutoff=48;p->play[BED].width=78;
        p->sound[KEYS].dx[16]=66;p->sound[KEYS].dx[2*21+16]=80;
    } else if(id==2) {
        p->bank[BASS].level[2]=18;p->bank[BASS].fine[1]=55;bass->release=9;
        bass->cutoff=50;p->bank[BASS].contour=58;
        Sound *s=&p->sound[LEAD];s->unison=3;s->detune=26;s->warp=9;s->blend=28;s->sub=0;
        lead->cutoff=60;lead->attack=4;lead->release=16;p->play[LEAD].width=52;
        p->patch[BED].release=8;p->patch[BED].cutoff=68;
    } else {
        p->sound[BASS].detune=37;p->sound[BASS].sub=12;p->play[BASS].width=0;
        bass->cutoff=47;bass->release=12;p->sound[BASS].lfo_depth=11;
        lead->attack=9;lead->release=31;lead->cutoff=63;p->timbre[LEAD].bend=14;
        p->articulation[LEAD].wave_motion=28;p->sound[KEYS].dx[16]=59;
        strcpy(p->patch[DRUMS].sample,"Factory/Relay spring break.wav");
        p->sample_edit[DRUMS]=SAMPLE_EDIT_DEFAULT;p->sample_edit[DRUMS].mode=SAMPLE_SLICES;
        p->sample_edit[DRUMS].slices=3;p->sample_opts[DRUMS].root=60;p->patch[DRUMS].sample_start=0;
        p->sample_opts[DRUMS].end=100;p->patch[DRUMS].cutoff=97;p->patch[DRUMS].resonance=4;
        p->patch[DRUMS].sustain=100;p->output_trim[DRUMS]=57;mark_preset_edit(p,DRUMS);
    }
    mark_preset_edit(p,BASS);mark_preset_edit(p,LEAD);
    if(id!=2) mark_preset_edit(p,KEYS);
    if(id==1 || id==2) mark_preset_edit(p,BED);
}
static void mix(Project *p,int id) {
    /* Match chorus playback levels while leaving headroom for live FX. */
    p->output_limiter=(PeakSettings){(uint8_t[]){7,16,13,10}[id],216,34};
    p->delaytype=(int[]){DUB,TAPE,DUCK,PING}[id];
    p->division=(int[]){3,3,2,3}[id];p->feedback=(int[]){51,35,33,52}[id];
    p->damping=(int[]){69,56,45,62}[id];p->return_a=(int[]){61,51,49,62}[id];
    p->bus_time[1].space=(int[]){CHAMBER_SPACE,PLATE_SPACE,PLATE_SPACE,HALL_SPACE}[id];
    p->room=(int[]){38,53,34,62}[id];p->room_size=(int[]){46,55,43,68}[id];
    p->room_damping=(int[]){59,52,56,65}[id];p->return_b=(int[]){57,58,54,61}[id];
    p->return_predelay[1]=(int[]){13,23,16,26}[id];
    p->rack[BASS][0].device=(Insert){COMP,(uint8_t[]){82,74,78,79}[id],id==0?52:34};
    p->rack_dynamics[BASS][0].key=1;
    p->rack[KEYS][0].device=(Insert){EQ_DEVICE,0,100};
    p->rack[KEYS][0].eq[0]=(Band){24,13,35};
    p->rack[KEYS][0].eq[1]=(Band){46,16,36};
    if(id==1) p->rack[BED][0].device=(Insert){CHORUS,29,18};
    if(id==2) p->rack[BASS][1].device=(Insert){DRIVE,26,17};
    if(id==3) p->rack[DRUMS][0].device=(Insert){COMP,21,26};
}
int make_demo(Project *p,int id) {
    if(id<0 || id>=DEMO_COUNT) return 0;
    blank(p);
    snprintf(p->name,sizeof p->name,"%s",demos[id].name);
    p->bpm=demos[id].bpm;p->swing=(int[]){1,2,0,2}[id];p->master=86;
    p->order_length=6;p->arrange=1;
    for(int t=0;t<LANES;t++) {
        const LaneSound *a=&instruments[id][t];int patch=preset_by_name(a->preset);
        if(patch<0) return 0;
        load_preset(p,t,patch);snprintf(p->lane_name[t],sizeof p->lane_name[t],"%s",a->name);
        p->track[t].level=a->level;p->track[t].pan=a->pan;
        p->track[t].aux[0]=a->delay;p->track[t].aux[1]=a->space;
        p->track_color[t]=(int[]){1,1,2,3,4,5,6}[t];
    }
    voices(p,id);mix(p,id);
    for(int sc=0;sc<6;sc++) {
        Section s=arrangements[id][sc];
        snprintf(p->scene_name[sc],sizeof p->scene_name[sc],"%s",s.name);
        p->order[sc]=sc;p->bars[sc]=s.bars;
        if(s.lanes&4) {
            phrase(p,sc,BASS,bass_lines[id]);
            if(id==0 && (sc==2 || sc==4)) for(int bar=0;bar<4;bar++) {
                int row=bar*16+6;
                hit(p,sc,BASS,row,bar==3?45:38,87,1);
                p->clip[sc][BASS].steps[row].gate=100;
            }
        }
        if(s.lanes&16) phrase(p,sc,LEAD,hooks[id]);
        for(int bar=0;bar<4;bar++) {
            drums(p,id,sc,bar,s.lanes);
            if(sc!=5 || bar!=3) upper_parts(p,id,sc,bar,s.lanes);
        }
        if(s.bars==8) second_phrase(p,id,sc,s.lanes);
        if(sc==5) resolve(p,id,sc);
    }
    return valid(p);
}
