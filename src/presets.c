#include "relay.h"
#include "curve_fx.h"
#include <string.h>
#include <math.h>

static const OscBank initial = {{1,2,0},{85,58,36},{24,24,12},{50,54,50},50,0,0,38};
void studio_defaults(Project *p) {
    Dynamics initial_dynamics={.limiter={0,220,44}};
    p->output_limiter=(PeakSettings){0,231,30};
    CreativeFx fx={.frequency=45,.threshold=44,.range=16,.ess_release=40,.pitch=31,.cents=50,.window=45,
        .trigger_level=44};
    curve_load(&fx,0);
    for(int b=0;b<SEND_COUNT;b++) p->bus_creative[b]=fx;
    const uint8_t x[]={18,76,65,68,57,40},y[]={66,88,86,96,74,88};
    memcpy(p->pad_x,x,sizeof x);memcpy(p->pad_y,y,sizeof y);
    Utility neutral={48,100,0};
    for(int b=0;b<SEND_COUNT;b++) {p->bus_dynamics[b]=initial_dynamics;p->bus_utility[b]=neutral;}
    p->room_size=50; p->room_damping=50;
    for(int b=0;b<SEND_COUNT;b++) p->return_width[b]=100;
    for(int t=0;t<=TRACKS;t++) for(int i=0;i<RACK_SLOTS;i++) {
        p->rack_creative[t][i]=fx;
        p->rack_dynamics[t][i]=initial_dynamics;
        p->rack_utility[t][i]=neutral;
        FxSlot *slot=&p->rack[t][i];
        slot->device=(Insert){BYPASS,40,60};
        slot->tone=slot->character=50;slot->release=35;
        for(int b=0;b<4;b++) slot->eq[b]=(Band){(int[]){24,48,68,84}[b],18,28};
    }
    for (int k=0;k<PATCHES;k++) {
        p->sample_edit[k]=SAMPLE_EDIT_DEFAULT;
        p->bank[k]=initial;
        for (int h=0;h<9;h++) p->pad[k][h]=(DrumPad){24,50,80};
    }
    memset(p->fx_character,50,sizeof p->fx_character);
    memset(p->return_character,50,sizeof p->return_character);
    memset(p->fx_release,35,sizeof p->fx_release);
    memset(p->return_release,35,sizeof p->return_release);
    memset(p->fx_tone,50,sizeof p->fx_tone);
    for (int i=0;i<SEND_COUNT;i++) { p->returns[i]=(Insert){i<2?FXCOUNT:0,50,65}; p->return_tone[i]=50; }
}
typedef struct { const char *name; int engine, tone, shape, atk, dec, sus, rel, cut, res, variant, role; } Preset;
enum { CHIP_NARROW = 6, CHIP_TRIANGLE, CHIP_BELL };
static const Preset library[]={
    {"Console pulse",CHIP,65,25,0,20,68,12,79,18,0,ROLE_LEAD},{"Raster rings",CHIP,40,74,2,39,55,25,72,34,1,ROLE_TEXTURE},
    {"Clock noise",CHIP,89,43,0,24,28,10,70,48,2,ROLE_TEXTURE},
    {"Round ladder bass",LADDER,60,46,0,37,53,16,45,39,0,ROLE_BASS},{"Fifth lead",LADDER,72,55,2,48,84,20,63,40,1,ROLE_LEAD},
    {"Contour pluck",LADDER,88,76,0,23,18,15,27,65,2,ROLE_PLUCK},
    {"Amber pulse",ANALOG,36,82,4,29,54,25,62,34,0,ROLE_LEAD},{"Sub current",ANALOG,48,15,1,22,91,11,30,16,0,ROLE_BASS},
    {"Glass mallet",FM,65,76,0,28,20,22,81,15,0,ROLE_BELL},{"Soft reed",FM,17,30,9,43,71,24,70,18,0,ROLE_KEYS},
    {"Copper string",PLUCK,74,83,0,28,79,24,74,16,0,ROLE_PLUCK},{"Muted wire",PLUCK,21,41,0,16,52,11,52,20,0,ROLE_PLUCK},
    {"Orbit pad",VECTOR,28,33,26,53,85,49,74,29,0,ROLE_PAD},{"Split saw",VECTOR,89,69,4,39,68,20,79,27,1,ROLE_LEAD},
    {"Porcelain keys",DX,46,31,0,30,71,33,80,12,0,ROLE_KEYS},{"Drawbar glass",DX,43,28,2,31,89,23,77,18,1,ROLE_KEYS},
    {"Soft prism",WAVE,68,44,12,44,72,36,69,20,0,ROLE_PAD},{"Grain freeze",GRANULAR,71,33,12,46,82,35,84,10,0,ROLE_PAD},
    {"Grain drift",GRANULAR,35,67,8,43,77,40,74,28,1,ROLE_TEXTURE},{"Tape keys",SAMPLE,57,29,2,27,78,19,70,15,0,ROLE_KEYS},
    {"606 wire",KIT,100,50,0,0,100,0,100,0,1,ROLE_606},{"707 circuit",KIT,100,50,0,0,100,0,100,0,2,ROLE_707},
    {"808 long",KIT,100,50,0,85,100,0,100,0,3,ROLE_808},{"909 club",KIT,100,50,0,0,100,0,100,0,4,ROLE_909},
    {"Linn dry",KIT,100,50,0,0,100,0,100,0,5,ROLE_LINN},{"Deep thud",KICK,85,56,0,0,100,0,82,14,0,ROLE_LONG},
    {"Brush snap",SNARE,45,81,0,0,100,0,86,14,0,ROLE_SOFT},{"Alloy tick",HAT,20,79,0,0,100,0,92,8,0,ROLE_TIGHT},
    {"Short punch",KICK,22,89,0,0,100,0,93,11,0,ROLE_HARD},{"Paper snare",SNARE,23,35,0,0,100,0,69,12,0,ROLE_TIGHT},
    {"Open cymbal",HAT,92,40,0,0,100,0,91,18,0,ROLE_LONG},{"Hollow sweep",WAVE,93,72,7,57,68,42,61,24,0,ROLE_TEXTURE},
    {"Soft sampler",SAMPLE,42,61,12,51,64,38,56,22,0,ROLE_PAD},
    {"Glass arcade",CHIP,53,28,0,36,70,15,85,20,3,ROLE_KEYS},
    {"Cable bass",CHIP,41,64,1,34,75,18,48,38,4,ROLE_BASS},
    {"Satellite lead",CHIP,78,37,6,42,87,28,71,17,5,ROLE_LEAD},
    {"Rubber sequence",LADDER,56,78,0,18,23,8,29,74,3,ROLE_BASS},
    {"Velvet triangle",LADDER,47,21,16,64,86,47,55,18,4,ROLE_KEYS},
    {"Octave brass",LADDER,64,66,10,48,69,31,69,31,5,ROLE_LEAD},
    {"Basement sine",ANALOG,31,12,0,24,84,12,38,12,2,ROLE_BASS},
    {"Resin brass",ANALOG,63,72,10,38,67,23,67,27,3,ROLE_LEAD},
    {"Narrow needle",ANALOG,10,97,0,16,22,9,84,53,4,ROLE_PLUCK},
    {"Slow voltage",ANALOG,83,39,27,57,78,48,62,22,5,ROLE_PAD},
    {"Tine piano",FM,7,63,0,49,71,38,84,12,2,ROLE_KEYS},
    {"Steel bell",FM,55,91,0,80,43,62,94,8,3,ROLE_BELL},
    {"Reed bass",FM,0,48,2,31,80,17,52,20,4,ROLE_BASS},
    {"Broken radio",FM,83,82,3,21,50,18,72,31,5,ROLE_TEXTURE},
    {"Reed swarm",WAVE,53,34,12,46,82,35,70,24,2,ROLE_PAD},
    {"Bent glass",WAVE,87,14,0,34,29,28,90,15,3,ROLE_BELL},
    {"Melted organ",WAVE,33,78,4,32,96,19,57,14,4,ROLE_KEYS},
    {"Thin horizon",WAVE,11,92,31,68,75,56,86,20,5,ROLE_PAD},
    {"Nylon mute",PLUCK,19,16,0,15,82,14,50,18,2,ROLE_PLUCK},
    {"Dulcimer",PLUCK,91,90,0,77,94,61,85,9,3,ROLE_KEYS},
    {"Wire bass",PLUCK,34,75,0,44,92,32,39,15,4,ROLE_BASS},
    {"Dry clav",PLUCK,64,32,0,19,84,12,67,23,5,ROLE_KEYS},
    {"Low sine",KICK,98,14,0,0,100,0,73,6,2,ROLE_LONG},
    {"Wood knock",KICK,10,42,0,0,100,0,64,29,3,ROLE_TIGHT},
    {"Warehouse",KICK,68,97,0,0,100,0,77,34,4,ROLE_HARD},
    {"Soft felt",KICK,35,9,0,0,100,0,50,12,5,ROLE_SOFT},
    {"Wire rattle",SNARE,76,95,0,0,100,0,93,11,2,ROLE_LONG},
    {"Rim skin",SNARE,12,14,0,0,100,0,72,32,3,ROLE_TIGHT},
    {"Dust brush",SNARE,88,72,0,0,100,0,52,14,4,ROLE_SOFT},
    {"Room crack",SNARE,50,55,0,0,100,0,82,29,5,ROLE_HARD},
    {"Dry pin",HAT,7,20,0,0,100,0,75,9,2,ROLE_TIGHT},
    {"Nickel bell",HAT,63,99,0,0,100,0,81,27,3,ROLE_HARD},
    {"Loose sand",HAT,80,8,0,0,100,0,66,15,4,ROLE_SOFT},
    {"Tin splash",HAT,94,88,0,0,100,0,93,34,5,ROLE_LONG},
    {"Reverse reed",SAMPLE,76,24,8,59,79,46,84,11,2,ROLE_TEXTURE},
    {"Stab cut",SAMPLE,95,35,0,16,22,9,79,27,3,ROLE_PLUCK},
    {"Mellow loop",SAMPLE,55,37,17,60,91,43,50,12,4,ROLE_KEYS},
    {"Dust keys",SAMPLE,81,30,2,36,38,27,61,32,5,ROLE_KEYS},
    {"Rubber EP",DX,36,46,0,40,68,22,72,18,2,ROLE_KEYS},
    {"Vitreous bell",DX,71,67,0,73,50,62,89,12,3,ROLE_BELL},
    {"Pipe chorus",DX,48,43,13,49,93,39,65,17,4,ROLE_PAD},
    {"Steel bass",DX,32,56,0,31,62,13,52,30,5,ROLE_BASS},
    {"Polar choir",VECTOR,46,16,32,68,88,57,75,18,2,ROLE_PAD},
    {"Phase blade",VECTOR,84,76,0,34,53,19,88,31,3,ROLE_LEAD},
    {"Twin bass",VECTOR,16,31,0,24,70,12,44,26,4,ROLE_BASS},
    {"Orbit keys",VECTOR,64,57,4,41,43,29,79,16,5,ROLE_KEYS},
    {"Relay circuit",KIT,45,55,0,0,100,0,91,9,0,ROLE_RELAY},
    {"Frosted bow",GRANULAR,90,13,26,64,87,48,67,14,2,ROLE_PAD},
    {"Dust shower",GRANULAR,10,95,1,31,40,27,90,26,3,ROLE_TEXTURE},
    {"Rewind mist",GRANULAR,70,65,16,57,73,54,72,17,4,ROLE_TEXTURE},
    {"Reed fragments",GRANULAR,28,39,0,20,58,21,78,30,5,ROLE_PLUCK},
    {"Iron floor",ANALOG,18,22,0,20,16,13,56,21,2,ROLE_BASS},
    {"Hollow square",ANALOG,51,91,2,44,61,24,68,16,4,ROLE_KEYS},
    {"Slow beacon",ANALOG,64,34,0,73,24,67,91,13,5,ROLE_PAD},
    {"Tin clav",ANALOG,17,84,12,45,85,39,63,38,3,ROLE_PLUCK},
    {"Amber fifth",ANALOG,73,61,2,39,79,25,52,22,3,ROLE_LEAD},
    {"Dusk swell",ANALOG,36,77,28,67,91,58,84,31,5,ROLE_PAD},
    {"Round motor",ANALOG,29,43,0,29,82,12,41,29,2,ROLE_BASS},
    {"Night PWM",ANALOG,81,95,1,23,35,17,78,43,5,ROLE_LEAD},
    {"Brass pin",ANALOG,92,54,9,58,76,47,87,16,3,ROLE_PLUCK},
    {"Faded tape",ANALOG,49,27,0,30,18,14,66,28,5,ROLE_PAD},
    {"Copper gate",ANALOG,61,88,4,42,57,28,73,34,4,ROLE_KEYS},
    {"Warm current",ANALOG,44,18,23,72,86,62,81,12,2,ROLE_BASS},
    {"Dry acid",LADDER,82,94,0,20,16,13,56,21,3,ROLE_BASS},
    {"Round octave",LADDER,54,28,2,44,61,24,68,16,4,ROLE_BASS},
    {"Wire sweep",LADDER,89,78,0,73,24,67,91,13,2,ROLE_TEXTURE},
    {"Bowed brass",LADDER,62,52,12,45,85,39,63,38,5,ROLE_PAD},
    {"Soft heel",LADDER,24,14,0,39,79,25,52,22,4,ROLE_BASS},
    {"Talking bass",LADDER,77,92,28,67,91,58,84,31,0,ROLE_BASS},
    {"Valve pluck",LADDER,69,64,0,29,82,12,41,29,2,ROLE_PLUCK},
    {"Twin horn",LADDER,86,61,1,23,35,17,78,43,5,ROLE_LEAD},
    {"Low rubber",LADDER,42,81,9,58,76,47,87,16,3,ROLE_BASS},
    {"Hollow fifth",LADDER,54,34,0,30,18,14,66,28,1,ROLE_LEAD},
    {"Silk mono",LADDER,35,18,4,42,57,28,73,34,4,ROLE_KEYS},
    {"Edge lead",LADDER,97,72,23,72,86,62,81,12,1,ROLE_LEAD},
    {"Boot pulse",CHIP,14,59,0,20,16,13,56,21,0,ROLE_LEAD},
    {"Counter melody",CHIP,81,51,2,44,61,24,68,16,3,ROLE_KEYS},
    {"Bent cartridge",CHIP,59,21,0,73,24,67,91,13,1,ROLE_TEXTURE},
    {"Triangle bed",CHIP,22,35,12,45,85,39,63,38,1,ROLE_PAD},
    {"Gated pixel",CHIP,97,60,2,39,79,25,52,22,2,ROLE_PLUCK},
    {"Byte choir",CHIP,43,78,28,67,91,58,84,31,5,ROLE_PAD},
    {"Low raster",CHIP,31,36,0,29,82,12,41,29,4,ROLE_BASS},
    {"Filter sprite",CHIP,64,14,1,23,35,17,78,43,3,ROLE_LEAD},
    {"Noise key",CHIP,94,82,9,58,76,47,87,16,2,ROLE_TEXTURE},
    {"Arcade fifth",CHIP,82,22,0,30,18,14,66,28,5,ROLE_LEAD},
    {"Glass interrupt",CHIP,18,68,4,42,57,28,73,34,1,ROLE_BELL},
    {"Square coast",CHIP,76,43,23,72,86,62,81,12,0,ROLE_PAD},
    {"Wood tine",FM,3,33,0,20,16,13,56,21,2,ROLE_KEYS},
    {"Muted EP",FM,7,52,2,44,61,24,68,16,2,ROLE_KEYS},
    {"Long alloy",FM,83,91,0,73,24,67,91,13,3,ROLE_BELL},
    {"Temple bowl",FM,39,69,12,45,85,39,63,38,3,ROLE_BELL},
    {"Bottle reed",FM,13,27,2,39,79,25,52,22,4,ROLE_LEAD},
    {"Ice hammer",FM,66,81,28,67,91,58,84,31,0,ROLE_PLUCK},
    {"Rubber mono",FM,1,76,0,29,82,12,41,29,4,ROLE_BASS},
    {"Bitten brass",FM,25,86,1,23,35,17,78,43,5,ROLE_LEAD},
    {"Chorus key",FM,19,39,9,58,76,47,87,16,2,ROLE_KEYS},
    {"Ceramic pin",FM,56,48,0,30,18,14,66,28,0,ROLE_PLUCK},
    {"Thin wire",FM,88,65,4,42,57,28,73,34,3,ROLE_LEAD},
    {"Slow chime",FM,42,72,23,72,86,62,81,12,3,ROLE_BELL},
    {"Suitcase tine",DX,13,38,0,20,16,13,56,21,2,ROLE_KEYS},
    {"Felt hammer",DX,29,28,2,44,61,24,68,16,0,ROLE_KEYS},
    {"Cathedral bell",DX,87,61,0,73,24,67,91,13,3,ROLE_BELL},
    {"Bamboo pipe",DX,11,16,12,45,85,39,63,38,4,ROLE_LEAD},
    {"Solid drawbar",DX,37,23,2,39,79,25,52,22,1,ROLE_KEYS},
    {"Mirror chime",DX,71,55,28,67,91,58,84,31,3,ROLE_BELL},
    {"Slap bass",DX,10,82,0,29,82,12,41,29,5,ROLE_BASS},
    {"Mellow brass",DX,48,73,1,23,35,17,78,43,5,ROLE_LEAD},
    {"Reed ensemble",DX,41,47,9,58,76,47,87,16,4,ROLE_PAD},
    {"Marimba wood",DX,53,34,0,30,18,14,66,28,2,ROLE_PLUCK},
    {"Bright clav",DX,62,76,4,42,57,28,73,34,0,ROLE_KEYS},
    {"Frost choir",DX,79,22,23,72,86,62,81,12,4,ROLE_PAD},
    {"Bent ribbon",WAVE,28,76,0,20,16,13,56,21,3,ROLE_LEAD},
    {"Narrow prism",WAVE,94,24,2,44,61,24,68,16,2,ROLE_PLUCK},
    {"Glass orbit",WAVE,76,42,0,73,24,67,91,13,4,ROLE_PAD},
    {"Soft rotor",WAVE,19,38,12,45,85,39,63,38,5,ROLE_TEXTURE},
    {"Bell shard",WAVE,98,19,2,39,79,25,52,22,3,ROLE_BELL},
    {"Slow folds",WAVE,54,89,28,67,91,58,84,31,4,ROLE_TEXTURE},
    {"Round reed",WAVE,44,22,0,29,82,12,41,29,2,ROLE_KEYS},
    {"Phase needle",WAVE,83,77,1,23,35,17,78,43,3,ROLE_LEAD},
    {"Pale choir",WAVE,65,92,9,58,76,47,87,16,5,ROLE_PAD},
    {"Dry wire",WAVE,73,31,0,30,18,14,66,28,2,ROLE_PLUCK},
    {"Tilted flute",WAVE,24,81,4,42,57,28,73,34,4,ROLE_LEAD},
    {"Night mirror",WAVE,89,51,23,72,86,62,81,12,5,ROLE_TEXTURE},
    {"Polar drift",VECTOR,16,55,21,55,90,57,56,21,2,ROLE_PAD},
    {"Wide brass",VECTOR,74,64,2,44,61,24,68,16,1,ROLE_LEAD},
    {"Vowel bed",VECTOR,35,28,23,55,90,59,91,13,5,ROLE_PAD},
    {"Ice stack",VECTOR,93,85,12,45,85,39,63,38,3,ROLE_LEAD},
    {"Mirror pad",VECTOR,53,36,25,55,90,61,52,22,2,ROLE_PAD},
    {"Twin motor",VECTOR,24,72,28,67,91,58,84,31,4,ROLE_BASS},
    {"Velvet sub",VECTOR,8,31,0,29,82,12,41,29,4,ROLE_BASS},
    {"Saw blade",VECTOR,95,99,1,23,35,17,78,43,3,ROLE_LEAD},
    {"Silver wash",VECTOR,62,41,29,55,90,65,87,16,2,ROLE_TEXTURE},
    {"Reed key",VECTOR,40,22,0,30,18,14,66,28,5,ROLE_KEYS},
    {"Airfoil",VECTOR,85,67,4,42,57,28,73,34,0,ROLE_TEXTURE},
    {"Cold organ",VECTOR,29,44,32,55,90,68,81,12,5,ROLE_KEYS},
    {"Palm nylon",PLUCK,14,39,0,20,16,13,56,21,2,ROLE_PLUCK},
    {"Round marimba",PLUCK,42,50,2,44,61,24,68,16,0,ROLE_KEYS},
    {"Steel bridge",PLUCK,91,83,0,73,24,67,91,13,3,ROLE_PLUCK},
    {"Koto tap",PLUCK,74,63,12,45,85,39,63,38,1,ROLE_PLUCK},
    {"Glass harp",PLUCK,96,89,0,39,79,25,52,22,3,ROLE_PLUCK},
    {"Bowed comb",PLUCK,53,99,28,67,91,58,84,31,3,ROLE_TEXTURE},
    {"Muted bass",PLUCK,18,85,0,29,82,12,41,29,4,ROLE_BASS},
    {"Dry banjo",PLUCK,64,21,1,23,35,17,78,43,5,ROLE_PLUCK},
    {"Long dulcimer",PLUCK,89,97,9,58,76,47,87,16,3,ROLE_KEYS},
    {"Felt wire",PLUCK,9,58,0,30,18,14,66,28,2,ROLE_PLUCK},
    {"Silver clav",PLUCK,77,37,4,42,57,28,73,34,5,ROLE_KEYS},
    {"Thin spring",PLUCK,98,72,23,72,86,62,81,12,0,ROLE_TEXTURE},
    {"Reed stab",SAMPLE,86,19,0,20,16,13,56,21,3,ROLE_PLUCK},
    {"Reverse breath",SAMPLE,55,38,2,44,61,24,68,16,2,ROLE_TEXTURE},
    {"Tape swell",SAMPLE,21,29,0,73,24,67,91,13,1,ROLE_PAD},
    {"Dry key",SAMPLE,78,88,12,45,85,39,63,38,0,ROLE_KEYS},
    {"Soft loop",SAMPLE,13,42,2,39,79,25,52,22,4,ROLE_PAD},
    {"Short splice",SAMPLE,93,73,28,67,91,58,84,31,3,ROLE_PLUCK},
    {"Warm reed",SAMPLE,36,19,0,29,82,12,41,29,0,ROLE_KEYS},
    {"Folded tail",SAMPLE,72,57,1,23,35,17,78,43,2,ROLE_TEXTURE},
    {"Ghost choir",SAMPLE,17,61,9,58,76,47,87,16,4,ROLE_PAD},
    {"Picked reed",SAMPLE,99,87,0,30,18,14,66,28,3,ROLE_PLUCK},
    {"Hazy loop",SAMPLE,43,22,4,42,57,28,73,34,4,ROLE_PAD},
    {"Reverse room",SAMPLE,62,30,23,72,86,62,81,12,2,ROLE_TEXTURE},
    {"Cloud string",GRANULAR,86,18,21,55,90,57,56,21,0,ROLE_PAD},
    {"Rain dots",GRANULAR,9,91,2,44,61,24,68,16,3,ROLE_PLUCK},
    {"Frozen vowel",GRANULAR,99,7,23,55,90,59,91,13,0,ROLE_PAD},
    {"Backscatter",GRANULAR,44,72,12,45,85,39,63,38,4,ROLE_TEXTURE},
    {"Needle dust",GRANULAR,4,97,25,55,90,61,52,22,5,ROLE_TEXTURE},
    {"Slow ribbon",GRANULAR,75,11,28,67,91,58,84,31,2,ROLE_PAD},
    {"Reed swarm II",GRANULAR,61,38,0,29,82,12,41,29,1,ROLE_LEAD},
    {"Glass pollen",GRANULAR,18,64,1,23,35,17,78,43,3,ROLE_BELL},
    {"Vapor comb",GRANULAR,57,83,29,55,90,65,87,16,2,ROLE_TEXTURE},
    {"Broken splice",GRANULAR,26,99,0,30,18,14,66,28,5,ROLE_PLUCK},
    {"Still water",GRANULAR,93,3,4,42,57,28,73,34,0,ROLE_TEXTURE},
    {"Rewind choir",GRANULAR,83,39,32,55,90,68,81,12,4,ROLE_PAD},
    {"606 basement",KIT,31,41,0,0,100,0,56,21,1,ROLE_606},
    {"707 tape",KIT,58,44,0,0,100,0,68,16,2,ROLE_707},
    {"808 velvet",KIT,92,32,0,50,100,0,91,13,3,ROLE_808},
    {"909 drive",KIT,69,72,0,0,100,0,63,38,4,ROLE_909},
    {"Linn room",KIT,77,49,0,0,100,0,52,22,5,ROLE_LINN},
    {"Relay dry",KIT,23,37,0,0,100,0,84,31,0,ROLE_RELAY},
    {"606 rim kit",KIT,42,61,0,0,100,0,41,29,1,ROLE_606},
    {"707 bright",KIT,72,81,0,0,100,0,78,43,2,ROLE_707},
    {"808 short",KIT,32,54,0,30,100,0,87,16,3,ROLE_808},
    {"909 shuffle",KIT,58,68,0,0,100,0,66,28,4,ROLE_909},
    {"Linn pitched",KIT,46,78,0,0,100,0,73,34,5,ROLE_LINN},
    {"Relay wire",KIT,89,61,0,0,100,0,81,12,0,ROLE_RELAY},
    {"Sub cellar",KICK,99,24,0,0,100,0,56,21,2,ROLE_LONG},
    {"Short knock",KICK,11,31,0,0,100,0,68,16,3,ROLE_TIGHT},
    {"Deep coil",KICK,84,71,0,0,100,0,91,13,4,ROLE_LONG},
    {"Acid punch",KICK,46,98,0,0,100,0,63,38,4,ROLE_HARD},
    {"Dub floor",KICK,94,46,0,0,100,0,52,22,2,ROLE_LONG},
    {"Rubber drop",KICK,65,83,0,0,100,0,84,31,3,ROLE_HARD},
    {"Soft heel",KICK,26,17,0,0,100,0,41,29,5,ROLE_SOFT},
    {"Dry thump",KICK,38,50,0,0,100,0,78,43,0,ROLE_TIGHT},
    {"Long tunnel",KICK,96,78,0,0,100,0,87,16,2,ROLE_LONG},
    {"Hard toe",KICK,18,97,0,0,100,0,66,28,1,ROLE_HARD},
    {"Low bloom",KICK,73,12,0,0,100,0,73,34,2,ROLE_SOFT},
    {"Tin barrel",KICK,62,57,0,0,100,0,81,12,0,ROLE_TIGHT},
    {"Tape rim",SNARE,21,18,0,0,100,0,56,21,3,ROLE_TIGHT},
    {"Dry brush",SNARE,39,94,0,0,100,0,68,16,4,ROLE_SOFT},
    {"Noise gate",SNARE,13,99,0,0,100,0,91,13,2,ROLE_TIGHT},
    {"Room slap",SNARE,67,74,0,0,100,0,63,38,5,ROLE_HARD},
    {"Wire roll",SNARE,75,86,0,0,100,0,52,22,2,ROLE_LONG},
    {"Round shell",SNARE,57,22,0,0,100,0,84,31,3,ROLE_SOFT},
    {"Tight whip",SNARE,25,82,0,0,100,0,41,29,1,ROLE_HARD},
    {"Ghost hand",SNARE,8,44,0,0,100,0,78,43,4,ROLE_SOFT},
    {"Metal skin",SNARE,78,31,0,0,100,0,87,16,3,ROLE_HARD},
    {"Paper clap",SNARE,46,67,0,0,100,0,66,28,5,ROLE_TIGHT},
    {"Dust rim",SNARE,18,52,0,0,100,0,73,34,2,ROLE_SOFT},
    {"Long wash",SNARE,99,98,0,0,100,0,81,12,5,ROLE_LONG},
    {"Nickel pin",HAT,17,65,0,0,100,0,56,21,2,ROLE_TIGHT},
    {"Short foil",HAT,8,89,0,0,100,0,68,16,0,ROLE_TIGHT},
    {"Open sand",HAT,91,8,0,0,100,0,91,13,4,ROLE_LONG},
    {"Clock tick",HAT,4,72,0,0,100,0,63,38,2,ROLE_TIGHT},
    {"Steel dust",HAT,34,94,0,0,100,0,52,22,3,ROLE_HARD},
    {"Slow sizzle",HAT,98,43,0,0,100,0,84,31,5,ROLE_LONG},
    {"Pale brush",HAT,61,11,0,0,100,0,41,29,4,ROLE_SOFT},
    {"Rail bell",HAT,78,99,0,0,100,0,78,43,3,ROLE_HARD},
    {"Thin lid",HAT,29,37,0,0,100,0,87,16,1,ROLE_SOFT},
    {"Tight chain",HAT,13,58,0,0,100,0,66,28,2,ROLE_TIGHT},
    {"Loose wash",HAT,85,19,0,0,100,0,73,34,5,ROLE_LONG},
    {"Alloy rim",HAT,45,82,0,0,100,0,81,12,3,ROLE_HARD},
    {"Pocket pulse",CHIP,80,50,0,22,78,6,98,2,CHIP_NARROW,ROLE_LEAD},
    {"Triangle sub",CHIP,64,50,1,22,90,9,94,4,CHIP_TRIANGLE,ROLE_BASS},
    {"Carrier bell",CHIP,70,50,0,37,6,30,86,12,CHIP_BELL,ROLE_BELL},
};
enum { ORIGINAL_COUNT=sizeof library/sizeof *library, CLASSICS_PER_ENGINE=4 };
static const Preset classics[ENGINES][CLASSICS_PER_ENGINE]={
    [ANALOG]={
        {"PWM Ensemble",ANALOG,47,93,23,62,91,45,68,19,0,ROLE_PAD},
        {"101 Rubber Bass",ANALOG,51,63,0,27,38,8,44,31,0,ROLE_BASS},
        {"Poly Brass 1-1",ANALOG,69,17,7,39,68,22,65,21,0,ROLE_KEYS},
        {"Square Whistle",ANALOG,50,99,2,45,93,14,57,13,0,ROLE_LEAD}
    },
    [FM]={
        {"Solid Body Bass",FM,16,79,0,29,69,11,72,8,0,ROLE_BASS},
        {"Kalimba Gourd",FM,31,55,0,32,10,29,84,11,0,ROLE_PLUCK},
        {"Radio Log Drum",FM,2,93,0,35,6,22,71,16,0,ROLE_BASS},
        {"Chowning Chime",FM,86,63,0,86,13,61,96,4,0,ROLE_BELL}
    },
    [WAVE]={
        {"Palm Scan",WAVE,64,24,11,57,81,37,81,18,0,ROLE_PAD},
        {"Phase Clavinet",WAVE,84,12,0,23,15,13,86,29,0,ROLE_KEYS},
        {"Vox Humana",WAVE,39,47,17,56,89,34,62,26,0,ROLE_PAD},
        {"Hollow Digi Bass",WAVE,20,78,0,32,65,11,59,20,0,ROLE_BASS}
    },
    [PLUCK]={
        {"Bridge Sitar",PLUCK,88,91,0,65,90,43,84,18,0,ROLE_PLUCK},
        {"Concert Koto",PLUCK,71,86,0,52,75,29,76,11,0,ROLE_PLUCK},
        {"Palm Fretless",PLUCK,26,65,0,43,73,19,52,15,0,ROLE_BASS},
        {"Double Harpsi",PLUCK,94,64,0,40,66,8,86,12,0,ROLE_KEYS}
    },
    [KICK]={
        {"Miami Sine Tail",KICK,97,12,0,0,100,0,80,7,0,ROLE_LONG},
        {"Warehouse 909",KICK,48,85,0,0,100,0,92,14,0,ROLE_HARD},
        {"Disco Felt",KICK,28,25,0,0,100,0,55,8,0,ROLE_SOFT},
        {"Electro Knock",KICK,16,64,0,0,100,0,95,26,0,ROLE_TIGHT}
    },
    [SNARE]={
        {"Drum Machine Rim",SNARE,11,4,0,0,100,0,86,32,0,ROLE_TIGHT},
        {"Gated Arena",SNARE,63,84,0,0,100,0,92,11,0,ROLE_HARD},
        {"Dub Rim Shell",SNARE,48,14,0,0,100,0,59,30,0,ROLE_LONG},
        {"Break Ghost",SNARE,22,63,0,0,100,0,65,12,0,ROLE_SOFT}
    },
    [HAT]={
        {"Motorik Pedal",HAT,10,30,0,0,100,0,81,13,0,ROLE_TIGHT},
        {"Detroit Ride",HAT,87,96,0,0,100,0,90,18,0,ROLE_LONG},
        {"Bossa Shaker",HAT,49,3,0,0,100,0,73,6,0,ROLE_SOFT},
        {"Acid Open Hat",HAT,72,72,0,0,100,0,98,21,0,ROLE_HARD}
    },
    [SAMPLE]={
        {"Rave Orchestra",SAMPLE,83,40,0,43,100,16,93,8,0,ROLE_KEYS},
        {"House Drawbars",SAMPLE,59,52,0,47,94,13,85,11,0,ROLE_KEYS},
        {"Tape Flute Trio",SAMPLE,64,38,7,51,84,26,72,12,0,ROLE_PAD},
        {"Reverse Fanfare",SAMPLE,69,41,3,55,94,31,78,17,2,ROLE_TEXTURE}
    },
    [DX]={
        {"Studio Tines",DX,54,38,0,74,92,43,95,5,0,ROLE_KEYS},
        {"Wire Slap 81",DX,67,68,0,44,81,13,94,7,0,ROLE_BASS},
        {"Tubular Tower",DX,75,52,0,94,76,73,97,4,0,ROLE_BELL},
        {"Tonewheel 888",DX,45,30,0,42,100,8,94,5,0,ROLE_KEYS}
    },
    [VECTOR]={
        {"Reese Pair",VECTOR,83,15,0,54,88,16,53,24,1,ROLE_BASS},
        {"Blue Choir",VECTOR,42,28,24,65,95,48,78,16,0,ROLE_PAD},
        {"Rave Octaves",VECTOR,78,65,0,48,80,20,85,21,1,ROLE_LEAD},
        {"Crystal Index",VECTOR,62,36,0,55,27,44,89,12,0,ROLE_BELL}
    },
    [KIT]={
        {"707 Jack House",KIT,83,47,0,0,100,0,98,3,2,ROLE_707},
        {"808 Planet Rock",KIT,91,51,0,0,100,0,96,5,3,ROLE_808},
        {"909 Motor City",KIT,88,63,0,0,100,0,99,4,4,ROLE_909},
        {"Linn Night Drive",KIT,81,42,0,0,100,0,91,7,5,ROLE_LINN}
    },
    [GRANULAR]={
        {"Flute Constellation",GRANULAR,83,20,15,68,88,47,84,9,0,ROLE_PAD},
        {"Orchestra Freeze",GRANULAR,66,15,6,65,86,41,80,19,0,ROLE_TEXTURE},
        {"Tape Backspin",GRANULAR,44,58,4,57,79,36,69,16,4,ROLE_TEXTURE},
        {"Glass Pointillist",GRANULAR,7,81,0,42,31,32,93,11,3,ROLE_BELL}
    },
    [CHIP]={
        {"Raster Minor",CHIP,65,43,0,27,80,8,86,12,0,ROLE_LEAD},
        {"Ocean Loader PWM",CHIP,60,76,3,45,87,18,79,15,0,ROLE_LEAD},
        {"SID Ring Anvil",CHIP,75,27,0,52,15,32,94,16,1,ROLE_BELL},
        {"Triangle Runner",CHIP,39,12,0,26,72,9,61,19,0,ROLE_BASS}
    },
    [LADDER]={
        {"Three VCO Solo",LADDER,78,59,3,47,88,17,66,33,0,ROLE_LEAD},
        {"Psy Saw 303",LADDER,88,74,0,31,87,7,35,83,0,ROLE_BASS},
        {"Square Acid Dub",LADDER,61,84,0,48,79,17,45,64,0,ROLE_BASS},
        {"Taurus Pedal",LADDER,48,41,5,64,91,32,42,23,0,ROLE_BASS}
    },
};
_Static_assert(ORIGINAL_COUNT==255,"preserve the append-only factory ID order");
enum { CLUB_FIRST=ORIGINAL_COUNT+(LADDER+1)*CLASSICS_PER_ENGINE };
static const Preset club_keys[]={
    {"Lift Organ Bass",DX,55,42,0,20,91,9,90,8,1,ROLE_BASS},
    {"Club Hammer Piano",DX,69,55,0,56,81,18,95,5,0,ROLE_KEYS}
};
int preset_is_classic(int i) {return i>=ORIGINAL_COUNT && i<ORIGINAL_COUNT+(LADDER+1)*CLASSICS_PER_ENGINE;}
enum { NATIVE_FIRST=CLUB_FIRST+sizeof club_keys/sizeof *club_keys };
static const Preset native_keys[]={
    {"Lift PCM Organ",PCM_KEYS,70,42,0,37,100,6,100,0,0,ROLE_BASS},
    {"Hammer PCM Keys",PCM_KEYS,70,42,0,45,100,22,100,0,1,ROLE_KEYS},
    {"Stereo Saw Keys",JUNO,65,48,1,48,75,22,100,0,0,ROLE_KEYS},
    {"Subway Pulse",JUNO,65,48,1,42,56,9,100,0,1,ROLE_BASS},
    {"Copper Reed Brass",PROPHET,65,48,6,48,68,24,100,0,0,ROLE_KEYS},
    {"Octave Sync Lead",PROPHET,65,48,1,42,60,14,100,0,1,ROLE_LEAD},
    {"Notch String",OB_SIX,65,48,1,42,100,45,100,0,0,ROLE_PAD},
    {"SEM Pulse Bass",OB_SIX,65,48,0,35,100,20,100,0,1,ROLE_BASS},
    {"Cassette Strings",JUNO60,65,48,0,35,100,32,100,0,0,ROLE_PAD},
    {"Sub Contact",JUNO60,65,48,0,35,100,12,100,0,1,ROLE_BASS},
    {"Two DCO Silk",JX8P,65,48,0,35,100,42,100,0,0,ROLE_PAD},
    {"Sync Wire",JX8P,65,48,0,35,100,16,100,0,1,ROLE_BASS},
    {"Glass Runway",JP8000,65,48,0,35,100,38,100,0,0,ROLE_PAD},
    {"Pulse Terminal",JP8000,65,48,0,35,100,16,100,0,1,ROLE_BASS},
    {"Orbit Brass",JUPITER,65,48,0,35,100,32,100,0,0,ROLE_KEYS},
    {"Negative Sweep",JUPITER,65,48,0,35,100,14,100,0,1,ROLE_BASS},
    {"Silk Partials",D50,65,48,0,35,100,42,100,0,0,ROLE_PAD},
    {"Copper Chime",D50,65,48,0,35,100,16,100,0,1,ROLE_KEYS},
    {"Acid Saw Line",BASS303,70,44,0,40,85,8,38,82,0,ROLE_BASS},
    {"Hollow Acid",BASS303,70,42,0,36,85,8,44,65,1,ROLE_BASS},
    {"Three VCO Reed",MINID,58,50,0,53,81,20,71,16,0,ROLE_KEYS},
    {"Octave Driver",MINID,80,54,0,33,83,14,47,38,1,ROLE_BASS},
    {"Undertow Reese",PRISM,78,36,0,45,75,11,55,22,0,ROLE_BASS},
    {"Prism Rush",PRISM,66,84,1,51,84,20,87,16,1,ROLE_LEAD},
    {"Hollow Current",PRISM,36,62,0,39,68,6,63,38,2,ROLE_BASS},
    {"Porcelain Steps",PRISM,40,78,0,31,20,16,92,9,3,ROLE_PLUCK},
    {"Polar Ribbon",PRISM,37,68,22,65,91,44,74,15,4,ROLE_PAD},
    {"Folded Chrome",PRISM,62,28,2,43,78,13,86,24,5,ROLE_LEAD},
    {"Rain Index",PRISM,29,80,0,39,12,32,93,6,6,ROLE_BELL},
    {"Slow Meridian",PRISM,52,31,28,73,87,46,74,13,7,ROLE_TEXTURE},
    {"Pressure Glass",PRISM,45,54,1,52,60,25,85,11,8,ROLE_KEYS},
    {"Black Channel",PRISM,63,26,0,33,78,10,49,32,9,ROLE_BASS},
    {"Signal Bloom",PRISM,61,46,15,73,92,49,79,9,10,ROLE_PAD},
    {"Arc Driver",PRISM,72,52,0,37,77,12,89,21,11,ROLE_LEAD},
    {"Felt and Wire",ALLOY,26,58,0,52,66,21,84,8,0,ROLE_KEYS},
    {"Bronze Room",ALLOY,72,53,0,57,24,45,90,7,1,ROLE_BELL},
    {"Glass Horizon",ALLOY,38,61,13,65,92,48,82,12,2,ROLE_PAD},
    {"Rubber Alloy",ALLOY,79,33,0,32,72,8,56,30,3,ROLE_BASS},
    {"Violet Tines",ALLOY,64,29,0,52,58,28,88,11,4,ROLE_KEYS},
    {"Dry Marimba",ALLOY,42,68,0,28,12,11,90,6,5,ROLE_PLUCK},
    {"Ember Reed",ALLOY,62,52,3,44,83,18,81,18,6,ROLE_LEAD},
    {"Tidal Choir",ALLOY,67,41,21,72,93,50,73,15,7,ROLE_PAD},
    {"Split Lantern",ALLOY,43,82,11,72,83,41,79,12,8,ROLE_TEXTURE},
    {"Foundry Fifth",ALLOY,53,29,0,38,78,11,60,23,9,ROLE_BASS},
    {"Night Mallet",ALLOY,50,31,0,34,32,22,86,8,10,ROLE_PLUCK},
    {"Linen Strings",ALLOY,45,76,15,62,86,40,77,12,11,ROLE_PAD}
};
static const Preset *record_for(int id) {
    if(id>=NATIVE_FIRST) return &native_keys[id-NATIVE_FIRST];
    if(id>=CLUB_FIRST) return &club_keys[id-CLUB_FIRST];
    if(id<ORIGINAL_COUNT) return &library[id];
    int row=id-ORIGINAL_COUNT;
    return &classics[row/CLASSICS_PER_ENGINE][row%CLASSICS_PER_ENGINE];
}
const char *const role_names[]={"All","Classics","Bass","Keys","Lead","Pad","Pluck","Bell","Texture","Tight","Long","Soft","Hard","606","707","808","909","Linn","Relay"};
int preset_role(int i) {return record_for(i)->role;}
int preset_count(void) { return NATIVE_FIRST+sizeof native_keys/sizeof *native_keys; }
int engine_presets(int engine, int *ids) {
    int n = 0;
    for (int i=0; i<preset_count(); i++) {
        if (record_for(i)->engine != engine) continue;
        if (ids) ids[n] = i;
        n++;
    }
    return n;
}
/* Half-dB trims from direct stereo renders at velocity 105, with separate
   percussion targets and a -6 dBFS single-note peak budget. */
