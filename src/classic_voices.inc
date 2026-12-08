/* Four voicings per engine in the order of the Classics catalog. The six DX
   operators below are in DX7 storage order (OP6 through OP1). */
static void classic_dx(Sound *s,int voice) {
    static const KeyOperator ops[][6]={
        /* Three pairs: short hammer, dynamic tine and a round, sustained body. */
        {{12,3,7,76,7,{99,86,62,81},{99,32,0}}, {2,0,8,83,4,{99,73,43,69},{99,65,21}},
         {1,0,7,88,6,{98,62,48,67},{99,71,21}}, {1,0,7,98,2,{98,57,38,64},{99,86,55}},
         {3,0,6,75,5,{97,68,43,65},{99,61,17}}, {1,0,6,88,1,{95,50,33,60},{99,84,48}}},
        /* Upper pair makes the fret click; the lower two carry the note. */
        {{8,0,7,83,7,{99,92,76,90},{99,22,0}}, {2,0,7,82,5,{99,83,68,88},{99,49,0}},
         {1,0,7,94,5,{99,76,54,83},{99,61,23}}, {1,0,7,98,2,{99,61,48,81},{99,83,48}},
         {2,0,7,73,5,{99,83,55,80},{99,42,11}}, {1,0,7,87,1,{99,64,43,80},{99,85,58}}},
        /* Three struck tubes decay independently at inharmonic ratios. */
        {{3,51,7,85,5,{99,56,35,48},{99,65,8}}, {1,0,7,95,2,{99,40,29,44},{99,83,36}},
         {5,73,7,76,6,{99,66,41,57},{99,59,3}}, {2,71,8,86,3,{99,49,34,48},{99,76,18}},
         {8,26,7,76,5,{99,71,46,61},{99,53,0}}, {4,9,6,80,3,{99,54,36,51},{99,72,13}}},
        /* Six parallel sines; the last harmonic is key percussion. */
        {{8,0,7,74,3,{99,81,69,90},{99,26,0}}, {6,0,7,64,1,{99,99,99,91},{99,99,99}},
         {4,0,7,72,0,{99,99,99,91},{99,99,99}}, {3,0,7,91,0,{99,99,99,91},{99,99,99}},
         {2,0,7,94,0,{99,99,99,91},{99,99,99}}, {1,0,7,98,0,{99,99,99,91},{99,99,99}}},
        /* 16' under the 8' body. The separate 2 2/3' and 2' contacts
           fall away first, leaving a hollow organ tone between kick drums. */
        {{8,0,7,77,5,{99,88,84,86},{99,13,0}}, {4,0,7,88,4,{99,79,61,83},{99,53,23}},
         {3,0,7,92,3,{99,74,55,83},{99,60,35}}, {2,0,7,94,2,{98,72,48,79},{99,78,58}},
         {0,0,7,84,1,{98,69,48,83},{99,84,74}}, {1,0,7,99,1,{99,71,48,80},{99,90,81}}},
        /* Three modulator/carrier pairs. Short hammer, detuned strings,
           and a quieter octave keep clipped four-note stabs intelligible. */
        {{11,18,7,74,6,{99,86,74,85},{99,24,0}}, {2,0,8,84,3,{99,78,48,73},{99,64,28}},
         {2,0,6,86,5,{99,79,64,76},{99,62,20}}, {1,0,5,91,2,{99,68,46,71},{99,78,35}},
         {1,0,7,84,4,{99,72,54,75},{99,71,27}}, {1,0,9,98,2,{99,68,44,69},{99,85,42}}}
    };
    static const char labels[][11]={"STUDIOTINE","WIRESLAP81","TUBETOWER ","DRAWBAR888","LIFT ORGAN","CLUB PIANO"};
    s->dx[134]=(voice==3 || voice==4)?31:4;s->dx[135]=(uint8_t[]){1,4,2,0,0,1}[voice];
    memcpy(s->dx+145,labels[voice],10);
    for(int op=0;op<6;op++) {
        const KeyOperator *k=&ops[voice][op];
        uint8_t *d=s->dx+op*21;
        memcpy(d,k->rates,4);memcpy(d+4,k->levels,3);d[7]=0;
        d[8]=47;d[10]=voice==3?0:op%2?7:15;d[13]=voice==3?0:2;
        d[15]=k->velocity;d[16]=k->level;d[18]=k->coarse;d[19]=k->fine;d[20]=k->detune;
    }
}

