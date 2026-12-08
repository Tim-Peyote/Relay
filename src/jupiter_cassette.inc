/* The JP-8 writes 300 baud, eight data bits and two stop bits. Each tone
   starts with a length, group and slot followed by its panel and checksum. */
static int jupiter_demodulate(const uint8_t *pcm,size_t n,int channels,int bits,unsigned rate,uint8_t *ram) {
    unsigned stride=channels*bits/8;
    size_t frames=n/stride,count=(size_t)((double)frames*5500/rate);
    if(count<350000 || count>5500*240) return 0;
    uint8_t *mark=calloc(count,1);
    if(!mark) return 0;
    enum { W=13 };
    float taps[4][W],window[W]={0};
    for(int j=0;j<W;j++) {
        float win=.5f-.5f*cosf(6.2831853f*j/(W-1));
        for(int k=0;k<2;k++) {
            float phase=6.2831853f*j*(k?2100:1330)/5500.f;
            taps[2*k][j]=win*cosf(phase);taps[2*k+1][j]=win*sinf(phase);
        }
    }
    for(size_t i=0;i<count;i++) {
        const uint8_t *p=pcm+(size_t)((uint64_t)i*rate/5500)*stride;
        memmove(window,window+1,(W-1)*sizeof(float));
        window[W-1]=bits==8?(int)p[0]-128:(int16_t)u16(p)/256.f;
        if(i<W-1) continue;
        float a=0,b=0,c=0,d=0;
        for(int j=0;j<W;j++) {float x=window[j];a+=x*taps[0][j];b+=x*taps[1][j];c+=x*taps[2][j];d+=x*taps[3][j];}
        mark[i-W/2]=(c*c+d*d>a*a+b*b);
    }
    const double bit=5500./299.;
    uint8_t packet[35],seen[64]={0};int filled=0,used=0;
    for(size_t i=1;i+(size_t)(11*bit)+2<count && filled<64;i++) {
        if(mark[i] || !mark[i-1]) continue;
        unsigned word=0;
        for(int j=0;j<11;j++) word|=mark[i+(size_t)((j+.5)*bit+.5)]<<j;
        if((word&0x601)!=0x600) continue;
        uint8_t x=(word>>1)&255;
        static const uint8_t header[]={0x40,0,31,128,1};
        if(used<5 && x!=header[used]) {used=x==0x40;packet[0]=0x40;}
        else {
            packet[used++]=x;
            if(used==35) {
                unsigned sum=0;for(int j=3;j<35;j++) sum+=packet[j];
                unsigned slot=packet[5];
                if((sum&255) || slot>=64 || seen[slot]) {free(mark);return 0;}
                memcpy(ram+28*slot,packet+6,28);seen[slot]=1;filled++;used=0;
            }
        }
        i+=(size_t)(10.55*bit)-1;
    }
    free(mark);return filled==64;
}