static const uint8_t factory_trim[]={
    54,56,59,61,58,63,46,51,59,53,56,74,59,58,41,40,
    57,67,59,55,70,51,47,55,51,49,63,59,59,70,48,56,
    56,55,57,52,48,54,54,53,48,52,53,47,51,50,55,57,
    62,52,52,66,52,67,61,48,67,47,54,60,66,66,56,76,
    36,62,42,65,69,61,56,38,46,31,37,69,65,58,62,46,
    63,69,58,66,57,48,52,49,50,49,53,53,53,54,48,56,
    58,55,51,53,56,54,56,60,51,61,59,54,57,56,56,57,
    59,51,57,57,60,57,57,55,57,50,55,51,49,56,49,58,
    48,62,58,53,40,57,51,38,36,62,55,63,38,66,55,41,
    57,59,58,52,60,56,57,61,55,60,52,61,69,62,55,61,
    62,54,55,68,60,70,60,65,73,65,54,67,59,57,63,58,
    60,65,59,66,67,67,59,56,59,68,62,88,66,65,60,76,
    61,73,69,59,65,61,63,69,58,62,60,70,76,57,49,58,
    53,47,69,54,65,56,54,52,48,63,47,54,48,52,56,55,
    46,56,49,55,67,67,71,56,64,59,76,79,48,62,73,66,
    66,74,62,86,66,42,65,30,60,70,59,44,58,62,64,
};
_Static_assert(sizeof factory_trim==sizeof library/sizeof *library,"calibrate new presets");
static const uint8_t classic_trim[ENGINES][CLASSICS_PER_ENGINE]={
    [ANALOG]={45,53,52,42},
    [FM]={47,52,56,54},
    [WAVE]={58,65,51,50},
    [PLUCK]={53,52,69,51},
    [KICK]={48,54,53,62},
    [SNARE]={64,55,53,72},
    [HAT]={71,32,70,45},
    [SAMPLE]={63,57,53,64},
    [DX]={46,47,44,33},
    [VECTOR]={61,68,63,63},
    [KIT]={48,43,53,48},
    [GRANULAR]={56,76,53,65},
    [CHIP]={56,52,65,63},
    [LADDER]={52,56,49,54},
};
int preset_trim(int id) {
    static const uint8_t layer_trim[]={
        59,64,55,64,62,64,63,61,64,55,63,59,
        58,60,58,56,55,58,58,61,60,55,61,56
    };
    int first=preset_count()-(int)sizeof layer_trim;
    if(id>=first && id<preset_count()) return layer_trim[id-first];
    /* Per-program half-dB trims at velocity 105. Leave room for chords
       and the JP stack while keeping the unipolar offset out of the mix. */
    static const uint8_t native_trim[]={
        60,60, 55,59, 58,60, 57,51, 48,66, 54,59,
        42,41, 67,59, 57,52, 65,59, 49,53
    };
    _Static_assert(sizeof native_trim+sizeof layer_trim==sizeof native_keys/sizeof *native_keys,"calibrate hardware presets");
    if(id>=NATIVE_FIRST && id<first) return native_trim[id-NATIVE_FIRST];
    if(id>=CLUB_FIRST) return id==CLUB_FIRST?43:53;
    if(id<ORIGINAL_COUNT) return factory_trim[id];
    int row=id-ORIGINAL_COUNT;
    return classic_trim[row/CLASSICS_PER_ENGINE][row%CLASSICS_PER_ENGINE];
}
Patch preset_patch(int i) {
    const Preset *q=record_for(i);
    return (Patch){.type=q->engine,.tone=q->tone,.shape=q->shape,.attack=q->atk,.decay=q->dec,.sustain=q->sus,.release=q->rel,.cutoff=q->cut,.resonance=q->res};
}
int preset_kit(int i) {return record_for(i)->engine==KIT?record_for(i)->variant:0;}
int patch_preset(const Project *p, int id) {
    int number=(p->factory_id_high[id]<<8)|p->factory_id[id];
    int i = number ? number-1 : (p->preset_ref[id] & 127)-1;
    return i >= 0 && i < preset_count() && record_for(i)->engine == p->patch[id].type ? i : -1;
}
void mark_preset_edit(Project *p, int id) {
    if (p->user_sound[id][0] || patch_preset(p,id) >= 0) p->preset_ref[id] |= 128;
    else p->preset_ref[id] = 0;
}
const char *preset_name(int i) { return record_for(i)->name; }
int preset_by_name(const char *name) {
    for(int id=0;id<preset_count();id++)
        if(!strcmp(record_for(id)->name,name)) return id;
    return -1;
}
static const char *preset_source(const char *name) {
    static const struct {const char *name; int source;} assignments[]={
        {"Tape keys",1},{"Dry key",1},{"Dust keys",1},{"Soft sampler",1},{"Stab cut",1},
        {"Short splice",2},{"Folded tail",2},{"Reverse room",2},{"Glass pollen",2},{"Dust shower",2},
        {"Rain dots",2},{"Needle dust",2},{"Still water",2},{"Broken splice",2},
        {"Tape swell",3},{"Soft loop",3},{"Grain drift",3},{"Frosted bow",3},{"Slow ribbon",3},
        {"Cloud string",3},{"Vapor comb",3},{"Hazy loop",3},{"Backscatter",3},
        {"Rave Orchestra",5},{"Reverse Fanfare",5},{"Orchestra Freeze",5},{"House Drawbars",6},
        {"Tape Flute Trio",7},{"Flute Constellation",7},{"Tape Backspin",7},{"Glass Pointillist",2},
        {"Ghost choir",4},{"Frozen vowel",4},{"Rewind choir",4},{"Rewind mist",4}
    };
    for(size_t i=0;i<sizeof assignments/sizeof *assignments;i++)
        if(!strcmp(name,assignments[i].name)) return factory_sources[assignments[i].source];
    return factory_sources[0];
}
/* Each frame is one cycle described by its first twelve partials. The patch
   stores the resulting PCM, so projects and user presets carry their waves. */
