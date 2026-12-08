/* Oscillator pairs and envelopes are authored together. A delayed upper layer
   can supply a pad's body or a short FM attack without another track. */
typedef struct {
    uint8_t mode[2],tables[2],detail[2],attack[2],decay[2],motion[2];
    int8_t upper_semitones;
    uint8_t mix,voices,spread,width,sub,cross,lfo_rate,lfo_depth;
} LayerDesign;
static const LayerDesign prism_designs[]={
    {{3,1},{0,1},{23,57},{0,5},{51,72},{71,31}, 0,40,3,44,55,47,10,12,39},
    {{1,2},{0,3},{66,26},{1,2},{84,38},{64,83},12,32,3,30,67, 9,17,29,53},
    {{3,3},{3,0},{ 7,79},{0,0},{47,31},{23,68}, 0,40,2,16,24,51,29,14,32},
    {{0,2},{1,3},{ 0,51},{1,0},{36,17},{76,90},12,29,1, 0, 0, 0, 6,33,26},
    {{1,3},{2,3},{34,65},{49,66},{81,91},{17,87}, 0,51,4,36,82, 5, 0,13,73},
    {{2,0},{0,1},{70,18},{0,8},{54,39},{79,26}, 7,29,2,23,49,12,39,26,44},
    {{2,3},{1,3},{29,74},{0,3},{19,46},{92,36},19,22,1, 0, 0, 0, 7,22,37},
    {{3,1},{2,1},{67,73},{61,37},{94,78},{10,87}, 7,49,3,44,88, 3,21, 7,84},
    {{0,2},{2,0},{32,29},{2,0},{64,23},{38,81},12,28,2,12,36, 7,11,18,36},
    {{2,3},{0,3},{29,17},{0,2},{56,45},{88,22}, 0,36,2,17,21,62,20,20,40},
    {{3,0},{3,2},{69,24},{44,63},{78,96},{21,85}, 0,56,4,42,87, 4, 9, 8,81},
    {{1,2},{1,0},{71,35},{0,6},{37,52},{78,24}, 7,34,2,32,53,14,30,34,41}
};
static const LayerDesign alloy_designs[]={
    {{1,2},{2,1},{23,44},{4,0},{78,25},{37,91},12,23,2,12,43, 3,10,16,30},
    {{2,1},{0,3},{62,80},{0,14},{21,80},{84,34}, 7,53,1, 0,38, 0,26,17,38},
    {{3,1},{2,3},{34,71},{34,60},{74,93},{28,90},12,36,3,26,80, 5,11,12,68},
    {{0,2},{0,1},{32,21},{0,1},{56,24},{73,82}, 0,29,1, 0, 3,39,18,22,33},
    {{2,1},{1,2},{37,32},{0,21},{30,78},{86,43}, 0,43,2,11,48, 3, 5,16,31},
    {{1,2},{3,1},{16,62},{1,0},{49,12},{24,92},12,21,1, 0,25, 0, 6,32,19},
    {{0,1},{0,2},{39,20},{7,15},{59,72},{31,75}, 0,38,2,24,52, 8,23,27,49},
    {{1,3},{1,2},{78,49},{46,70},{86,94},{82,13}, 0,53,3,34,89, 3, 4, 9,84},
    {{3,2},{3,1},{57,83},{50, 0},{91,31},{15,92},19,31,2,27,76, 0,35,13,73},
    {{0,1},{0,3},{24,45},{0,9},{64,43},{72,28}, 7,25,2,15,28,44,12,25,27},
    {{2,3},{0,3},{49,22},{0,5},{18,54},{91,32},12,33,1, 0,45, 0,10,19,30},
    {{0,1},{0,2},{55,17},{38,61},{80,91},{34,84}, 0,49,3,27,88, 6, 6,15,63}
};
static void program_layers(Project *p,int id,int variant) {
    Sound *s=&p->sound[id];
    const LayerDesign *d=p->patch[id].type==PRISM?&prism_designs[variant]:&alloy_designs[variant];
    s->layers=LAYER_DEFAULT;
    int type=p->patch[id].type;
    s->routes[0]=(LayerRoute){ROUTE_VELOCITY,type==PRISM?MOD_DETAIL_A:MOD_DETAIL_B,variant%3==0?77:63};
    s->routes[1]=(LayerRoute){ROUTE_WHEEL,variant%2?MOD_BLEND:MOD_CROSS,variant%2?26:78};
    for(int j=0;j<2;j++) {
        memset(&s->osc[j],0,sizeof s->osc[j]);
        if(p->patch[id].type==PRISM || d->mode[j]==3) set_voice_table(&s->osc[j],d->tables[j]);
        s->layers.mode[j]=d->mode[j];s->layers.motion[j]=d->motion[j];
        s->layers.attack[j]=d->attack[j];s->layers.decay[j]=d->decay[j];
    }
    s->warp=d->detail[0];s->layers.detail_b=d->detail[1];s->layers.cross=d->cross;
    s->unison=d->voices;s->detune=d->spread;s->blend=d->mix;s->sub=d->sub;
    s->lfo_rate=d->lfo_rate;s->lfo_depth=d->lfo_depth;
    p->bank[id].tune[1]=24+d->upper_semitones;p->bank[id].fine[1]=d->voices>1?54:50;
    p->play[id].width=d->width;
    p->expression[id].wheel_target=EXPR_POSITION;p->expression[id].wheel_depth=76;
}
