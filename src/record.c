#include "interface.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
// Single audio producer, single file writer. The audio callback never waits for flash.
#define CAPACITY (1u << 18)
static int16_t ring[CAPACITY * 2];
static SDL_atomic_t head, tail, enabled, failure;
static SDL_Thread *thread;
static FILE *file;
static char take[64], partial[72];
static uint32_t frames;
static void le16(uint8_t *p, uint16_t v) {
    p[0] = v;
    p[1] = v >> 8;
}
static void le32(uint8_t *p, uint32_t v) {
    le16(p, v);
    le16(p + 2, v >> 16);
}
static int header(void) {
    uint8_t h[44] = {0};
    memcpy(h, "RIFF", 4);
    le32(h + 4, 36 + frames * 4);
    memcpy(h + 8, "WAVEfmt ", 8);
    le32(h + 16, 16);
    le16(h + 20, 1);
    le16(h + 22, 2);
    le32(h + 24, SR);
    le32(h + 28, SR * 4);
    le16(h + 32, 4);
    le16(h + 34, 16);
    memcpy(h + 36, "data", 4);
    le32(h + 40, frames * 4);
    return fseek(file, 0, SEEK_SET) == 0 && fwrite(h, 1, 44, file) == 44 &&
           fseek(file, 0, SEEK_END) == 0;
}
/* Main output and mixer taps share a bounded RAM take. Switching or freeing
   the buffer is synchronized with the callback and its joined mix worker. */
static int16_t *resampled;
static SDL_atomic_t sampling, captured;
static int source_route,source_deck;
enum { TAKE_FRAMES=60*SR };
int resample_source(int deck) {
    if(!SDL_AtomicGet(&sampling) || deck!=source_deck) return -1;
    return source_route;
}
int resample_frames(void) {return SDL_AtomicGet(&captured);}
/* Inspect an offline mixer tap between render calls, before discarding it. */
double resample_mean_square(void) {
    int frames=resample_frames();
    if(!resampled || !frames) return 0;
    double sum=0;
    for(int i=0;i<2*frames;i++) {double x=resampled[i]/32768.;sum+=x*x;}
    return sum/(2*frames);
}
int resample_begin(int source,int deck) {
    if(resampled || source<0 || source>TRACKS+SEND_COUNT) return 0;
    resampled=malloc((size_t)TAKE_FRAMES*2*sizeof *resampled);
    if(!resampled) return 0;
    source_route=source;source_deck=deck;
    SDL_AtomicSet(&captured,0);SDL_AtomicSet(&sampling,1);
    return 1;
}
void resample_block(const float *pcm,int n) {
    int count=SDL_AtomicGet(&captured);
    n=bound(n,0,TAKE_FRAMES-count);
    for(int i=0;i<2*n;i++) {
        float x=pcm[i];
        resampled[2*count+i]=(int16_t)((x>1?1:x< -1?-1:x)*32767.f);
    }
    SDL_AtomicSet(&captured,count+n);
}
const char *resample_label(char *buf,size_t size,int source) {
    if(!source) return "Stereo master";
    if(source<=TRACKS) {snprintf(buf,size,"%02d %s",source,track_name(&song,source-1));return buf;}
    snprintf(buf,size,"Return %c",'A'+source-TRACKS-1);return buf;
}
void capture_block(const float *pcm, int n) {
    if(SDL_AtomicGet(&sampling) && !source_route) resample_block(pcm,n);
    if (!SDL_AtomicGet(&enabled) || SDL_AtomicGet(&failure))
        return;
    unsigned w = SDL_AtomicGet(&head), r = SDL_AtomicGet(&tail);
    if (w - r + (unsigned)n > CAPACITY) {
        SDL_AtomicSet(&failure, 1);
        return;
    }
    for (int i = 0; i < n; i++) {
        int j = ((w + i) & (CAPACITY - 1)) * 2;
        ring[j] = (int16_t)(pcm[i * 2] * 32767.f);
        ring[j + 1] = (int16_t)(pcm[i * 2 + 1] * 32767.f);
    }
    SDL_AtomicSet(&head, (int)(w + n));
}
/* File exports can render much faster than the target storage. Only the
   offline producer can wait for the writer to make room. */
