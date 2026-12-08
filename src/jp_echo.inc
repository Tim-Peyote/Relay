/* Per-deck stereo patch delay. Two independent programs may overlap on one
   tracker lane. Old notes and songs on the other deck keep their own tails. */
enum { JP_RING=65536 };
typedef struct {
    int program,mode,lag,write,valid,tail;
    float level,feedback,in[MIX_FRAMES];
    int16_t ring[JP_RING][2];
} PatchEcho;
static PatchEcho patch_echo[TRACKS][2];
static void reset_patch_echo(void) {
    for(int t=0;t<TRACKS;t++) for(int s=0;s<2;s++) {
        PatchEcho *e=&patch_echo[t][s];e->program=-1;e->valid=e->write=e->tail=0;
    }
}
static PatchEcho *echo_for(int track,int id,int span) {
    const uint8_t *d=song.sound[id].osc[0].native.data;
    if(song.patch[id].type!=JP8000 || !d[66]) return NULL;
    PatchEcho *pair=patch_echo[track],*e=NULL;
    for(int s=0;s<2;s++) if(pair[s].program==id) e=pair+s;
    if(!e) {
        for(int s=0;s<2;s++) if(!pair[s].tail) {e=pair+s;break;}
        if(!e) return NULL;
        e->program=id;e->valid=e->write=0;memset(e->in,0,span*sizeof(float));
    }
    float time=d[64]/127.f;
    float longest=d[63]==3?.16f:d[63]==4?1.18f:.79f;
    e->mode=d[63];e->lag=1+(int)(SR*(.001f+longest*time*time));e->level=d[66]/127.f*.78f;
    e->feedback=d[65]/127.f*.88f;
    e->tail=e->lag*(2+(int)(48*e->feedback));return e;
}
static int echo_span(PatchEcho *e,float *mid,float *side,int span) {
    if(!e->tail) return 0;
    for(int i=0;i<span;i++) {
        int p=(e->write-e->lag)&(JP_RING-1);
        float left=e->valid>=e->lag?e->ring[p][0]/32768.f:0;
        float right=e->valid>=e->lag?e->ring[p][1]/32768.f:0;
        int pan=e->mode<=2;
        float a=e->in[i]*e->level,b=a;
        if(pan) {
            if(e->mode==1) a=0;else b=0;
            a+=right*e->feedback;b+=left*e->feedback;
        } else {a+=left*e->feedback;b+=right*e->feedback;}
        e->ring[e->write][0]=(int16_t)(fminf(.9999f,fmaxf(-1,a))*32768);
        e->ring[e->write][1]=(int16_t)(fminf(.9999f,fmaxf(-1,b))*32768);
        mid[i]+=.5f*(left+right);side[i]+=.5f*(left-right);
        e->write=(e->write+1)&(JP_RING-1);if(e->valid<JP_RING) e->valid++;
    }
    memset(e->in,0,span*sizeof(float));e->tail=e->tail>span?e->tail-span:0;
    return 1;
}
