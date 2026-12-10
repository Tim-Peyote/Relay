#include "time_fx.h"
#include <math.h>

int first_stereo_modulation(const Project *p,int track) {
    for(int i=0;i<RACK_SLOTS;i++) {
        Insert v=p->rack[track][i].device;
        if(v.type==SHAPER_DEVICE && v.mix && p->rack_creative[track][i].target==CURVE_PAN) return i;
        if((v.type==CHORUS || v.type==FLANGE) && v.mix && v.amount) return i;
    }
    return RACK_SLOTS;
}
float modulation_hz(int type,int dial) {
    int period=type==CHORUS?131072:type==TREMOLO?16384:65536;
    return (SR/(float)period)*exp2f((dial-35)/20.f);
}

static const char *const echoes[]={"Digital","Analog BBD","Tape","Multi-head"};
static const char *const spaces[]={"Room","Hall","Plate","Spring","Chamber"};
/* The standalone echo uses the original continuous division encoding for file compatibility. */
static const TimePreset echo_bank[ECHO_MODELS][3]={
    {{"Sixteenth tick",0,17,60},{"Clear quarter",67,48,55},{"Dotted pulse",50,69,62}},
    {{"Dark slap",0,22,34},{"Bucket eighth",34,55,53},{"Fading dub",67,85,28}},
    {{"Worn cassette",17,31,39},{"Reel echo",50,58,67},{"Tape bloom",84,78,48}},
    {{"Head cluster",34,25,65},{"Three heads",67,56,56},{"Spaced taps",100,74,42}}
};
/* Free-running echo presets store a nonzero time dial. The rest follow tempo. */
static const uint8_t free_dials[ECHO_MODELS][3]={{0,0,0},{20,0,0},{24,0,0},{0,0,0}};
static const TimePreset space_bank[SPACE_MODELS][3]={
    {{"Drum booth",21,19,62},{"Live room",43,46,40},{"Wood studio",58,72,67}},
    {{"Recital hall",47,42,46},{"Concert hall",71,78,41},{"Cathedral",94,97,37}},
    {{"Vocal plate",49,56,42},{"Snare plate",31,37,23},{"Silver plate",79,81,18}},
    {{"Short tank",30,26,59},{"Surf tank",66,51,33},{"Dub spring",84,75,63}},
    {{"Brick chamber",41,38,32},{"Echo chamber",67,69,53},{"Stone vault",86,90,31}}
};
static const TimePreset stereo_bank[DELAYS][3]={
    {{"Mono slap",0,16,39},{"Mono eighth",2,43,31},{"Long mono",5,62,57}},
    {{"Narrow taps",1,24,41},{"Stereo pulse",3,51,33},{"Wide field",6,67,48}},
    {{"Short bounce",1,28,35},{"Quarter bounce",4,56,40},{"Dotted bounce",3,74,59}},
    {{"Tape slap",0,20,53},{"Dotted reel",3,49,61},{"Dub reel",5,72,69}},
    {{"Tight scatter",2,28,31},{"Rhythm line",4,47,43},{"Open taps",6,68,50}},
    {{"Reverse flick",1,24,34},{"Backbeat",3,48,50},{"Reverse wash",6,69,64}},
    {{"Dub stab",2,38,67},{"Space send",3,64,72},{"Deep loop",5,82,78}},
    {{"Split taps",1,26,33},{"Dual rhythm",3,49,42},{"Long pair",6,64,55}},
    {{"Close repeats",2,32,37},{"Vocal duck",4,53,46},{"Quiet wash",5,75,59}},
    {{"Soft edges",1,33,42},{"Mist repeat",3,58,52},{"Diffuse air",6,72,64}},
    {{"Grain flick",0,31,43},{"Cloud repeats",3,52,57},{"Long cloud",5,71,66}},
    {{"Octave spark",2,30,40},{"Halo repeat",4,54,47},{"High cloud",6,68,63}}
};
const char *time_model_name(int family,int model) {
    return family==TIME_ECHO?echoes[model]:family==TIME_STEREO?delaynames[model]:spaces[model];
}
const TimePreset *time_preset(int family,int model,int i) {
    return family==TIME_ECHO?&echo_bank[model][i]:family==TIME_STEREO?&stereo_bank[model][i]:&space_bank[model][i];
}
TimeView time_view(Project *p,int channel,int slot,int bus) {
    FxSlot *rack=&p->rack[channel][slot];
    Insert *v=bus<0?&rack->device:&p->returns[bus];
    TimeModel *m=bus<0?&p->rack_time[channel][slot]:&p->bus_time[bus];
    if(bus==0 && v->type==FXCOUNT)
        return (TimeView){TIME_STEREO,&p->delaytype,&p->division,&p->feedback,&p->damping,m};
    if(bus==1 && v->type==FXCOUNT)
        return (TimeView){TIME_SPACE,&m->space,&p->room,&p->room_size,&p->room_damping,m};
    return (TimeView){v->type==ECHO?TIME_ECHO:TIME_SPACE,v->type==ECHO?&m->echo:&m->space,&v->amount,
        bus<0?&rack->character:&p->return_character[bus],bus<0?&rack->tone:&p->return_tone[bus],m};
}
int time_preset_index(TimeView v) {
    for(int i=0;i<3;i++) {
        const TimePreset *s=time_preset(v.family,*v.model,i);
        if(v.family==TIME_ECHO) {
            int dial=free_dials[*v.model][i];
            if(v.settings->echo_free!=(dial!=0) || (dial && v.settings->free_time!=dial)) continue;
        }
        if(*v.first==s->first && *v.second==s->second && *v.third==s->third) return i;
    }
    return -1;
}
void time_load(TimeView v,int i) {
    const TimePreset *s=time_preset(v.family,*v.model,i);
    if(v.family==TIME_ECHO) {
        int dial=free_dials[*v.model][i];
        v.settings->echo_free=dial!=0;
        if(dial) v.settings->free_time=dial;
    }
    *v.first=s->first;*v.second=s->second;*v.third=s->third;
}