typedef struct {
    const char *name;
    uint8_t harmonics[4][12];
} VoiceTable;
static const VoiceTable voice_tables[]={
    {"Bowed reed",{{90,8,36,3,14,2,6,0,2},{82,17,48,8,24,3,9,2,4},
                   {73,27,42,18,44,12,16,5,8,2,4},{64,29,30,27,39,22,32,12,13,6,9,3}}},
    {"Glass halo",{{79,1,7,0,15,0,32,1,12,0,5},{72,2,11,0,25,2,20,0,23,1,11},
                   {78,2,26,0,31,2,9,1,14,2,21},{89,3,34,2,19,1,7,0,8,0,14}}},
    {"Open vowel",{{72,56,22,6,5,12,23,10,3},{60,49,47,19,5,5,13,23,12,4},
                   {69,16,42,53,24,7,2,6,17,17,5},{81,9,18,38,47,21,5,2,4,11,13,5}}},
    {"Air column",{{90,6,29,2,8,1,3},{83,3,34,3,26,1,11,1,4},
                   {70,5,49,5,19,3,24,1,11,1,4},{77,3,34,2,33,1,12,1,16,1,9}}},
    {"Saw stack",{{96,46,29,23,17,14,12,10,9,7,6,5},{99,49,32,24,19,16,13,12,10,9,8,7},
                  {92,53,35,27,22,18,16,14,12,11,10,9},{86,50,37,29,23,21,17,16,14,13,11,10}}},
    {"Octave glass",{{0,87,0,28,0,17,0,10,0,6,0,4},{0,76,0,17,0,40,0,6,0,16,0,3},
                    {0,70,0,36,0,11,0,28,0,4,0,17},{0,83,0,41,0,24,0,15,0,9,0,6}}}
};
static void set_voice_table(WaveBank *bank,int index) {
    const VoiceTable *design=&voice_tables[index];
    float cycle[WTSIZE];
    for(int i=0;i<WTSIZE;i++) cycle[i]=sinf(6.283185307f*i/WTSIZE);
    bank->frames=4;
    strcpy(bank->name,design->name);
    for(int frame=0;frame<bank->frames;frame++) {
        float wave[WTSIZE],peak=1;
        for(int i=0;i<WTSIZE;i++) {
            float value=0;
            for(int h=0;h<12;h++) {
                int phase=(i*(h+1)+h*h*(3+index))%WTSIZE;
                value+=design->harmonics[frame][h]*cycle[phase];
            }
            wave[i]=value;peak=fmaxf(peak,fabsf(value));
        }
        for(int i=0;i<WTSIZE;i++) {
            int16_t pcm=(int16_t)lrintf(wave[i]*(30000.f/peak));
            memcpy(bank->pcm[frame][i],&pcm,sizeof pcm);
        }
    }
}

