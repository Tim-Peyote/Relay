#include "native_pcm.h"
#include "native_bank.h"
#include "settings.h"
#include <math.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>

/* Boot-time personal wave libraries. A voice only reads immutable PCM.
   WAV smpl supplies the key centre, fractional tuning and inclusive loop. */
static NativePCM waves[3][256];
static size_t allocated;
static unsigned le32(const unsigned char *p) {
    return p[0]|(unsigned)p[1]<<8|(unsigned)p[2]<<16|(unsigned)p[3]<<24;
}
static unsigned le16(const unsigned char *p) {return p[0]|(unsigned)p[1]<<8;}
static void read_wave(const char *path,NativePCM *dest) {
    FILE *f=fopen(path,"rb");if(!f) return;
    unsigned char buf[64];NativePCM w={.root=60};
    long audio=-1;
    unsigned length=0,channels=0;
    if(fread(buf,1,12,f)!=12 || memcmp(buf,"RIFF",4) || memcmp(buf+8,"WAVE",4)) goto end;
    while(fread(buf,1,8,f)==8) {
        unsigned n=le32(buf+4);long start=ftell(f);
        if(n>32*1024*1024 || start<0) goto end;
        if(!memcmp(buf,"fmt ",4)) {
            if(n<16 || fread(buf,1,16,f)!=16 || le16(buf)!=1 || le16(buf+14)!=16) goto end;
            channels=le16(buf+2);w.rate=le32(buf+4);
        } else if(!memcmp(buf,"data",4)) {audio=start;length=n;}
        else if(!memcmp(buf,"smpl",4) && n>=36) {
            if(fread(buf,1,36,f)!=36) goto end;
            w.root=le32(buf+12);w.fine=le32(buf+16)/4294967296.f;
            if(le32(buf+28) && n>=60) {
                if(fread(buf,1,24,f)!=24) goto end;
                if(le32(buf+4)==0) {w.loop_start=le32(buf+8);w.loop_end=le32(buf+12)+1;}
            }
        }
        if(fseek(f,start+n+(n&1),SEEK_SET)) goto end;
    }
    if(audio<0 || (channels!=1 && channels!=2) || w.rate<4000 || w.rate>192000 || w.root>127) goto end;
    w.frames=length/(channels*2);
    if(w.frames<2 || length%(channels*2) || allocated+2u*w.frames>96u*1024*1024 || fseek(f,audio,SEEK_SET)) goto end;
    if(w.loop_end>w.frames || w.loop_end<=w.loop_start+1) w.loop_start=w.loop_end=0;
    w.samples=malloc(w.frames*sizeof *w.samples);if(!w.samples) goto end;
    for(unsigned i=0;i<w.frames;) {
        unsigned count=(w.frames-i<sizeof buf/(2*channels))?w.frames-i:sizeof buf/(2*channels);
        if(fread(buf,2*channels,count,f)!=count) {free(w.samples);goto end;}
        for(unsigned j=0;j<count;j++) {
            const unsigned char *p=buf+2*channels*j;
            int x=(int16_t)le16(p);if(channels==2) x=(x+(int16_t)le16(p+2))/2;
            w.samples[i++]=x;
        }
    }
    allocated+=2u*w.frames;*dest=w;
end:
    fclose(f);
}
/* Each table entry has a fixed 20-byte header and little-endian PCM. Read
   the whole factory pack before publishing it, so a truncated update can
   never expose half a library. Personal WAVs always win for the same slot. */
static void read_factory_waves(void) {
    char path[512];
    FILE *f=fopen(relay_asset("factory/model-waves.rwp",path,sizeof path),"rb");
    if(!f) return;
    unsigned char header[20];
    NativePCM staged[3][256]={0};
    unsigned char seen[3][256]={{0}};
    size_t bytes=0;
    int ok=fread(header,1,8,f)==8 && !memcmp(header,"RWP1",4);
    unsigned count=ok?le32(header+4):0;
    ok=count==236;
    for(unsigned i=0;ok && i<count;i++) {
        if(fread(header,1,20,f)!=20) {ok=0;break;}
        unsigned group=header[0],slot=header[1];
        NativePCM w={.root=header[2],.rate=le32(header+4),.frames=le32(header+8),
                     .loop_start=le32(header+12),.loop_end=le32(header+16),.modeled=1};
        if(group>2 || (group<2 && slot>=100) || (group==2 && (slot<1 || slot>44)) ||
           seen[group][slot] || w.root>127 || header[3] || w.rate<4000 || w.rate>96000 ||
           w.frames<2 || w.frames>240000 || w.loop_end>w.frames ||
           (w.loop_end?w.loop_start+1>=w.loop_end:w.loop_start!=0)) {ok=0;break;}
        seen[group][slot]=1;
        bytes+=w.frames*sizeof(int16_t);
        if(bytes>24u*1024*1024) {ok=0;break;}
        if(waves[group][slot].samples) {
            if(fseek(f,2L*w.frames,SEEK_CUR)) ok=0;
            continue;
        }
        w.samples=malloc(w.frames*sizeof(int16_t));
        if(!w.samples) {ok=0;break;}
        staged[group][slot]=w;
        if(fread(w.samples,2,w.frames,f)!=w.frames) ok=0;
    }
    ok=ok && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    for(int g=0;g<3;g++) for(int s=0;s<256;s++) {
        if(!staged[g][s].samples) continue;
        if(ok) waves[g][s]=staged[g][s]; else free(staged[g][s].samples);
    }
}
void native_pcm_load(void) {
    static int loaded;if(loaded) return;loaded=1;
    for(int model=0;model<3;model++) {
        char path[80],dir[40];struct stat st;
        snprintf(dir,sizeof dir,"banks/PCM/%s",model==2?"M1-Drums":model?"D-50":"M1");
        if(stat(dir,&st) || !S_ISDIR(st.st_mode)) continue;
        for(int id=0;id<(model==1?100:256);id++) {
            snprintf(path,sizeof path,"%s/%03d.wav",dir,id);
            read_wave(path,&waves[model][id]);
        }
    }
    read_factory_waves();
}
const NativePCM *native_pcm_source(int model,int id) {
    if((model!=BANK_M1 && model!=BANK_D50 && model!=PCM_M1_DRUM) || (unsigned)id>255) return NULL;
    const NativePCM *w=&waves[model==PCM_M1_DRUM?2:model==BANK_D50][id];return w->samples?w:NULL;
}
float native_pcm_read(const NativePCM *w,double *cursor,float ratio) {
    double pos=*cursor;unsigned end=w->loop_end?w->loop_end:w->frames;
    if(pos>=end) {
        if(!w->loop_end) return 0;
        pos=w->loop_start+fmod(pos-w->loop_start,end-w->loop_start);
    }
    unsigned a=(unsigned)pos;
    *cursor=pos+ratio;
    float t=(float)(pos-a),x=w->samples[a];
    if(!t) return x/32768.f;
    /* Four-point Hermite interpolation for transposed partials. The two
       lookahead taps stay inside the loop even on its last sample. */
    unsigned b=a+1<end?a+1:w->loop_end?w->loop_start:a;
    unsigned c=b+1<end?b+1:w->loop_end?w->loop_start:b;
    unsigned z=a?a-1:0;
    if(w->loop_end && a==w->loop_start) z=end-1;
    float y=w->samples[b],d=y-x;
    float m0=.5f*(y-w->samples[z]),m1=.5f*(w->samples[c]-x);
    return (x+t*(m0+t*(3*d-2*m0-m1+t*(m0+m1-2*d))))/32768.f;
}