static void program_classic(Project *p,int id,int v) {
    Patch *patch=&p->patch[id];
    Articulation *art=&p->articulation[id];
    Sound *s=&p->sound[id];
    PlaySettings *play=&p->play[id];
    OscBank *bank=&p->bank[id];
    switch(patch->type) {
    case ANALOG:
        p->timbre[id].filter_env.depth=(uint8_t[]){21,59,68,16}[v];
        p->timbre[id].filter_env.attack=(uint8_t[]){36,1,16,5}[v];
        p->timbre[id].filter_env.decay=(uint8_t[]){82,27,42,37}[v];
        play->width=(uint8_t[]){72,0,39,0}[v];s->detune=(uint8_t[]){59,0,34,0}[v];
        p->pwm_depth[id]=(uint8_t[]){57,4,13,0}[v];p->pwm_rate[id]=(uint8_t[]){12,19,21,0}[v];
        p->timbre[id].sub=(uint8_t[]){9,56,8,0}[v];p->mono[id]=v==1 || v==3;
        p->modulation[id]=(VoiceMod){.rate=14,.velocity=(uint8_t[]){21,78,67,18}[v]};
        if(v==3) {play->legato=1;play->glide=22;}
        break;
    case FM:
        p->timbre[id].feedback=(uint8_t[]){38,9,58,18}[v];
        p->timbre[id].fine=(uint8_t[]){0,4,0,41}[v];p->timbre[id].decay=(uint8_t[]){27,36,19,88}[v];
        p->mono[id]=v==0;break;
    case DX: classic_dx(s,v);break;
    case WAVE:
        p->timbre[id].bend=(uint8_t[]){47,86,29,12}[v];
        art->wave_motion=(uint8_t[]){74,0,36,4}[v];
        p->modulation[id]=(VoiceMod){.rate=(uint8_t[]){12,45,19,24}[v],.velocity=(uint8_t[]){29,74,18,53}[v]};
        break;
    case VECTOR: {
        static const struct {int wt[2],unison,detune,blend,warp,sub,rate,depth,width,env,decay;} design[]={
            {{4,4},2,55,34,0,32,7,4,26,5,21},{{2,3},3,18,49,6,0,10,57,83,25,77},
            {{4,5},4,38,56,28,23,22,13,69,48,34},{{1,5},2,13,61,14,0,14,28,60,78,43}
        };
        p->timbre[id].filter_env.depth=(uint8_t[]){56,24,52,15}[v];
        p->timbre[id].filter_env.attack=(uint8_t[]){4,39,8,2}[v];
        p->timbre[id].filter_env.decay=(uint8_t[]){46,78,38,31}[v];
        /* Independent oscillator intervals define the stack before unison. */
        bank->tune[1]=(uint8_t[]){24,36,36,43}[v];
        bank->fine[0]=50;bank->fine[1]=(uint8_t[]){43,49,50,53}[v];
        set_voice_table(&s->osc[0],design[v].wt[0]);set_voice_table(&s->osc[1],design[v].wt[1]);
        s->unison=design[v].unison;s->detune=design[v].detune;s->blend=design[v].blend;
        s->warp=design[v].warp;s->sub=design[v].sub;s->lfo_rate=design[v].rate;s->lfo_depth=design[v].depth;
        play->width=design[v].width;play->wt_env=design[v].env;play->wt_decay=design[v].decay;break;
    }
    case PLUCK:
        art->pick_position=(uint8_t[]){12,32,73,21}[v];break;
    case CHIP: {
        static const OscBank osc[]={
            {{2,0,2},{88,22,16},{24,24,12},{50,50,50},22,0,0,0},
            {{2,2,0},{88,41,18},{24,24,12},{50,58,50},31,0,0,0},
            {{0,2,1},{96,0,0},{24,24,43},{50,50,78},46,0,1,0},
            {{0,2,0},{94,23,12},{24,36,12},{50,50,50},15,0,0,0}
        };
        *bank=osc[v];art->sid_pulse[0]=bank->pulse;art->sid_pulse[1]=65;
        p->pwm_depth[id]=(uint8_t[]){19,72,0,0}[v];p->pwm_rate[id]=(uint8_t[]){34,13,0,0}[v];
        if(v==0) {art->arp_rate=53;art->arp_third=3;art->arp_fifth=10;}
        if(v==3) p->mono[id]=1;
        break;
    }
    case LADDER: {
        static const OscBank osc[]={
            {{1,1,2},{84,68,32},{24,24,36},{50,56,46},47,0,0,54},
            {{1,0,0},{100,0,0},{24,24,24},{50,50,50},50,0,0,87},
            {{2,0,0},{100,0,0},{24,24,24},{50,50,50},50,0,0,69},
            {{1,1,0},{87,70,47},{24,24,12},{50,54,50},50,0,0,49}
        };
        *bank=osc[v];play->legato=1;play->glide=(uint8_t[]){27,24,35,14}[v];
        p->keytrack[id]=(uint8_t[]){69,32,29,22}[v];
        if(v==1 || v==2) {art->acid_wave=v;art->acid_accent=v==1?91:72;}
        break;
    }
    case KIT: {
        /* Kick, snare, clap, rim, low/mid tom, closed/open hat, crash. */
        static const DrumPad pads[4][9]={
            {{24,46,94},{25,44,79},{24,56,85},{27,32,64},{22,51,75},{26,42,72},{25,28,67},{22,65,68},{24,57,59}},
            {{21,84,96},{24,56,80},{24,62,85},{25,35,69},{19,73,85},{25,58,74},{26,23,64},{23,63,69},{21,68,60}},
            {{23,64,95},{25,49,85},{24,54,77},{26,32,69},{21,59,78},{26,51,75},{26,24,66},{24,59,74},{25,76,65}},
            {{23,45,93},{20,65,87},{22,63,79},{24,38,69},{19,68,79},{23,60,76},{23,34,64},{21,72,69},{22,76,60}}
        };
        memcpy(p->pad[id],pads[v],sizeof pads[v]);break;
    }
    case KICK: art->impact=(uint8_t[]){24,94,16,76}[v];break;
    case SNARE: art->impact=(uint8_t[]){96,85,74,22}[v];break;
    case HAT: art->impact=(uint8_t[]){58,77,13,93}[v];break;
    case SAMPLE: {
        SampleEdit *e=&p->sample_edit[id];
        e->mode=(v==0 || v==3)?SAMPLE_SHOT:SAMPLE_GATE;
        if(v==1 || v==2) {
            p->sample_opts[id].loop=1;e->loop_in=v==1?22:34;e->loop_out=v==1?78:84;
            e->fade=v==1?17:31;art->loop_snap=1;
        }
        if(v==3) p->sample_opts[id].end=44;
        break;
    }
    case GRANULAR:
        art->grain_pairs=(uint8_t[]){3,3,2,1}[v];art->grain_width=(uint8_t[]){69,44,85,28}[v];
        s->lfo_rate=(uint8_t[]){12,0,49,62}[v];
        patch->sample_start=(uint8_t[]){15,5,4,1}[v];p->sample_opts[id].end=(uint8_t[]){92,52,84,78}[v];
        break;
    }
}
