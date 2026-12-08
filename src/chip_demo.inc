/* Latchkey uses the Chip oscillator bank on every channel, including drums.
   Patterns and timbres are ordinary editable project data. */
static int make_chip_demo(Project *p) {
    static const char *names[]={"Tri kick","Noise snr","Tri bass","Pulse arp","Pulse lead","Answer","Noise hat"};
    static const char *patches[]={"Triangle Runner","SID Ring Anvil","Triangle Runner","Raster Minor",
        "Ocean Loader PWM","Ocean Loader PWM","SID Ring Anvil"};
    static const Section form[]={{"Wake",4,0x1d},{"Latch",4,0x4f},{"Pursuit",8,0x77},
        {"Float",4,0x38},{"Overrun",8,0x7f},{"Home",4,0x35}};
    static const Note theme[]={{0,72,106,5},{7,75,92,2},{10,77,104,4},{15,75,81,1},
        {18,72,99,4},{25,68,92,3},{30,70,80,2},{32,72,109,6},{40,79,97,5},
        {47,77,79,1},{50,75,104,4},{57,70,88,3},{61,72,94,2}};
    static const Note bridge[]={{2,68,88,7},{12,70,76,3},{18,72,91,9},{30,75,72,2},
        {34,74,89,6},{43,72,77,3},{50,67,92,8},{61,70,83,2}};
    static const int bass[]={41,37,44,39},third[]={3,4,4,4};
    blank(p);
    snprintf(p->name,sizeof p->name,"%s",demos[DEMO_CHIP].name);
    p->bpm=demos[DEMO_CHIP].bpm;p->master=86;p->arrange=1;p->order_length=6;
    p->division=3;p->delaytype=PING;p->feedback=35;p->damping=59;p->return_a=62;
    p->bus_time[1].space=CHAMBER_SPACE;p->room=31;p->room_size=33;p->room_damping=57;p->return_b=62;
    p->return_predelay[1]=11;p->output_limiter=(PeakSettings){27,215,34};
    for(int t=0;t<LANES;t++) {
        int id=preset_by_name(patches[t]);if(id<0) return 0;
        load_preset(p,t,id);mark_preset_edit(p,t);
        snprintf(p->lane_name[t],sizeof p->lane_name[t],"%s",names[t]);
        p->track[t].level=(uint8_t[]){99,91,84,51,55,57,65}[t];
        p->track[t].pan=(uint8_t[]){50,49,50,35,51,70,61}[t];
        p->track[t].aux[0]=(uint8_t[]){0,0,0,13,24,64,0}[t];
        p->track[t].aux[1]=(uint8_t[]){0,33,0,10,17,27,6}[t];
        p->track_color[t]=(uint8_t[]){1,1,2,3,4,5,1}[t];
        p->output_trim[t]=(uint8_t[]){57,58,51,51,51,51,60}[t];p->mono[t]=1;
        p->bank[t]=(OscBank){.wave={0,0,0},.level={94,0,0},.tune={24,24,24},.fine={50,50,50},.pulse=24};
        p->pwm_depth[t]=0;p->articulation[t]=ARTICULATION_DEFAULT;
        memset(&p->timbre[t],0,sizeof p->timbre[t]);p->modulation[t]=(VoiceMod){.rate=20,.velocity=15};
        Patch *v=&p->patch[t];v->attack=0;v->decay=18;v->sustain=68;v->release=8;v->cutoff=87;v->resonance=6;
    }
    p->timbre[DRUMS].pitch_env.depth=86;p->timbre[DRUMS].pitch_env.time=20;
    p->patch[DRUMS].sustain=0;p->patch[DRUMS].decay=24;p->patch[DRUMS].release=16;
    p->bank[TOPS].wave[0]=3;p->bank[TOPS].wave[1]=0;p->bank[TOPS].level[1]=35;p->bank[TOPS].tune[1]=4;
    p->timbre[TOPS].pitch_env.depth=43;p->timbre[TOPS].pitch_env.time=17;
    p->patch[TOPS].decay=17;p->patch[TOPS].sustain=1;p->patch[TOPS].release=14;
    p->bank[ANSWER].wave[0]=3;p->patch[ANSWER].sustain=0;p->patch[ANSWER].decay=8;p->patch[ANSWER].release=4;
    p->bank[BASS].wave[1]=2;p->bank[BASS].level[1]=13;p->bank[BASS].tune[1]=36;p->patch[BASS].cutoff=54;
    p->bank[KEYS].wave[0]=2;p->bank[KEYS].pulse=14;p->patch[KEYS].cutoff=67;
    p->bank[LEAD].wave[0]=2;p->bank[LEAD].pulse=28;p->pwm_depth[LEAD]=24;p->pwm_rate[LEAD]=18;
    p->bank[BED].wave[0]=2;p->bank[BED].pulse=45;p->patch[BED].cutoff=58;
    /* Give the answer and lead different PWM movement on their own oscillators. */
    p->articulation[LEAD].sid_pulse[0]=27;p->articulation[BED].sid_pulse[0]=63;
    p->bank[BED].wave[1]=0;p->bank[BED].tune[1]=36;p->bank[BED].level[1]=25;
    p->pwm_depth[BED]=12;p->pwm_rate[BED]=26;
    p->rack[BASS][0].device=(Insert){COMP,83,35};p->rack_dynamics[BASS][0].key=1;
    master_chain(p,DEMO_CHIP);
    for(int sc=0;sc<6;sc++) {
        Section s=form[sc];p->order[sc]=sc;p->bars[sc]=s.bars;
        snprintf(p->scene_name[sc],sizeof p->scene_name[sc],"%s",s.name);
        for(int bar=0;bar<s.bars;bar++) {
            int b=bar%4,r=bar*16,root=bass[b],final=sc==5 && bar==3;
            if(final) {hit(p,sc,BASS,r,41,95,6);hit(p,sc,LEAD,r,77,101,9);continue;}
            if(s.lanes&1) {
                hit(p,sc,DRUMS,r,38,120,2);hit(p,sc,DRUMS,r+(b==1?10:8),38,106,2);
                if(b==3 && sc>=2) hit(p,sc,DRUMS,r+14,38,81,1);
            }
            if(s.lanes&2) {
                hit(p,sc,TOPS,r+4,73,109,2);hit(p,sc,TOPS,r+12,73,115,2);
                if(b==3) hit(p,sc,TOPS,r+15,72,61,1);
            }
            if(s.lanes&4) {
                hit(p,sc,BASS,r+2,root,103,4);hit(p,sc,BASS,r+7,root+12,82,1);
                hit(p,sc,BASS,r+10,root+7,94,3);
            }
            if(s.lanes&8) {
                int offsets[]={0,third[b],7,12,7,third[b]};
                int start=(s.lanes&16)?8:0;
                for(int n=0;n<6;n++) hit(p,sc,KEYS,r+start+n,root+24+offsets[n],80-(n%3)*7,1);
            }
            if(s.lanes&32 && (b&1)) {hit(p,sc,BED,r+5,root+24+third[b],78,3);hit(p,sc,BED,r+10,root+31,71,2);}
            if(sc==2 && bar==7) {
                hit(p,sc,BED,r+12,67,92,2);hit(p,sc,BED,r+15,70,83,1);
            }
            if(sc==4 && bar==6) {
                hit(p,sc,KEYS,r+1,75,93,2);hit(p,sc,KEYS,r+5,72,76,1);
            }
            if(s.lanes&64) for(int j=2;j<16;j+=4) hit(p,sc,ANSWER,r+j,89,j==6?82:65,1);
        }
        if(s.lanes&16) for(int half=0;half<s.bars/4;half++) {
            Phrase line=(sc==3 || (sc==2 && half==1))?(Phrase)PHRASE(bridge):(Phrase)PHRASE(theme);
            for(int i=0;i<line.count;i++) {
                Note n=line.data[i];if(sc==5 && n.row>=48) continue;
                if(sc==4 && half && n.row>=32) {
                    /* Descend over Ab and Eb before resolving on F. */
                    if(n.row==32) n.pitch=79;
                    if(n.row==40) n.pitch=75;
                    if(n.row==47) n.pitch=72;
                    if(n.row==50) n.pitch=70;
                    if(n.row==57) n.pitch=67;
                    if(n.row==61) n.pitch=65;
                }
                hit(p,sc,LEAD,64*half+n.row,n.pitch,n.velocity,n.length);
            }
        }
        for(int t=0;t<LANES;t++) if(p->clip[sc][t].length) p->clip[sc][t].length=s.bars*16;
    }
    return valid(p);
}
