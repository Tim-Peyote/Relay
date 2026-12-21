#include "settings.h"
#include "sample_filter.h"
#include "handheld.h"
#include "interface.h"
#include <SDL.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
Sample samples[BANK];
int nsamples;
static int usedframes;
const char *const factory_sources[FACTORY_SOURCES]={
    "Factory/Relay reed.wav","Factory/Felt tine.wav","Factory/Glass strike.wav",
    "Factory/Bowed wire.wav","Factory/Vowel ensemble.wav","Factory/Orchestra stab.wav",
    "Factory/House organ.wav","Factory/Tape flute.wav"
};
const char *sample_title(const char *path) {
    const char *base=strrchr(path,'/');
    base=base?base+1:path;
    if(strspn(base,"0123456789abcdef")==16 && base[16]=='-') return base+17;
    return base;
}
static int factory_asset(const char *name) {return !strncmp(name,"Factory/",8);}
enum { PCM_BUDGET=16*1024*1024 };
static const Project *preparing;
int sample_by_name(const char *name) {
    if(name[0]) for(int i=0;i<nsamples;i++) if(!strcmp(name,samples[i].name)) return i;
    return -1;
}
static int index_sample(const char *file,const char *name) {
    int i=sample_by_name(name);
    if(i>=0) return i;
    if(nsamples>=BANK || strlen(file)>=sizeof samples[0].path || strlen(name)>=sizeof samples[0].name) return -1;
    i=nsamples++;
    snprintf(samples[i].name,sizeof samples[i].name,"%s",name);
    snprintf(samples[i].path,sizeof samples[i].path,"%s",file);
    return i;
}
/* UI thread only. Both audio racks keep stable integer IDs, even after eviction. */
static int room_for(int floats) {
    if(floats>PCM_BUDGET) return 0;
    if(floats<=PCM_BUDGET-usedframes) return 1;
    uint8_t pinned[BANK]={0};
    if(preparing) for(int k=0;k<PATCHES*PATCH_MEDIA;k++) {
        int i=sample_by_name(project_media(preparing,k));
        if(i>=0) pinned[i]=1;
    }
    SDL_LockAudioDevice(device);
    pin_deck_samples(pinned);
    SDL_UnlockAudioDevice(device);
    for(int i=0;i<nsamples && floats>PCM_BUDGET-usedframes;i++) {
        Sample *s=&samples[i];
        if(pinned[i] || !s->pcm || factory_asset(s->name)) continue;
        usedframes-=s->count*(s->side ? 2 : 1);
        SDL_free(s->pcm);
        free(s->reduced[0].mid);
        memset(s->reduced,0,sizeof s->reduced);
        s->pcm=s->side=NULL;
        s->count=0;
    }
    return floats<=PCM_BUDGET-usedframes;
}
int load_sample_asset(const char *file, const char *name) {
    int id=sample_by_name(name);
    if(id>=0 && samples[id].pcm) return id;
    if((id<0 && nsamples>=BANK) || strlen(name)>=sizeof samples[0].name ||
       strlen(file)>=sizeof samples[0].path) return -1;
    struct stat st;
    if (stat(file, &st) || !S_ISREG(st.st_mode) || st.st_size > 32 * 1024 * 1024)
        return -1;
    SDL_AudioSpec spec;
    Uint8 *wav = NULL;
    Uint32 bytes = 0;
    if (!SDL_LoadWAV(file, &spec, &wav, &bytes))
        return -1;
    SDL_AudioCVT cvt;
    int channels=spec.channels==1?1:2;
    int res = SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq, AUDIO_F32SYS, channels, SR);
    if (res < 0 || !bytes || (double)bytes * cvt.len_ratio / 4 > PCM_BUDGET ||
        (uint64_t)bytes * cvt.len_mult > 128u * 1024 * 1024) {
        SDL_FreeWAV(wav);
        return -1;
    }
    /* The recorder already produces 48 kHz signed PCM. Decode that common
       path straight into the final planes, without a second full float WAV. */
    int direct=spec.freq==SR && spec.channels==channels && spec.format==AUDIO_S16SYS;
    int floats=direct?bytes/2:bytes/4;
    Uint8 *converted=NULL;
    if(!direct && res>0) {
        cvt.len=bytes;cvt.buf=SDL_malloc((size_t)bytes*cvt.len_mult);
        if(!cvt.buf) {SDL_FreeWAV(wav);return -1;}
        memcpy(cvt.buf,wav,bytes);SDL_FreeWAV(wav);wav=NULL;
        if(SDL_ConvertAudio(&cvt)<0) {SDL_free(cvt.buf);return -1;}
        converted=cvt.buf;floats=cvt.len_cvt/4;
    }
    if(floats<2*channels || floats%channels || (!factory_asset(name) && !room_for(floats))) {
        SDL_free(converted);SDL_FreeWAV(wav);return -1;
    }
    Sample decoded={.count=floats/channels};
    Sample *s=&decoded;
    const float *lr=(const float *)(converted?converted:wav);
    const int16_t *pcm=(const int16_t *)wav;
    if(converted && channels==1) {
        s->pcm=SDL_realloc(converted,(size_t)floats*sizeof(float));
        if(!s->pcm) s->pcm=(float *)converted;
        lr=s->pcm;converted=NULL;
    } else s->pcm=SDL_malloc((size_t)floats*sizeof(float));
    if(!s->pcm) {SDL_FreeWAV(wav);SDL_free(converted);return -1;}
    if(channels==2) s->side=s->pcm+s->count;
    for(int i=0;i<s->count;i++) {
        int j=i*channels;
        float l=direct?pcm[j]/32768.f:lr[j];
        float r=channels==1?l:direct?pcm[j+1]/32768.f:lr[j+1];
        if(!isfinite(l) || !isfinite(r)) {SDL_free(s->pcm);SDL_free(converted);SDL_FreeWAV(wav);return -1;}
        s->pcm[i]=channels==1?l:.5f*l+.5f*r;
        if(s->side) s->side[i]=.5f*l-.5f*r;
    }
    SDL_free(converted);SDL_FreeWAV(wav);
    if(id<0) id=index_sample(file,name);
    if(id<0) {SDL_free(s->pcm);return -1;}
    if(!prepare_sample_levels(s)) {SDL_free(s->pcm);return -1;}
    memcpy(samples[id].reduced,s->reduced,sizeof s->reduced);
    samples[id].count=s->count;
    samples[id].side=s->side;
    samples[id].pcm=s->pcm;
    if(!factory_asset(name)) usedframes+=s->count*channels;
    return id;
}
int resolve_sample(const char *name) {
    int id=sample_by_name(name);
    if(id>=0) return samples[id].pcm ? id : load_sample_asset(samples[id].path,samples[id].name);
    char factory[4096];
    const char *base=name,*folder="samples";
    if(!strncmp(name,"Factory/",8)) {folder=relay_asset("factory",factory,sizeof factory);base+=8;}
    else if(!strncmp(name,"GB/",3)) {folder=grain_root(0);base+=3;}
    else if(!strncmp(name,"REC/",4)) {folder=grain_root(1);base+=4;}
    if(!*folder || !*base || *base=='.' || strchr(base,'/')) return -1;
    char path[320];
    if(snprintf(path,sizeof path,"%s/%s",folder,base)>=(int)sizeof path) return -1;
    struct stat st;
    if(base==name && stat(path,&st)<0 && errno==ENOENT) {
        const char *dir=relay_asset("factory/session-samples",factory,sizeof factory);
        if(snprintf(path,sizeof path,"%s/%s",dir,name)>=(int)sizeof path) return -1;
    }
    return load_sample_asset(path,name);
}
int prepare_project_samples(const Project *p,char *error,int size) {
    preparing=p;
    int ok=1;
    for(int k=0;k<PATCHES;k++) {
        const Patch *patch=&p->patch[k];
        if((patch->type==SAMPLE || patch->type==GRANULAR) && patch->sample[0] && resolve_sample(patch->sample)<0) {
            snprintf(error,size,"WAV unavailable: %s",patch->sample);
            ok=0;break;
        }
        if(patch->type==KIT || (patch->type==SAMPLE && p->play[k].keymap))
            for(int z=0;ok && z<SAMPLE_ZONES;z++) for(int l=0;l<2;l++) {
                const char *name=p->play[k].zone[z].wav[l];
                if(*name && resolve_sample(name)<0) {snprintf(error,size,"WAV unavailable: %s",name);ok=0;break;}
            }
        if(!ok) break;
    }
    preparing=NULL;
    return ok;
}
static void scan(const char *folder, const char *prefix) {
    struct dirent **list = NULL;
    int n = scandir(folder, &list, NULL, alphasort);
    for (int i = 0; i < n; i++) {
        const char *name = list[i]->d_name;
        int len = strlen(name);
        char path[320], key[100];
        if (len > 4 && !strcasecmp(name + len - 4, ".wav") &&
            snprintf(key, sizeof key, "%s%s", prefix, name) < (int)sizeof key &&
            snprintf(path, sizeof path, "%s/%s", folder, name) < (int)sizeof path)
            index_sample(path, key);
        free(list[i]);
    }
    free(list);
}
int load_factory_sources(void) {
    int ok=1;
    for(int i=0;i<FACTORY_SOURCES;i++) {
        char path[128];
        snprintf(path,sizeof path,"factory/%s",factory_sources[i]+8);
        char full[4096];
        if(load_sample_asset(relay_asset(path,full,sizeof full),factory_sources[i])<0) ok=0;
    }
    return ok;
}
void scan_samples(void) {
    load_factory_sources();
    scan("samples", "");
    if (*grain_root(0)) scan(grain_root(0), "GB/");
    if (*grain_root(1)) scan(grain_root(1), "REC/");
}
void drop_samples_after(int keep) {
    while (nsamples > keep) {
        Sample *s = &samples[--nsamples];
        if(!factory_asset(s->name)) usedframes -= s->count*(s->side?2:1);
        SDL_free(s->pcm);
        free(s->reduced[0].mid);
        *s = (Sample){0};
    }
}
void free_samples(void) {
    for (int i=0;i<nsamples;i++) {free(samples[i].reduced[0].mid);SDL_free(samples[i].pcm);}
}
