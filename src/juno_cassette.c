#include "juno_cassette.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static unsigned u16(const uint8_t *p) {return p[0]|(unsigned)p[1]<<8;}
static unsigned u32(const uint8_t *p) {return u16(p)|u16(p+2)<<16;}
/* Decode the JUNO-60's 340-baud tape stream. Every byte has its own start
   edge. Each addressed 16-byte RAM row carries an additive checksum. */
static int demodulate(const uint8_t *pcm,size_t n,int channels,int bits,unsigned rate,uint8_t *ram) {
    int stride=channels*bits/8;
    double step=rate/22050.;
    size_t frames=n/stride,count=(size_t)(frames/step);
    if(count<1152*10*60 || count>22050*180) return 0;
    float *signal=malloc(count*sizeof *signal);
    uint8_t *mark=calloc(count,1);
    if(!signal || !mark) {free(signal);free(mark);return 0;}
    for(size_t i=0;i<count;i++) {
        const uint8_t *p=pcm+(size_t)(i*step)*stride;
        signal[i]=bits==8?(int)p[0]-128:(int16_t)u16(p)/256.f;
    }
    enum { W=32 };
    float taps[4][W];
    for(int j=0;j<W;j++) {
        float win=.5f-.5f*cosf(6.2831853f*j/(W-1));
        for(int k=0;k<2;k++) {
            float phase=6.2831853f*j*(k?2380:1360)/22050.f;
            taps[2*k][j]=win*cosf(phase);taps[2*k+1][j]=win*sinf(phase);
        }
    }
    for(size_t i=0;i+W<=count;i++) {
        float a=0,b=0,c=0,d=0;
        for(int j=0;j<W;j++) {float x=signal[i+j];a+=x*taps[0][j];b+=x*taps[1][j];c+=x*taps[2][j];d+=x*taps[3][j];}
        float high=c*c+d*d,low=a*a+b*b;
        mark[i+W/2]=(high>low) | (fmaxf(high,low)>1600.f?2:0);
    }
    free(signal);
    const double period=22050./340.;
    uint8_t bytes[1153];int used=0,ok=0;
    for(size_t i=1;i+(size_t)(11*period)+1<count;i++) {
        if(!(mark[i-1]&1) || (mark[i]&1) || !(mark[i-1]&2)) continue;
        int word=0;
        for(int b=0;b<11;b++) word|=(int)(mark[i-1+(size_t)((b+.5)*period+.5)]&1)<<b;
        if((word&0x601)!=0x600) continue;
        int byte=(word>>1)&255;
        if(!used && byte!=128) continue;
        bytes[used++]=byte;
        if(used>1 && (used-1)%18==0) {
            uint8_t *row=bytes+used-18;unsigned sum=0;
            for(int j=0;j<18;j++) sum+=row[j];
            if(row[0]!=(used-1)/18-1 || (sum&255)) used=0;
        }
        if(used==1153) {
            for(int j=0;j<64;j++) memcpy(ram+j*16,bytes+2+j*18,16);
            ok=1;break;
        }
        i+=(size_t)(10.65*period)-1;
    }
    free(mark);return ok;
}
#include "jupiter_cassette.inc"
static int read_cassette(const char *path,uint8_t *ram,int jupiter) {
    FILE *f=fopen(path,"rb");if(!f) return 0;
    uint8_t h[16];int channels=0,bits=0,ok=0;unsigned rate=0;
    if(fread(h,1,12,f)!=12 || memcmp(h,"RIFF",4) || memcmp(h+8,"WAVE",4)) goto done;
    while(fread(h,1,8,f)==8) {
        unsigned n=u32(h+4);
        if(n>48*1024*1024) break;
        if(!memcmp(h,"fmt ",4)) {
            if(n<16 || fread(h,1,16,f)!=16 || u16(h)!=1) break;
            channels=u16(h+2);rate=u32(h+4);bits=u16(h+14);n-=16;
        } else if(!memcmp(h,"data",4)) {
            if((bits!=8 && bits!=16) || (channels!=1 && channels!=2) || rate<(jupiter?5500u:11025u) || rate>96000 || !n) break;
            uint8_t *raw=malloc(n);
            if(raw && fread(raw,1,n,f)==n) ok=jupiter?jupiter_demodulate(raw,n,channels,bits,rate,ram):demodulate(raw,n,channels,bits,rate,ram);
            free(raw);break;
        }
        if(fseek(f,n+(n&1),SEEK_CUR)) break;
    }
done:
    fclose(f);return ok;
}

int jupiter_cassette(const char *path,uint8_t ram[64*28]) {return read_cassette(path,ram,1);}
int juno_cassette(const char *path,uint8_t ram[1024]) {return read_cassette(path,ram,0);}
