#include "relay.h"
#include "time_fx.h"
#include <stdio.h>
#include <string.h>

/* Original four-bar phrases. Pitches are concert MIDI notes and durations are
   in sixteenths. Keeping absolute pitches allows a melody to cross a chord
   change without being mechanically transposed with the bass. */
const DemoInfo demos[DEMO_COUNT]={
    {"Redline Ritual","Acid techno",142}, {"Afterimage FM","Night-drive synthwave",94},
    {"Iron Matinee","Darksynth",126}, {"Glass Canopy","Jungle",168},
    {"Latchkey","8-bit / chip",146}, {"Last Lift","Organ house",124}
};
enum { DRUMS, TOPS, BASS, KEYS, LEAD, BED, ANSWER, LANES };
typedef struct {const char *name,*preset;int level,pan,delay,space;} LaneSound;
static const LaneSound instruments[DEMO_CHIP][LANES]={
    {{"Kick","Warehouse 909",78,50,0,0},{"909 tops","909 Motor City",88,52,2,38},
     {"303 acid","Acid Saw Line",92,50,18,3},{"M1 stabs","Hammer PCM Keys",91,39,66,40},
     {"Model D","Three VCO Reed",66,55,26,23},{"Air","Vox Humana",36,62,0,42},
     {"Rim throw","Drum Machine Rim",65,65,84,17}},
    {{"Linn","Linn Night Drive",85,50,0,19},{"Shaker","Bossa Shaker",57,64,3,14},
     {"Moog bass","Octave Driver",72,50,0,0},{"Dyno keys","Studio Tines",77,39,19,30},
     {"P5 brass","Copper Reed Brass",83,50,31,24},{"J60 string","Cassette Strings",71,58,4,43},
     {"Chimes","Kalimba Gourd",56,64,55,26}},
    {{"707","707 Jack House",91,50,0,12},{"Ride","Detroit Ride",62,65,0,17},
     {"Moog pedal","Octave Driver",63,50,0,0},{"Brass hit","Rave Orchestra",75,35,16,31},
     {"JP8 sync","Negative Sweep",86,50,35,25},{"JP8K reply","Glass Runway",72,64,13,16},
     {"Gate snare","Gated Arena",68,49,13,75}},
    {{"Break cuts","Stab cut",98,50,0,10},{"Pedal","Motorik Pedal",56,67,0,18},
     {"Reese","Reese Pair",67,50,0,0},{"Rhodes","Studio Tines",68,40,18,31},
     {"LA glass","Copper Chime",91,50,34,32},{"JX dusk","Two DCO Silk",67,61,6,47},
     {"Rim echo","Dub Rim Shell",65,32,83,27}}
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
    {0,40,118,2},{3,40,86,1},{6,52,109,2},{10,47,94,1},{12,40,110,2},{15,43,78,1},
    {16,40,115,3},{22,52,104,1},{25,50,91,2},{30,47,100,1},
    {32,36,117,3},{38,48,104,2},{42,43,90,1},{44,36,106,2},
    {48,38,116,2},{51,38,86,1},{54,50,107,2},{58,45,95,2},{62,39,89,1}
};
static const Note jungle[]={
    {1,38,113,8},{11,50,89,2},{15,36,75,1},{18,34,107,6},{27,41,95,3},
    {32,43,110,5},{39,38,88,2},{43,46,99,3},{50,33,111,6},{59,45,90,2},{62,37,77,1}
};
static const Note alarm[]={{0,74,108,3},{6,74,88,1},{10,72,97,2},{16,69,101,5},
    {30,72,80,1},{32,74,110,3},{38,77,95,2},{43,74,84,1},{52,69,97,4},{62,72,78,1}};
static const Note neon[]={{1,73,102,5},{7,71,81,1},{10,69,96,4},{18,66,100,6},{27,69,85,2},
    {33,73,103,5},{40,76,97,4},{46,73,79,2},{51,71,96,5},{58,68,88,4}};
