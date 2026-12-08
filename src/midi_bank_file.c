#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* Flatten SMF SysEx events in place. Input and output have the same maximum
   length: every event carries a delta and length in addition to its payload. */
static int vlq(const uint8_t *data,size_t end,size_t *p,size_t *out) {
    size_t v=0;
    for(int i=0;i<4 && *p<end;i++) {
        unsigned b=data[(*p)++];v=(v<<7)|(b&127);
        if(b<128) {*out=v;return 1;}
    }
    return 0;
}
static size_t be32(const uint8_t *p) {
    return ((size_t)p[0]<<24)|((size_t)p[1]<<16)|((size_t)p[2]<<8)|p[3];
}
int midi_bank_sysex(uint8_t *d,size_t size,size_t *written) {
    if(size<14 || memcmp(d,"MThd",4) || be32(d+4)!=6 || d[8] || d[9]>1) return 0;
    unsigned tracks=(d[10]<<8)|d[11];
    size_t pos=14,output=0;
    for(unsigned t=0;t<tracks;t++) {
        if(size-pos<8 || memcmp(d+pos,"MTrk",4)) return 0;
        size_t length=be32(d+pos+4);pos+=8;
        if(length>size-pos) return 0;
        size_t end=pos+length;int running=0,continued=0;
        while(pos<end) {
            size_t tick,n;
            if(!vlq(d,end,&pos,&tick) || pos>=end) return 0;
            int status=d[pos];
            if(status>=128) pos++;else if(!(status=running)) return 0;
            if(status==0xf0 || status==0xf7 || status==0xff) {
                running=0;
                if(status==0xff) {if(pos>=end) return 0;pos++;}
                if(!vlq(d,end,&pos,&n) || n>end-pos) return 0;
                if(status!=0xff) {
                    if(status==0xf0) {if(continued) return 0;d[output++]=0xf0;}
                    else if(!continued) return 0;
                    memmove(d+output,d+pos,n);output+=n;
                    continued=!output || d[output-1]!=0xf7;
                }
                pos+=n;
            } else {
                if(status>=0xf0 || status<128) return 0;
                n=(status>>4)==12 || (status>>4)==13?1:2;
                if(n>end-pos) return 0;
                for(size_t i=0;i<n;i++) if(d[pos+i]>=128) return 0;
                pos+=n;running=status;
            }
        }
        if(continued) return 0;
    }
    *written=output;return tracks>0 && pos==size && output>0;
}
