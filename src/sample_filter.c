#include "sample_filter.h"
#include <math.h>
#include <stdlib.h>

/* A fourfold reduction per level costs at most one third of the original PCM.
   The same phase-aligned lowpass serves both offline decimation and playback. */
enum { BANDS=37, HALF=SAMPLE_TAPS/2 };
enum { SINC_RES=128, LOBES=8 };
static float edge_sinc[LOBES*SINC_RES+1];
static float kernels[BANDS][SAMPLE_PHASES][SAMPLE_TAPS];
void init_sample_filter(void) {
    static int ready;
    if(ready) return;
    for(int j=0;j<=LOBES*SINC_RES;j++) {
        double x=j/(double)SINC_RES;
        double win=.42+.5*cos(M_PI*x/LOBES)+.08*cos(2*M_PI*x/LOBES);
        edge_sinc[j]=win*(j?sin(.93*M_PI*x)/(M_PI*x):.93);
    }
    for(int b=0;b<BANDS;b++) for(int p=0;p<SAMPLE_PHASES;p++) {
        double cutoff=.465/(1+b/12.),sum=0;
        for(int j=0;j<SAMPLE_TAPS;j++) {
            double t=j-(HALF-1)-p/(double)SAMPLE_PHASES;
            double window=.42+.5*cos(M_PI*t/HALF)+.08*cos(2*M_PI*t/HALF);
            double tap=window*(fabs(t)<1e-10?2*cutoff:sin(2*M_PI*cutoff*t)/(M_PI*t));
            kernels[b][p][j]=tap;sum+=tap;
        }
        for(int j=0;j<SAMPLE_TAPS;j++) kernels[b][p][j]/=sum;
    }
    ready=1;
}
static float convolve(const float *pcm,int start,int lo,int hi,int wrap,const float *taps) {
    float sum=0;
    if(start>=lo && start+SAMPLE_TAPS<=hi) {
        for(int j=0;j<SAMPLE_TAPS;j++) sum+=pcm[start+j]*taps[j];
    } else {
        for(int j=0;j<SAMPLE_TAPS;j++) {
            int k=start+j;
            if(wrap && (k<lo || k>=hi)) {
                k=(k-lo)%(hi-lo);if(k<0) k+=hi-lo;k+=lo;
            }
            sum+=pcm[bound(k,lo,hi-1)]*taps[j];
        }
    }
    return sum;
}
int prepare_sample_levels(Sample *s) {
    init_sample_filter();
    int total=0,n=s->count;
    for(int i=0;i<SAMPLE_LEVELS && n>=SAMPLE_TAPS;i++) {n=(n+3)/4;total+=n;}
    if(!total) return 1;
    int channels=s->side?2:1;
    float *out=malloc((size_t)total*channels*sizeof(float));
    if(!out) return 0;
    const float *mid=s->pcm,*side=s->side;
    n=s->count;
    for(int i=0;i<SAMPLE_LEVELS && n>=SAMPLE_TAPS;i++) {
        SampleLevel *l=&s->reduced[i];
        l->count=(n+3)/4;l->mid=out;l->side=side?out+l->count:NULL;
        for(int j=0;j<l->count;j++) {
            int start=4*j-(HALF-1);
            out[j]=convolve(mid,start,0,n,0,kernels[BANDS-1][0]);
            if(side) out[l->count+j]=convolve(side,start,0,n,0,kernels[BANDS-1][0]);
        }
        out+=l->count*channels;mid=l->mid;side=l->side;n=l->count;
    }
    return 1;
}
SampleFilter sample_filter(const Sample *s,float rate,int lo,int hi) {
    SampleFilter f={.scale=1,.band=-1};
    float speed=fabsf(rate);
    if(speed<=1.00001f) return f;
    for(int j=0;j<SAMPLE_LEVELS && speed>4 && s->reduced[j].count;j++) {
        int scale=f.scale*4;
        /* Retain enough interior PCM to keep sliced transients isolated. */
        if(hi-lo<2*HALF*scale) break;
        f.level=&s->reduced[j];f.scale=scale;speed*=.25f;
    }
    if(speed>4) f.inverse_speed=1/speed;
    f.band=bound((int)ceilf((speed-1)*12),0,BANDS-1);
    return f;
}
float filtered_pcm(const Sample *s,SampleFilter f,int side,double pos,int lo,int hi,int wrap) {
    const float *pcm=side?s->side:s->pcm;
    int n=s->count;
    if(f.level) {
        n=f.level->count;pcm=side?f.level->side:f.level->mid;
        int guard=HALF*((f.scale-1)/3);
        lo=lo?(lo+guard+f.scale-1)/f.scale:0;
        hi=hi==s->count?n:1+(hi-1-guard)/f.scale;
        pos/=f.scale;
    }
    /* Very short slices can have no safe, prefiltered interior at a large
       transpose. Limit the source window to this slice, including in reverse. */
    if(f.inverse_speed>0) {
        float inv=f.inverse_speed;
        if(wrap && inv*(hi-lo)<.5f) {
            double total=0;for(int j=lo;j<hi;j++) total+=pcm[j];
            return (float)(total/(hi-lo));
        }
        int radius=(int)ceilf(LOBES/inv),center=(int)pos;
        int first=center-radius,last=center+radius;
        if(!wrap) {first=bound(first,lo,hi-1);last=bound(last,lo,hi-1);}
        double sum=0,weight=0;
        for(int j=first;j<=last;j++) {
            int k=j;
            if(wrap && (k<lo || k>=hi)) {k=(k-lo)%(hi-lo);if(k<0) k+=hi-lo;k+=lo;}
            int table=(int)(fabs(pos-j)*inv*SINC_RES);
            if(table>=LOBES*SINC_RES) continue;
            float tap=edge_sinc[table];sum+=tap*pcm[k];weight+=tap;
        }
        return weight>1e-8?(float)(sum/weight):0;
    }
    int i=(int)pos;
    int phase=(int)((pos-i)*SAMPLE_PHASES+.5);
    if(phase==SAMPLE_PHASES) {phase=0;i++;}
    return convolve(pcm,i-(HALF-1),lo,hi,wrap,kernels[f.band][phase]);
}