/* Algorithm 5 gives three independent modulator/carrier pairs. Voice the
   strike, vibrating tine and quieter body with different envelopes. */
typedef struct {
    uint8_t coarse,fine,detune,level,velocity,rates[4],levels[3];
} KeyOperator;
#include "classic_voices.inc"

static void program_tines(Sound *s,int suitcase) {
    static const KeyOperator keys[2][6]={
        {{7,14,7,83,7,{99,81,66,79},{99,41,0}},   {2,1,8,83,3,{99,74,51,75},{99,59,12}},
         {3,0,7,84,5,{99,63,42,65},{99,59,10}},    {1,0,7,97,2,{97,54,34,66},{99,83,47}},
         {1,0,7,66,3,{95,50,37,56},{99,63,30}},    {1,0,6,89,1,{93,49,32,59},{99,85,51}}},
        {{11,2,7,77,7,{99,88,69,82},{99,34,0}},   {1,0,7,77,4,{99,76,50,70},{99,55,14}},
         {1,0,7,89,6,{98,67,44,68},{99,70,23}},    {1,0,7,98,2,{98,52,36,66},{99,85,51}},
         {3,0,8,72,4,{96,60,37,58},{99,65,21}},    {2,0,6,82,2,{94,53,36,61},{99,78,43}}}
    };
    s->dx[134]=4;s->dx[135]=suitcase?3:1;
    for(int op=0;op<6;op++) {
        const KeyOperator *key=&keys[suitcase][op];
        uint8_t *v=s->dx+op*21;
        memcpy(v,key->rates,4);memcpy(v+4,key->levels,3);v[7]=0;
        v[8]=47;v[10]=op%2?7:19;v[12]=0;v[13]=op%2?1:2;v[14]=0;
        v[15]=key->velocity;v[16]=key->level;v[17]=0;
        v[18]=key->coarse;v[19]=key->fine;v[20]=key->detune;
    }
}