void capture_offline(const float *pcm,int n) {
    while(n>0) {
        int count=n>8192?8192:n;
        while(recording() && !record_failed()) {
            unsigned queued=(unsigned)SDL_AtomicGet(&head)-(unsigned)SDL_AtomicGet(&tail);
            if(queued<=CAPACITY-(unsigned)count) break;
            SDL_Delay(1);
        }
        if(record_failed()) return;
        capture_block(pcm,count);
        pcm+=2*count;n-=count;
    }
}
static int writer(void *unused) {
    (void)unused;
    int ok = 1;
    for (;;) {
        unsigned r = SDL_AtomicGet(&tail), w = SDL_AtomicGet(&head);
        if (w == r) {
            if (!SDL_AtomicGet(&enabled) || SDL_AtomicGet(&failure))
                break;
            SDL_Delay(8);
            continue;
        }
        unsigned off = r & (CAPACITY - 1), n = w - r;
        if (n > CAPACITY - off)
            n = CAPACITY - off;
        if (n > 8192)
            n = 8192;
        if (frames + n > 0x3ffffff0u) {
            ok = 0;
            break;
        }
        size_t done = fwrite(ring + off * 2, 4, n, file);
        frames += done;
        SDL_AtomicSet(&tail, (int)(r + done));
        if (done != n) {
            ok = 0;
            break;
        }
    }
    if (!header() || fflush(file) || fsync(fileno(file)))
        ok = 0;
    if (fclose(file))
        ok = 0;
    file = NULL;
    if (ok && rename(partial, take))
        ok = 0;
    if (!ok)
        SDL_AtomicSet(&failure, 1);
    return 0;
}
int recording(void) {
    return SDL_AtomicGet(&enabled);
}
int record_failed(void) {
    return SDL_AtomicGet(&failure);
}
int record_start(void) {
    if (thread)
        return 0;
    mkdir("recordings", 0755);
    int fd = -1;
    for (int i = 1; i <= 9999; i++) {
        snprintf(take, sizeof take, "recordings/take-%04d.wav", i);
        snprintf(partial, sizeof partial, "%s.part", take);
        if (access(take, F_OK) == 0)
            continue;
        fd = open(partial, O_WRONLY | O_CREAT | O_EXCL, 0644);
        if (fd >= 0 || errno != EEXIST)
            break;
    }
    if (fd < 0)
        return 0;
    file = fdopen(fd, "wb");
    if (!file) {
        close(fd);
        unlink(partial);
        return 0;
    }
    frames = 0;
    if (!header()) {
        fclose(file);
        unlink(partial);
        return 0;
    }
    SDL_AtomicSet(&tail, 0);
    SDL_AtomicSet(&head, 0);
    SDL_AtomicSet(&failure, 0);
    SDL_AtomicSet(&enabled, 1);
    thread = SDL_CreateThread(writer, "WAV writer", NULL);
    if (!thread) {
        SDL_AtomicSet(&enabled, 0);
        fclose(file);
        unlink(partial);
        return 0;
    }
    return 1;
}
const char *record_stop(void) {
    if (!thread)
        return "";
    SDL_LockAudioDevice(device);
    SDL_AtomicSet(&enabled, 0);
    SDL_UnlockAudioDevice(device);
    SDL_WaitThread(thread, NULL);
    thread = NULL;
    return SDL_AtomicGet(&failure) ? "Recording interrupted" : take;
}

/* Publish a complete WAV under a fresh library key, then load it via
   the same reader as an imported take. Keep the capture buffer available after a failed load. */
static int store_take(const int16_t *pcm,int n,int channels,const char *prefix) {
    if(n<2 || nsamples>=BANK || (mkdir("samples",0755) && errno!=EEXIST)) return -1;
    char temp[]="samples/.mic-XXXXXX";int fd=mkstemp(temp);
    if(fd<0) return -1;
    FILE *f=fdopen(fd,"wb");
    if(!f) {close(fd);unlink(temp);return -1;}
    uint8_t h[44]={0};
    memcpy(h,"RIFF",4);le32(h+4,36+n*2*channels);memcpy(h+8,"WAVEfmt ",8);
    le32(h+16,16);le16(h+20,1);le16(h+22,channels);le32(h+24,SR);le32(h+28,2*channels*SR);
    le16(h+32,2*channels);le16(h+34,16);memcpy(h+36,"data",4);le32(h+40,n*2*channels);
    int ok=fwrite(h,sizeof h,1,f)==1 && fwrite(pcm,sizeof *pcm*channels,n,f)==(size_t)n && !fflush(f) && !fsync(fd);
    if(fclose(f)) ok=0;
    int id=-1;
    for(int i=1;ok && i<=9999;i++) {
        char name[40],path[64];snprintf(name,sizeof name,"%s-%04d.wav",prefix,i);
        snprintf(path,sizeof path,"samples/%s",name);
        /* FAT and exFAT cannot hard-link a take. Reserve its name exclusively,
           then atomically replace our empty placeholder in the same directory. */
        int reserve=open(path,O_WRONLY|O_CREAT|O_EXCL,0644);
        if(reserve<0) {if(errno==EEXIST) continue;break;}
        if(close(reserve) || rename(temp,path)) {unlink(path);break;}
        id=load_sample_asset(path,name);
        if(id<0) unlink(path);
        break;
    }
    unlink(temp);return id;
}

int store_mic_sample(const int16_t *pcm,int n) {return store_take(pcm,n,1,"Mic");}
int resample_finish(int save) {
    SDL_LockAudioDevice(device);SDL_AtomicSet(&sampling,0);SDL_UnlockAudioDevice(device);
    int frames=resample_frames();
    int id=save?store_take(resampled,frames,2,"Resample"):-1;
    if(!save || id>=0 || frames<2) {
        free(resampled);resampled=NULL;SDL_AtomicSet(&captured,0);
    }
    return id;
}
