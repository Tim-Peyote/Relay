#include "settings.h"
#include "relay.h"
#include "factory_cues.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char path[]="factory/cues-v2.pcm";
static int16_t *bank;
static CueTrace *traces;
static int16_t user_cues[2][CUE_FRAMES];
static int user_side;
static int voice=-1, position, old_voice=-1, old_position, crossfade;
enum { FADE=160 };

int render_patch_cue(int16_t *take) {
    static const int hits[]={36,42,38,46,36,39};
    int engine=song.patch[0].type;
    int id=patch_preset(&song,0);
    int bass=id>=0 ? preset_role(id)==ROLE_BASS : ladder_model(engine);
    int note=bass?43:instrument_key(engine);
    reset_transport();
    reset_master_history();
    /* 31-tap Blackman half-band before 48 -> 24 kHz. Keep the 15-sample
       group delay constant across blocks. Only odd offsets are nonzero. */
    static const float taps[7]={0.312636221f, -0.090107758f, 0.040107790f, -0.017917197f, 0.007100923f, -0.002230306f, 0.000410327f};
    float mono[30+512]={0};
    int peak=0;double loudest=0;
    for(int offset=0;offset<2*CUE_FRAMES;offset+=512) {
        if(engine==KIT && offset%12288==0) audition_patch(0,0,hits[offset/12288]);
        else if(engine>=KICK && engine<=HAT && song.percussion[0].model) {
            if(offset==0 || offset==24576 || offset==36864)
                midi_note(0,note,offset==0?101:offset==24576?54:118);
        } else if(engine!=KIT && !offset) midi_note(0,note,105);
        else if(engine!=KIT && offset==49152) midi_note(0,note,0);
        float out[1024];int16_t *pcm=take+offset/2;double energy=0;
        render(out,512);
        for(int j=0;j<512;j++) mono[30+j]=.5f*(out[2*j]+out[2*j+1]);
        for(int j=0;j<256;j++) {
            const float *mid=mono+2*j+15;
            float x=.5f*mid[0];
            for(int k=0;k<7;k++) x+=taps[k]*(mid[-2*k-1]+mid[2*k+1]);
            if(!isfinite(x)) return 0;
            float fade=fminf(1,(CUE_FRAMES-(offset/2+j))/160.f);
            pcm[j]=(int16_t)lrintf(fmaxf(-1,fminf(1,x))*32767*fade);
            energy+=(double)pcm[j]*pcm[j];
            if(abs(pcm[j])>peak) peak=abs(pcm[j]);
        }
        memcpy(mono,mono+512,30*sizeof *mono);
        loudest=fmax(loudest,energy/256);
    }
    if(peak<1) return 0;
    float gain=fminf(17000.f/peak,4200.f/sqrtf(loudest));
    for(int n=0;n<CUE_FRAMES;n++) take[n]=(int16_t)lrintf(take[n]*gain);
    return 1;
}

int make_factory_cues(void) {
    if(!load_factory_sources()) return 0;
    blank(&song);engine_init();
    FILE *f=fopen(path,"wb");
    if(!f) return 0;
    uint32_t count=preset_count();
    int ok=fwrite("RELAYCU1",1,8,f)==8 && fwrite(&count,sizeof count,1,f)==1;
    int16_t take[CUE_FRAMES];
    for(int i=0;ok && i<(int)count;i++) {
        blank(&song);load_preset(&song,0,i);
        if(!render_patch_cue(take)) {fprintf(stderr,"Silent factory preview: %s\n",preset_name(i));ok=0;break;}
        if(fwrite(take,sizeof take,1,f)!=1) ok=0;
    }
    if(fclose(f)) ok=0;
    decks_close();free_samples();
    return ok;
}

void cue_trace(const int16_t *pcm,CueTrace *trace) {
    int peaks[CUE_BINS],maximum=1;
    for(int b=0;b<CUE_BINS;b++) {
        int peak=0;
        for(int j=b*CUE_FRAMES/CUE_BINS;j<(b+1)*CUE_FRAMES/CUE_BINS;j++)
            if(abs(pcm[j])>peak) peak=abs(pcm[j]);
        peaks[b]=peak;if(peak>maximum) maximum=peak;
    }
    for(int b=0;b<CUE_BINS;b++) trace->peak[b]=255*peaks[b]/maximum;
    int start=64;
    while(start<CUE_FRAMES/2 && abs(pcm[start])<maximum/2) start++;
    for(int b=0;b<CUE_BINS;b++) trace->cycle[b]=127*pcm[start+b]/maximum;
}
int read_factory_cues(void) {
    char resolved[4096];FILE *f=fopen(relay_asset(path,resolved,sizeof resolved),"rb");
    if(!f) return 0;
    char header[8];uint32_t count=0;
    int ok=fread(header,1,8,f)==8 && !memcmp(header,"RELAYCU1",8) &&
           fread(&count,sizeof count,1,f)==1 && count==(unsigned)preset_count();
    if(ok) {
        bank=malloc(count*CUE_FRAMES*sizeof *bank);traces=calloc(count,sizeof *traces);
        ok=bank && traces && fread(bank,CUE_FRAMES*sizeof *bank,count,f)==count && fgetc(f)==EOF;
    }
    fclose(f);
    if(!ok) {free(bank);free(traces);bank=NULL;traces=NULL;return 0;}
    for(unsigned i=0;i<count;i++) {
        cue_trace(bank+i*CUE_FRAMES,&traces[i]);
    }
    return 1;
}
const CueTrace *factory_trace(int i) {return traces && i>=0 && i<preset_count()?traces+i:NULL;}
void stop_factory_cue(void) {
    if(voice>=0) {old_voice=voice;old_position=position;crossfade=FADE;}
    voice=-1;
}
int play_factory_cue(int i) {
    if(!factory_trace(i)) return 0;
    stop_factory_cue();voice=i;position=0;return 1;
}
void play_user_cue(const int16_t *pcm) {
    stop_factory_cue();
    user_side^=1;
    memcpy(user_cues[user_side],pcm,sizeof user_cues[0]);
    voice=preset_count()+user_side;position=0;
}
static float cue_sample(int *id,int *pos) {
    if(*id<0) return 0;
    int j=*pos/2;
    const int16_t *pcm=*id>=preset_count()?user_cues[*id-preset_count()]:bank+*id*CUE_FRAMES;
    float x=pcm[j];
    if((*pos&1) && j+1<CUE_FRAMES) {
        float sum=x+pcm[j+1];
        x=j && j+2<CUE_FRAMES ? (9*sum-pcm[j-1]-pcm[j+2])*.0625f : .5f*sum;
    }
    if(++*pos==2*CUE_FRAMES) *id=-1;
    return x/32768.f;
}
void mix_factory_cue(float *out,int frames) {
    for(int j=0;j<frames && (voice>=0 || crossfade);j++) {
        float gain=position<FADE?position/(float)FADE:1;
        float cue=gain*cue_sample(&voice,&position);
        if(crossfade) cue+=cue_sample(&old_voice,&old_position)*(crossfade--/(float)FADE);
        for(int c=0;c<2;c++) {
            float x=out[2*j+c]+cue;
            out[2*j+c]=fminf(.99f,fmaxf(-.99f,x));
        }
    }
}