/* Two short calls, then a held response. The final D chord answers in thirds. */
static const Note octaves[]={{0,64,116,3},{5,64,91,1},{7,67,103,2},{10,71,111,4},
    {18,70,95,1},{19,71,110,5},{28,67,89,2},
    {32,64,115,3},{37,64,87,1},{39,67,104,2},{42,72,109,4},
    {50,69,102,5},{57,66,95,3},{62,62,80,1}};
static const Note reed[]={{2,69,99,4},{9,72,90,2},{12,74,103,5},{22,72,87,3},{28,65,84,2},
    {34,70,97,4},{41,74,92,3},{46,77,80,2},{51,76,98,4},{59,73,84,3}};
typedef struct {const Note *data;int count;} Phrase;
#define PHRASE(a) {a,sizeof(a)/sizeof(*(a))}
static const Phrase bass_lines[]={PHRASE(acid),PHRASE(motor),PHRASE(iron),PHRASE(jungle)};
static const Phrase hooks[]={PHRASE(alarm),PHRASE(neon),PHRASE(octaves),PHRASE(reed)};
/* Upper voices only. The bass supplies the root; each column can move
   independently and common tones stay in the same register. */
static const uint8_t chords[DEMO_CHIP][4][3]={
    {{65,69,76},{65,69,76},{65,69,74},{64,67,72}},
    {{57,61,68},{57,61,66},{59,61,64},{56,59,66}},
    {{55,59,64},{55,59,64},{55,60,64},{54,57,62}},
    {{53,60,64},{53,57,62},{53,58,62},{55,61,64}}
};
typedef struct {const char *name;uint8_t bars,lanes;} Section;
/* Bit order follows the seven mixer channels: drums through answer. */
static const Section arrangements[DEMO_CHIP][6]={
    {{"Ignition",4,0x0f},{"Pressure",8,0x0f},{"Signal",4,0x57},{"Cutout",4,0x2c},{"Redline",8,0x5f},{"Runout",4,0x4b}},
    {{"Streetlit",4,0x39},{"Mirrors",8,0x0f},{"Overpass",8,0x37},{"Coast",4,0x68},{"Last light",8,0x7f},{"Dawn",4,0x29}},
    {{"The gate",4,0x1d},{"Overdrive",8,0x0f},{"Floodlit",4,0x57},{"Blackout",4,0x28},{"Full beam",8,0x7f},{"Credits",4,0x19}},
    {{"Canopy",4,0x19},{"Ghosts",8,0x0f},{"Switch",4,0x57},{"Still air",4,0x38},{"Break run",8,0x5f},{"Distant",4,0x69}}
};
static void hit(Project *p,int sc,int lane,int row,int note,int velocity,int length) {
    Clip *c=&p->clip[sc][lane];
    if(!c->length) c->length=64;
    /* Replacing a chord with a single note must release its other voices. */
    memset(p->chord[sc][lane][row],0,sizeof p->chord[sc][lane][row]);
    memset(p->chord_velocity[sc][lane][row],0,sizeof p->chord_velocity[sc][lane][row]);
    memset(p->lengths[sc][lane][row],0,sizeof p->lengths[sc][lane][row]);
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
    static const char *breaks[]={"01.3456789ABC.EF","012.4567890BC7E.","0.234.6709ABCDEF","017345.9A.27C7F4"};
    int fill=bar==3 && sc!=0 && sc!=5;
    for(int beat=0;beat<16;beat++) {
        int row=bar*16+beat;
        if(sc==5 && bar==3 && beat>0) break;
        if(active&1) {
            if(id==0 && beat%4==0) hit(p,sc,DRUMS,row,36,beat?114:120,1);
            if(id==1) {
                int snare=beat==4 || beat==12;
                int kick=beat==0 || beat==8 || (beat==10 && (bar&1));
                if(kick || snare) hit(p,sc,DRUMS,row,snare?38:36,snare?107:kick && beat%4?87:116,1);
                if(fill && beat==15) hit(p,sc,DRUMS,row,38,55,1);
            }
            if(id==2) {
                int stomp=sc==1 || sc==4;
                int kick=beat==0 || beat==8 || (stomp && beat%4==0) ||
                         (bar%2 && beat==6) || (fill && beat==14);
                int snare=beat==4 || beat==12;
                if(kick || snare) hit(p,sc,DRUMS,row,kick?36:38,kick?117:111,1);
                if(kick && snare) {
                    p->chord[sc][DRUMS][row][0]=38;
                    p->chord_velocity[sc][DRUMS][row][0]=beat==12?114:105;
                }
                if(fill && beat==15) hit(p,sc,DRUMS,row,40,71,1);
                if((sc==2 || sc==4) && beat==11 && !(bar%2)) hit(p,sc,DRUMS,row,37,74,1);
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
                    if(fill && beat==13) {p->clip[sc][DRUMS].steps[row].repeat=2;p->clip[sc][DRUMS].steps[row].vel=76;}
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
            if(bar==0 || bar==2) hit(p,sc,KEYS,r,notes[2]-12,104,3);
            if(sc==3 || (sc==4 && bar==3)) hit(p,sc,KEYS,r+10,bar==3?62:59,86,2);
        } else {
            chord(p,sc,KEYS,r+(id==3?2:0),notes,3,sc==3?89:83,id==3?6:8);
            if((bar==1 || bar==3) && !(active&16)) chord(p,sc,KEYS,r+11,notes,2,68,2);
        }
    }
    if(active&32) {
        if(id==2) {
            /* Midrange Reese replies in the gaps rather than doubling the sub. */
            if(bar%2) hit(p,sc,BED,r+9,bar==3?57:59,100,2);
            else {hit(p,sc,BED,r+13,bar?55:52,89,1);hit(p,sc,BED,r+15,bar?60:55,78,1);}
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
/* Compose the transitions at their actual bar positions so they remain
   playable when launched as clips. Send tails continue across the rests. */
static void section_edits(Project *p,int id) {
    if(id==0) {
        /* Answer the first acid phrase with a single dub stab. The second
           eight has a rim pickup where the kick falls away. */
        const uint8_t stab[]={62,69};
        chord(p,0,KEYS,46,stab,2,99,2);
        /* Stop the kick under the dub answer, then let its echo cross the bar. */
        p->clip[1][DRUMS].steps[116]=(Step){0};
        hit(p,1,KEYS,117,69,103,2);
        hit(p,1,ANSWER,119,50,101,1);
        hit(p,4,BASS,109,41,97,1);hit(p,4,BASS,110,45,118,2);
        p->clip[4][BASS].steps[109].gate=100;
        p->clip[1][ANSWER].length=128;
        hit(p,4,BASS,89,48,119,1);p->clip[4][BASS].steps[89].gate=100;
        hit(p,4,BASS,90,50,84,2);hit(p,4,KEYS,103,69,76,2);
        hit(p,3,LEAD,59,69,92,2);
        hit(p,3,LEAD,62,72,80,1);
        memset(p->clip[3][BASS].steps+54,0,10*sizeof(Step));
    } else if(id==1) {
        /* Open on the keys and the hook, let the Linn enter in bar two.
           The middle eight answers the lead an octave below the last chord. */
        memset(p->clip[0][DRUMS].steps,0,16*sizeof(Step));
        /* Let the strings answer the electric piano across the bar line. */
        hit(p,1,BED,59,68,72,8);hit(p,1,BED,72,66,67,6);
        p->clip[1][BED].length=128;
        hit(p,2,LEAD,67,66,95,5);hit(p,2,LEAD,76,69,83,3);
        const uint8_t suspension[]={57,61,66};
        chord(p,3,KEYS,48,suspension,3,89,6);
        hit(p,3,ANSWER,58,73,92,2);
        /* Hold one upper voice through the D-to-A change, with a shorter piano answer. */
        hit(p,4,LEAD,74,69,105,6);hit(p,4,LEAD,87,66,91,5);
        chord(p,4,KEYS,96,(const uint8_t[]){57,61,64},3,90,10);
        hit(p,4,ANSWER,112,71,79,3);hit(p,4,ANSWER,118,68,73,2);
        hit(p,4,LEAD,123,73,90,3);
    } else if(id==2) {
        /* Half-time entrance. The filtered version of the hook returns as
           a bare pickup before the tutti downbeat in Full beam. */
        memset(p->clip[0][DRUMS].steps,0,8*sizeof(Step));
        hit(p,0,DRUMS,0,36,120,1);
        const uint8_t open_fifth[]={47,54};
        chord(p,3,KEYS,32,open_fifth,2,93,6);
        hit(p,3,LEAD,42,59,86,3);hit(p,3,LEAD,48,62,95,3);
        hit(p,3,LEAD,53,66,107,2);
        memset(p->clip[3][BED].steps+48,0,16*sizeof(Step));
        memset(p->clip[3][KEYS].steps+52,0,12*sizeof(Step));
        hit(p,3,ANSWER,55,50,112,1); /* plate rings into the drop */
        hit(p,4,ANSWER,91,50,64,1);
        hit(p,4,ANSWER,92,50,108,1);
        /* The second half trades a sync stab for a wide, rising answer. */
        p->clip[4][LEAD].steps[101]=(Step){0};
        hit(p,4,BED,101,55,91,2);hit(p,4,BED,105,59,86,2);
        hit(p,4,BED,111,67,96,3);
        hit(p,4,LEAD,79,71,102,5);hit(p,4,BED,85,55,89,2);
        hit(p,2,LEAD,57,59,91,2);hit(p,2,LEAD,60,64,105,3);
    } else {
        /* Establish the harmonies over a half-time break before the first
           full chop. The bridge gives the sampler its own pickup into bar 1. */
        for(int row=0;row<32;row++) {
            if(row%16==0 || row%16==8) hit(p,0,DRUMS,row,row%16?72:60,row%16?113:119,1);
            else p->clip[0][DRUMS].steps[row]=(Step){0};
        }
        hit(p,2,BASS,52,33,96,7);
        hit(p,2,ANSWER,61,50,84,1);
        const uint8_t suspension[]={55,62,65};
        chord(p,3,KEYS,48,suspension,3,82,5);
        chord(p,3,KEYS,55,(const uint8_t[]){55,61,64},3,75,3);
        hit(p,3,DRUMS,58,67,64,1);hit(p,3,DRUMS,60,72,110,1);
        hit(p,3,DRUMS,62,69,76,1);
        p->clip[3][DRUMS].steps[62].repeat=2;
        /* A two-beat bass rest leaves the break's ghost notes exposed. */
        memset(p->clip[4][BASS].steps+105,0,7*sizeof(Step));
        hit(p,4,DRUMS,109,67,70,1);
        hit(p,4,DRUMS,111,75,82,1);p->timing[4][DRUMS][111]=2;
        hit(p,4,ANSWER,114,50,95,1);
        hit(p,3,BED,31,69,82,9);hit(p,3,LEAD,43,72,73,3);
        hit(p,4,LEAD,80,74,101,5);hit(p,4,LEAD,88,77,82,2);
    }
}
static void voices(Project *p,int id) {
    Patch *bass=&p->patch[BASS];
    uint8_t *lead=p->sound[LEAD].osc[0].native.data;
    if(id==0) {
        bass->cutoff=36;bass->resonance=72;bass->decay=29;
        p->articulation[BASS].acid_accent=78;p->bank[BASS].contour=74;
        p->play[BASS].glide=22;
        p->bank[LEAD].level[1]=43;p->bank[LEAD].level[2]=16;
        p->patch[LEAD].cutoff=57;p->patch[LEAD].release=16;
        p->sound[KEYS].osc[0].native.data[98]=12;
        p->pad[TOPS][2]=(DrumPad){25,57,92};mark_preset_edit(p,TOPS);
    } else if(id==1) {
        bass->cutoff=56;bass->release=12;p->bank[BASS].level[2]=27;
        lead[17]=77;lead[44]=9;lead[46]=38;lead[49]=33;
        uint8_t *strings=p->sound[BED].osc[0].native.data;
        strings[5]=85;strings[11]=48;strings[14]=44;
        p->sound[KEYS].dx[16]=72;p->sound[KEYS].dx[58]=82;
        p->pad[DRUMS][1]=(DrumPad){22,65,89};mark_preset_edit(p,DRUMS);
    } else if(id==2) {
        bass->cutoff=55;bass->release=12;p->bank[BASS].contour=61;
        p->bank[BASS].level[2]=28;p->play[BASS].glide=9;
        /* VCO-1 clocks VCO-2. Sweep only the slave while the bass holds E. */
        lead[13]=123;lead[44]=1;lead[46]=1;lead[51]=0;
        lead[23]=165;lead[25]=119;lead[29]=0;lead[30]=105;lead[31]=28;
        uint8_t *jp=p->sound[BED].osc[0].native.data;
        jp[31]=63;jp[32]=78;jp[41]=88;jp[54]=1;jp[57]=24;
        p->pad[DRUMS][0]=(DrumPad){22,64,99};p->pad[DRUMS][1]=(DrumPad){25,64,95};
        p->timbre[DRUMS].drum_color.drive=48;mark_preset_edit(p,DRUMS);
    } else {
        p->sound[BASS].detune=37;p->sound[BASS].sub=12;p->play[BASS].width=0;
        bass->cutoff=47;bass->release=12;p->sound[BASS].lfo_depth=11;
        p->sound[BASS].unison=2;p->sound[BASS].warp=21;
        p->timbre[BASS].filter_env.depth=65;p->timbre[BASS].filter_env.attack=17;
        p->timbre[BASS].filter_env.decay=48;p->sound[KEYS].dx[16]=69;
        for(int tone=0;tone<2;tone++) {
            uint8_t *partial=lead+tone*192;
            partial[39]=2;partial[40]=49;partial[43]=39;
        }
        uint8_t *jx=p->sound[BED].osc[0].native.data;
        jx[34]=96;jx[52]=30;jx[55]=48;
        strcpy(p->patch[DRUMS].sample,"Factory/Rivet break.wav");
        p->sample_edit[DRUMS]=SAMPLE_EDIT_DEFAULT;p->sample_edit[DRUMS].mode=SAMPLE_SLICES;
        p->sample_edit[DRUMS].slices=3;p->sample_opts[DRUMS].root=60;p->patch[DRUMS].sample_start=0;
        p->sample_opts[DRUMS].end=100;p->patch[DRUMS].cutoff=97;p->patch[DRUMS].resonance=4;
        p->patch[DRUMS].sustain=100;p->output_trim[DRUMS]=61;mark_preset_edit(p,DRUMS);
    }
    mark_preset_edit(p,BASS);mark_preset_edit(p,LEAD);
    if(id!=2) mark_preset_edit(p,KEYS);
    if(id!=0) mark_preset_edit(p,BED);
}
static void mix(Project *p,int id) {
    /* Match chorus playback levels while leaving headroom for live FX. */
    p->output_limiter=(PeakSettings){(uint8_t[]){13,17,12,12}[id],216,34};
    p->delaytype=(int[]){DUB,TAPE,DUCK,PING}[id];
    p->division=(int[]){3,3,2,3}[id];p->feedback=(int[]){44,38,34,45}[id];
    p->damping=(int[]){69,56,45,62}[id];p->return_a=(int[]){67,61,54,69}[id];
    p->bus_time[1].space=(int[]){CHAMBER_SPACE,PLATE_SPACE,PLATE_SPACE,HALL_SPACE}[id];
    p->room=(int[]){38,53,34,62}[id];p->room_size=(int[]){46,55,43,68}[id];
    p->room_damping=(int[]){59,52,56,65}[id];p->return_b=(int[]){63,65,58,66}[id];
    p->return_predelay[1]=(int[]){13,23,16,26}[id];
    p->rack[BASS][0].device=(Insert){COMP,(uint8_t[]){68,66,72,71}[id],id==0?44:38};
    p->rack_dynamics[BASS][0].key=1;
    p->rack[KEYS][0].device=(Insert){EQ_DEVICE,0,100};
    p->rack[KEYS][0].eq[0]=(Band){24,13,35};
    p->rack[KEYS][0].eq[1]=(Band){46,16,36};
    if(id==1) p->rack[BED][0].device=(Insert){CHORUS,29,18};
    if(id==2) {
        p->return_a=66;p->return_b=67;p->room=45;p->return_predelay[1]=27;
        p->rack[BASS][1].device=(Insert){DRIVE,34,24};
        p->rack[BED][0].device=(Insert){HIGHPASS,42,100};
        p->rack[BED][1].device=(Insert){DRIVE,41,32};
        p->rack[LEAD][0].device=(Insert){EQ_DEVICE,0,100};
        p->rack[LEAD][0].eq[0]=(Band){24,12,30};
    }
    if(id==3) {
        p->rack[DRUMS][0].device=(Insert){COMP,54,30};
        p->rack[DRUMS][1].device=(Insert){DRIVE,21,17};
        p->room=49;p->return_predelay[1]=18;p->division=2;
    }
}
/* Each set carries its own editable mastering rack. Keep the low voice on
   centre and set the compressor release against the groove of the song. */
static void master_chain(Project *p,int id) {
    static const struct {
        uint8_t low_mid, presence, threshold, ratio, attack, release, makeup;
    } settings[DEMO_COUNT]={
        {15,19,87,13,24,47,4}, {16,19,91,12,27,63,5},
        {15,20,89,15,26,51,5}, {16,19,87,13,21,42,4},
        {18,16,94,10,24,45,5},  {16,19,89,12,25,56,4}
    };
    FxSlot *eq=&p->rack[TRACKS][0],*comp=&p->rack[TRACKS][1];
    eq->device=(Insert){EQ_DEVICE,0,100};
    eq->eq[0]=(Band){36,settings[id].low_mid,11};
    eq->eq[2]=(Band){73,settings[id].presence,10};
    comp->device=(Insert){COMP,settings[id].threshold,84};
    comp->character=settings[id].ratio;comp->release=settings[id].release;
    Dynamics *dyn=&p->rack_dynamics[TRACKS][1];
    dyn->attack=settings[id].attack;dyn->makeup=settings[id].makeup;
    p->rack_creative[TRACKS][1].key_hp=22;
}
static void scene_timbres(Project *p,int id) {
    int t=id==0?BASS:LEAD;
    int slot=TRACKS;
    load_preset(p,slot,patch_preset(p,t));
    Patch *v=&p->patch[slot];v->cutoff=(uint8_t[]){25,44,32,47}[id];
    v->attack=id==0?0:8;v->release=id==0?8:27;
    if(id==0) {v->resonance=53;p->bank[slot].contour=55;p->articulation[slot].acid_accent=57;}
    else {
        uint8_t *d=p->sound[slot].osc[0].native.data;
        if(id==1) {d[17]=49;d[44]=32;d[49]=47;}
        if(id==2) {d[13]=54;d[44]=1;d[46]=1;d[23]=107;d[30]=121;}
        if(id==3) {d[39]=11;d[43]=54;d[192+39]=18;}
    }
    mark_preset_edit(p,slot);
    p->track[t].free_mode=1;
    for(int sc=0;sc<6;sc++) p->clip[sc][t].patch=(sc==0 || sc==3 || sc==5)?slot:t;
}
#include "chip_demo.inc"
#include "house_demo.inc"

int make_demo(Project *p,int id) {
    if(id==DEMO_HOUSE) return make_house_demo(p);
    if(id==DEMO_CHIP) return make_chip_demo(p);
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
    voices(p,id);mix(p,id);master_chain(p,id);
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
    section_edits(p,id);
    scene_timbres(p,id);
    return valid(p);
}
