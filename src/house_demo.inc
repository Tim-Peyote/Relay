/* Last Lift. The organ owns the low register. Piano voicings share upper
   notes across inversions and leave the bass player's pickups uncovered. */
static int make_house_demo(Project *p) {
    static const LaneSound band[]={
        {"Kick","Warehouse 909",84,50,0,0},{"909 tops","909 Motor City",85,54,1,30},
        {"Organ bass","Lift PCM Organ",91,50,0,0},{"Club piano","Hammer PCM Keys",69,39,24,36},
        {"LA bell","Copper Chime",73,59,50,22},{"OB strings","Notch String",65,57,0,41},
        {"Rim throw","Dub Rim Shell",57,67,74,19}
    };
    static const Section form[]={
        {"Lobby",4,0x0b},{"First lift",8,0x0f},{"Windows",8,0x5f},
        {"Daybreak",4,0x3c},{"Top floor",8,0x7f},{"Doors",4,0x0f}
    };
    static const uint8_t roots[2][4]={{41,37,44,39},{46,39,44,36}};
    static const uint8_t voicing[2][4][4]={
        {{56,60,63,67},{56,60,63,65},{55,58,60,63},{55,58,60,65}},
        {{56,60,61,65},{55,58,62,65},{55,58,60,63},{55,58,61,64}}
    };
    static const Note bass[2][5]={
        {{0,0,114,2},{3,12,93,1},{6,7,105,2},{10,0,111,2},{14,12,89,1}},
        {{1,0,108,2},{5,7,99,1},{7,12,88,1},{10,0,112,3},{15,7,84,1}}
    };
    static const Note hook[]={{3,72,93,2},{9,75,102,3},{15,72,78,1},
        {22,68,93,3},{28,70,85,2},{35,72,99,2},{42,77,106,4},{54,75,87,2},{60,70,92,3}};
    blank(p);
    snprintf(p->name,sizeof p->name,"%s",demos[DEMO_HOUSE].name);
    p->bpm=demos[DEMO_HOUSE].bpm;p->swing=8;p->arrange=1;p->order_length=6;p->master=86;
    p->output_limiter=(PeakSettings){15,216,36};
    p->delaytype=TAPE;p->division=3;p->feedback=39;p->damping=62;p->return_a=65;
    p->bus_time[1].space=PLATE_SPACE;p->room=42;p->room_size=43;p->room_damping=61;
    p->return_b=64;p->return_predelay[1]=16;
    for(int t=0;t<LANES;t++) {
        int id=preset_by_name(band[t].preset);if(id<0) return 0;
        load_preset(p,t,id);snprintf(p->lane_name[t],sizeof p->lane_name[t],"%s",band[t].name);
        p->track[t].level=band[t].level;p->track[t].pan=band[t].pan;
        p->track[t].aux[0]=band[t].delay;p->track[t].aux[1]=band[t].space;
        p->track_color[t]=(uint8_t[]){1,1,2,3,4,5,1}[t];
    }
    p->rack[BASS][0].device=(Insert){COMP,77,36};p->rack_dynamics[BASS][0].key=1;
    p->rack[KEYS][0].device=(Insert){EQ_DEVICE,0,100};p->rack[KEYS][0].eq[0]=(Band){24,11,30};
    p->rack[BED][0].device=(Insert){HIGHPASS,31,86};
    p->rack[ANSWER][0].device=(Insert){DRIVE,26,19};
    master_chain(p,DEMO_HOUSE);
    for(int sc=0;sc<6;sc++) {
        Section s=form[sc];p->order[sc]=sc;p->bars[sc]=s.bars;
        snprintf(p->scene_name[sc],sizeof p->scene_name[sc],"%s",s.name);
        int bridge=sc==3;
        for(int bar=0;bar<s.bars;bar++) {
            int b=bar%4,r=bar*16,root=roots[bridge][b];
            const uint8_t *keys=voicing[bridge][b];
            if(sc==5 && bar==3) {
                hit(p,sc,DRUMS,r,36,117,1);hit(p,sc,BASS,r,41,108,6);
                chord(p,sc,KEYS,r,voicing[0][0],4,92,10);continue;
            }
            if(s.lanes&1) for(int beat=0;beat<4;beat++) {
                if(sc==0 && bar==3 && beat==3) continue;
                hit(p,sc,DRUMS,r+4*beat,36,beat?110:119,1);
            }
            if(s.lanes&2) {
                for(int beat=0;beat<4;beat++) {
                    if(beat%2) hit(p,sc,TOPS,r+beat*4,39,beat==1?106:113,1);
                    int open=sc!=0 && (beat==1 || beat==3);
                    hit(p,sc,TOPS,r+beat*4+2,open?46:42,beat%2?87:74,1);
                    p->timing[sc][TOPS][r+beat*4+2]=1;
                }
                if(bar%4==3 && sc!=5) hit(p,sc,TOPS,r+15,38,78,1);
            }
            if(s.lanes&4) {
                if(bridge) {
                    hit(p,sc,BASS,r,root,100,6);
                    if(b%2) hit(p,sc,BASS,r+11,root+7,85,2);
                } else for(int i=0;i<5;i++) {
                    Note n=bass[(b+(bar>=4))%2][i];
                    int pitch=root+n.pitch;
                    /* Last pickup leads into the next root by a semitone. */
                    if(i==4 && b==3) pitch=roots[0][0]-1;
                    hit(p,sc,BASS,r+n.row,pitch,n.velocity,n.length);
                }
            }
            if(s.lanes&8) {
                if(bridge) chord(p,sc,KEYS,r+(b%2?3:0),keys,4,92,9);
                else {
                    chord(p,sc,KEYS,r+(b%2?2:4),keys,3,101,2);
                    if(sc!=0 || b%2) chord(p,sc,KEYS,r+(b%2?11:10),keys+1,3,85,2);
                    if(bar>=4 && b==2) chord(p,sc,KEYS,r+15,keys,4,80,1);
                }
            }
            if(s.lanes&16) for(unsigned i=0;i<sizeof hook/sizeof *hook;i++) {
                Note n=hook[i];if(n.row/16!=b || (bridge && i%2)) continue;
                hit(p,sc,LEAD,r+n.row%16,n.pitch+(bridge?-5:0),n.velocity,n.length);
            }
            if(s.lanes&32) {
                chord(p,sc,BED,r+(bridge?0:6),keys+1,3,bridge?87:74,bridge?14:6);
                if(sc==4 && bar==6) hit(p,sc,LEAD,r+12,82,81,3);
            }
            if(sc==4 && bar==5) {
                chord(p,sc,KEYS,r+11,(const uint8_t[]){60,63,65,68},4,94,3);
                hit(p,sc,BASS,r+14,44,85,1);
            }
            if(sc==4 && bar==7) {
                hit(p,sc,LEAD,r+4,75,99,3);hit(p,sc,LEAD,r+10,72,91,4);
                p->clip[sc][DRUMS].steps[r+12]=(Step){0};
            }
            if((s.lanes&64) && b%2) {
                hit(p,sc,ANSWER,r+7,52,80,1);
                if(b==3) hit(p,sc,ANSWER,r+13,55,96,1);
            }
        }
        for(int t=0;t<LANES;t++) if(p->clip[sc][t].length) p->clip[sc][t].length=s.bars*16;
    }
    return valid(p);
}