#include "drum_presets.inc"
#include "modern_presets.inc"

void load_preset(Project *p,int id,int i) {
    const Preset *q=record_for(i);
    p->articulation[id]=ARTICULATION_DEFAULT;p->percussion[id]=DRUM_VOICE_DEFAULT;
    play_defaults(&p->play[id]);p->expression[id]=EXPRESSION_DEFAULT;
    if(q->engine==VECTOR) p->expression[id].wheel_target=EXPR_POSITION;
    if(q->engine==VECTOR) p->play[id].width=60;
    p->factory_id[id]=(uint8_t)(i+1);p->factory_id_high[id]=(i+1)>>8;
    Patch *a=&p->patch[id];
    p->output_trim[id]=preset_trim(i);
    if((q->engine==SAMPLE || q->engine==GRANULAR) && a->sample[0] && strncmp(a->sample,"Factory/",8))
        p->output_trim[id]=48;
    p->preset_ref[id]=i<127?i+1:0;
    p->user_sound[id][0]=0;
    p->modulation[id]=(VoiceMod){.rate=33};
    char source[sizeof a->sample]; memcpy(source,a->sample,sizeof source);
    *a=preset_patch(i);
    memset(&p->timbre[id],0,sizeof p->timbre[id]);
    memcpy(a->sample,source,sizeof source);
    p->pwm_depth[id]=0; p->pwm_rate[id]=20; p->keytrack[id]=0;
    p->filter_mode[id]=0; p->mono[id]=ladder_model(q->engine);
    OscBank *o=&p->bank[id]; *o=initial;
    Sound *s=&p->sound[id];
    int variant=q->variant;
    if(q->engine==FM && variant>=2) {
        p->timbre[id].feedback=(int[]){16,41,34,87}[variant-2];
        p->timbre[id].fine=(int[]){1,41,0,72}[variant-2];
        p->timbre[id].decay=(int[]){38,75,23,13}[variant-2];
    } else if(q->engine==ANALOG && variant>=2) {
        p->timbre[id].sub=(int[]){90,22,0,39}[variant-2];
    } else if(q->engine==WAVE && variant>=2) {
        p->timbre[id].bend=(int[]){44,95,28,66}[variant-2];
    } else if(q->engine==CHIP && variant>=CHIP_NARROW) {
        *o=(OscBank){.level={100,0,0},.tune={24,24,24},.fine={50,50,50},.pulse=10};
        if(variant==CHIP_NARROW) o->wave[0]=2;
        if(variant==CHIP_TRIANGLE) p->mono[id]=1;
        if(variant==CHIP_BELL) {o->ring=1;o->tune[2]=43;o->fine[2]=72;}
    } else if(q->engine==CHIP) {
        o->wave[0]=q->variant==2?3:q->variant==1?0:2; o->pulse=25; o->ring=q->variant==1;
        p->pwm_depth[id]=q->variant==0?24:0;
        o->sync=q->variant!=0; o->tune[1]=q->variant==1?31:36; o->level[2]=25;
        if(variant>=3) {
            o->wave[0]=variant==4?1:2;o->wave[1]=variant==3?0:2;o->wave[2]=variant==5?1:0;
            o->tune[1]=variant==3?43:variant==4?12:31;
            o->pulse=variant==3?15:48;p->pwm_depth[id]=variant==5?67:17;p->pwm_rate[id]=variant==3?62:28;
        }
    } else if(ladder_model(q->engine)) {
        p->keytrack[id]=q->variant==1?78:34;
        o->wave[1]=1; o->tune[1]=q->variant==1?31:24; o->contour=q->variant==2?90:48;
        if(variant>=3) {
            o->wave[0]=variant==4?0:1;o->wave[1]=variant==4?0:2;
            o->tune[1]=variant==5?36:24;o->contour=variant==3?95:variant==4?18:67;
            o->level[2]=variant==4?60:27;
        }
    } else if(q->engine==KIT) {
        p->kit[id]=q->variant;
        for(int h=0;h<9;h++) p->pad[id][h]=(DrumPad){24,50,80};
        p->pad[id][0].decay=55;
    } else if(q->engine==VECTOR) {
        memset(s->osc,0,sizeof s->osc); s->unison=q->variant?4:3; s->detune=q->variant?44:25;
        s->blend=57; s->sub=q->variant?18:6; s->warp=q->variant?15:27; s->lfo_rate=13; s->lfo_depth=32;
        if(variant>=2) {
            int j=variant-2;
            s->unison=(int[]){4,2,1,3}[j];s->warp=(int[]){37,91,7,59}[j];
            s->sub=(int[]){7,14,76,15}[j];s->blend=(int[]){68,26,38,78}[j];
            s->lfo_depth=(int[]){71,22,8,57}[j];s->lfo_rate=(int[]){9,41,17,27}[j];
        }
    } else if(q->engine==DX) {
        memset(s->dx,0,sizeof s->dx);
        for(int op=0;op<6;op++) {
            uint8_t *v=s->dx+op*21; v[0]=96; v[1]=q->variant?63:46; v[2]=39; v[3]=61;
            v[4]=99; v[5]=q->variant?96:67; v[6]=q->variant?92:27; v[8]=39; v[15]=2;
            v[16]=q->variant?98-op*8:(int[]){78,90,74,95,72,99}[op];
            v[18]=q->variant?(int[]){1,2,3,4,6,8}[op]:(int[]){1,1,2,1,7,1}[op]; v[20]=7;
        }
        for(int j=0;j<4;j++) {s->dx[126+j]=78;s->dx[130+j]=50;}
        s->dx[134]=q->variant?31:4;s->dx[135]=q->variant?0:3;s->dx[144]=24;s->dx[155]=63;
        memcpy(s->dx+145,q->variant?"DRAWBAR   ":"PORCELAIN ",10);
        if(variant>=2) {
            static const int ratios[4][6]={{1,1,3,1,7,1},{1,3,7,11,2,1},{1,2,4,3,6,8},{1,1,2,1,3,1}};
            int j=variant-2;s->dx[134]=(int[]){4,16,31,5}[j];s->dx[135]=(int[]){2,5,0,6}[j];
            for(int op=0;op<6;op++) {
                uint8_t *v=s->dx+21*op;v[18]=ratios[j][op];v[5]=j==2?96:53+op*4;
                v[6]=j==2?88:21+op*7;v[1]=j==1?32:62;v[3]=j==1?42:72;
                extern int relay_dx_route(int,int);
                if(!(relay_dx_route(s->dx[134],op)&3)) v[16]=99;
            }
            memset(s->dx+145,' ',10);memcpy(s->dx+145,q->name,strlen(q->name)<10?strlen(q->name):10);
        }
    } else if(q->engine==GRANULAR || q->engine==SAMPLE) {
        p->sample_edit[id]=SAMPLE_EDIT_DEFAULT;
        if(!a->sample[0] || !strncmp(a->sample,"Factory/",8)) {
            strcpy(a->sample,preset_source(q->name));
            p->sample_opts[id].root=60;
        }
        p->sample_opts[id].reverse=variant==(q->engine==SAMPLE?2:4);
        p->sample_opts[id].loop=variant==4 || q->engine==GRANULAR;
        a->sample_start=variant==3?12:0;p->sample_opts[id].end=variant==3?62:100;
        if(q->engine==GRANULAR) s->lfo_rate=(int[]){0,28,13,85,36,59}[variant];
    }
    if(i>=84 && i<ORIGINAL_COUNT && !(q->engine==CHIP && variant>=CHIP_NARROW)) {
        int design=(i-84)%12;
        static const VoiceMod motion[12]={
            {26,0,17,0,61},{42,1,0,12,74},{19,0,32,0,29},{36,1,53,12,41},
            {13,0,19,0,52},{28,0,48,26,18},{47,2,21,0,67},{63,3,42,27,34},
            {18,1,57,18,24},{52,2,17,0,82},{37,0,36,13,52},{11,1,44,31,21}
        };
        p->modulation[id]=motion[design];
        if(q->engine==DX) {
            uint8_t *dx=s->dx;
            dx[134]=(uint8_t[]){4,6,16,23,31,18,5,11,27,2,12,30}[design];
            for(int op=0;op<6;op++) {
                uint8_t *v=dx+21*op;
                extern int relay_dx_route(int,int);
                int carrier=!(relay_dx_route(dx[134],op)&3);
                v[16]=carrier?98:55+(q->tone+op*7)%41;
                v[1]=99-q->dec/2;
                v[3]=99-q->rel/2;
                v[0]=99-q->atk;
                v[15]=carrier?2:4;
            }
            if(q->role==ROLE_PAD) {
                dx[137]=26;dx[140]=38;dx[142]=4;
                for(int op=0;op<6;op++) dx[21*op+14]=op%2?2:1;
            }
            memset(dx+145,' ',10);memcpy(dx+145,q->name,strlen(q->name)<10?strlen(q->name):10);
        }
        if(q->engine==KIT) {
            for(int h=0;h<9;h++) {
                DrumPad *pad=&p->pad[id][h];
                pad->tune=18+(design*3+h*5)%14;
                pad->decay=25+(design*9+h*13)%62;
                pad->level=68+(design*3+h*7)%28;
            }
        }
    }
    /* Percussion noise needs enough bandwidth to cut through small speakers. */
    if(q->engine==HAT || q->engine==SNARE) {
        int base=q->engine==HAT?68:48;
        a->cutoff=base+(100-base)*q->cut/100;
    }
    if(q->engine==DX && q->role==ROLE_KEYS)
        for(int op=0;op<6;op++) s->dx[op*21+15]=2+(op%3);
    if(q->engine==VECTOR) {
        p->play[id].width=q->role==ROLE_BASS?20:q->role==ROLE_PAD?85:55;
        p->play[id].wt_env=q->role==ROLE_PLUCK?78:q->role==ROLE_PAD?34:58;
    }
    if(q->engine==WAVE && q->role==ROLE_PAD) {
        p->modulation[id].rate=14;p->modulation[id].cutoff=25;
    }
    if(q->engine==GRANULAR && q->role==ROLE_TEXTURE)
        s->lfo_rate=16+q->variant*7;
    if(q->engine==SAMPLE && !strcmp(q->name,"Folded tail") && !strcmp(a->sample,factory_sources[2])) {
        p->sample_opts[id].end=64;
        p->output_trim[id]=80;
    }
    if(ladder_model(q->engine) && !strcmp(q->name,"Round ladder bass")) {
        *o=(OscBank){.wave={1,2,0},.level={86,42,67},.tune={24,24,12},
                     .fine={50,46,50},.pulse=37,.contour=83};
        a->cutoff=49;a->resonance=52;a->shape=58;a->decay=29;
        p->keytrack[id]=42;
    }
    if(q->engine==VECTOR && (!strcmp(q->name,"Orbit pad") || !strcmp(q->name,"Polar choir"))) {
        int choir=!strcmp(q->name,"Polar choir");
        set_voice_table(&s->osc[0],choir?2:0);
        set_voice_table(&s->osc[1],choir?3:1);
        s->unison=3;s->detune=choir?16:22;s->warp=choir?8:14;
        s->blend=choir?36:31;s->sub=0;s->lfo_rate=choir?12:9;s->lfo_depth=choir?48:57;
        a->tone=choir?45:53;a->shape=choir?21:15;
        p->play[id].wt_env=choir?26:19;p->play[id].wt_decay=choir?80:70;
    }
    if(q->engine==DX && (!strcmp(q->name,"Porcelain keys") || !strcmp(q->name,"Suitcase tine"))) {
        int suitcase=!strcmp(q->name,"Suitcase tine");
        program_tines(s,suitcase);
        a->attack=0;a->decay=63;a->sustain=87;a->release=suitcase?43:48;
        p->modulation[id]=(VoiceMod){.velocity=16};
    }
    Articulation *art=&p->articulation[id];
    if(q->engine==GRANULAR) {
        art->grain_pairs=q->role==ROLE_PAD?3:q->role==ROLE_TEXTURE?2:1;
        art->grain_width=q->role==ROLE_PAD?58:q->role==ROLE_TEXTURE?77:21;
        art->grain_drift=q->role==ROLE_PAD?7:q->role==ROLE_TEXTURE?14:2;
        if(strstr(q->name,"Freeze") || strstr(q->name,"freeze") || strstr(q->name,"Frozen") || !strcmp(q->name,"Still water")) {
            art->grain_position=!strcmp(q->name,"Orchestra Freeze")?1:!strcmp(q->name,"Still water")?4:
                                !strcmp(q->name,"Frozen vowel")?2:19;
            art->grain_freeze=1;
        }
    }
    if(q->engine==WAVE && (q->role==ROLE_PAD || q->role==ROLE_TEXTURE))
        art->wave_motion=q->role==ROLE_PAD?58:36;
    if(q->engine==PLUCK)
        art->pick_position=q->role==ROLE_BASS?66:20+q->variant*10;
    if(q->engine==ANALOG && (q->role==ROLE_PAD || !strcmp(q->name,"Amber pulse"))) {
        p->pwm_depth[id]=q->role==ROLE_PAD?46:22;
        p->pwm_rate[id]=q->role==ROLE_PAD?12:20;
    }
    if(q->engine>=KICK && q->engine<=HAT)
        art->impact=q->role==ROLE_HARD?82:q->role==ROLE_SOFT?28:q->role==ROLE_TIGHT?63:50;
    if(ladder_model(q->engine) && (!strcmp(q->name,"Dry acid") || !strcmp(q->name,"Rubber sequence"))) {
        int square=!strcmp(q->name,"Rubber sequence");
        art->acid_wave=square?2:1;art->acid_accent=square?71:86;
        p->play[id].legato=1;p->play[id].glide=square?26:24;
        a->cutoff=square?44:38;a->resonance=square?65:82;
        a->decay=square?36:40;a->sustain=85;a->release=8;
        o->contour=square?66:76;
    }
    if(q->engine==CHIP && (!strcmp(q->name,"Counter melody") || !strcmp(q->name,"Arcade fifth"))) {
        int fifth=!strcmp(q->name,"Arcade fifth");
        art->arp_rate=fifth?32:50;art->arp_third=fifth?7:3;art->arp_fifth=fifth?12:7;
        o->wave[0]=2;o->wave[1]=0;o->wave[2]=2;
        o->level[0]=88;o->level[1]=31;o->level[2]=18;
        o->tune[1]=24;o->tune[2]=12;o->sync=o->ring=0;
        art->sid_pulse[0]=fifth?19:31;art->sid_pulse[2]=48;p->pwm_depth[id]=17;
    }
    if(q->engine==KIT && q->variant==3) p->pad[id][0].decay=q->dec;
    if(q->engine==BASS303) {
        art->acid_wave=variant?2:1;art->acid_accent=variant?71:86;
        o->contour=variant?66:76;p->play[id].legato=1;p->play[id].glide=variant?26:24;
    } else if(q->engine==MINID) {
        memset(&s->osc[0],0,sizeof s->osc[0]);
        *o=(OscBank){.wave={1,1,2},.tune={24,24,variant?12:36},.fine={50,55,47},.level={90,73,42},.contour=variant?68:52,.pulse=48};
        p->keytrack[id]=variant?35:74;p->play[id].legato=1;p->play[id].glide=variant?16:27;
    } else if(modern_engine(q->engine)) program_layers(p,id,variant);
    else if(i>=NATIVE_FIRST) native_init_patch(p,id,q->variant,q->name);
    else if(i>=CLUB_FIRST) {classic_dx(s,4+i-CLUB_FIRST);p->mono[id]=i==CLUB_FIRST;}
    if(preset_is_classic(i)) program_classic(p,id,(i-ORIGINAL_COUNT)%CLASSICS_PER_ENGINE);
    if(q->engine==KIT) {
        static const uint8_t drive[KIT_COUNT]={28,21,35,18,32,26};
        static const uint8_t accent[KIT_COUNT]={69,59,73,53,78,67};
        p->timbre[id].drum_color.machine=p->kit[id]>0 && p->kit[id]<USER_KIT;
        p->timbre[id].drum_color.drive=drive[p->kit[id]];
        p->timbre[id].drum_color.accent=accent[p->kit[id]];
    }
    if(q->engine>=KICK && q->engine<=HAT) program_drum(p,id,q);

}
