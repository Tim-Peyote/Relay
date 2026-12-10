#include "native_bank.h"
#include "juno_cassette.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *native_model_name(int model) {
    static const char *const names[]={"Yamaha DX7","Korg M1","Roland JUNO-106","Sequential Prophet-5","Oberheim OB-6","Roland JUNO-60","Roland JX-8P","Roland D-50","Roland JP-8000","Jupiter-8 / JP-08","Minimoog Model D","Roland TB-303"};
    return (unsigned)model<sizeof names/sizeof *names ? names[model] : "";
}
void native_bank_close(NativeBank *bank) {
    free(bank->programs);
    *bank=(NativeBank){0};
}
static int unpack7(const uint8_t *in,size_t n,uint8_t *out,size_t cap) {
    size_t written=0;
    while(n) {
        uint8_t mask=*in++;
        n--;
        int count=n<7?(int)n:7;
        if(!count || mask>>count || written+count>cap) return -1;
        for(int i=0;i<count;i++) out[written++]=*in++ | (((mask>>i)&1)<<7);
        n-=count;
    }
    return (int)written;
}
static void patch_name(char *out,const uint8_t *text,int n) {
    for(int i=0;i<n;i++) out[i]=text[i]>=32 && text[i]<127 ? text[i] : ' ';
    while(n && out[n-1]==' ') n--;
    out[n]=0;
}
static int append(NativeBank *b,int model,int slot,const uint8_t *p,int n,int name,int len) {
    if(b->count>=1024 || (b->count && b->programs[0].model!=model)) return 0;
    if((b->count & (b->count-1))==0) {
        size_t cap=b->count?2*b->count:1;
        BankProgram *v=realloc(b->programs,cap*sizeof *v);
        if(!v) return 0;
        b->programs=v;
    }
    BankProgram *v=&b->programs[b->count++];
    v->model=model;v->slot=slot;v->length=n;
    memcpy(v->bytes,p,n);
    if(model==BANK_JUNO106)
        snprintf(v->name,sizeof v->name,"%c%d%d",slot<64?'A':'B',1+slot%64/8,1+slot%8);
    else if(model==BANK_JUNO60) snprintf(v->name,sizeof v->name,"Patch %d%d",1+slot/8,1+slot%8);
    else if(model==BANK_D50) {
        const char alphabet[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-";
        for(int i=0;i<len;i++) v->name[i]=p[name+i]<64?alphabet[p[name+i]]:' ';
        while(len && v->name[len-1]==' ') len--;
        v->name[len]=0;
    } else patch_name(v->name,p+name,len);
    return 1;
}
static int yamaha(NativeBank *b,const uint8_t *s,size_t n) {
    int bulk=n==4104 && s[3]==9 && s[4]==32 && s[5]==0;
    int single=n==163 && s[3]==0 && s[4]==1 && s[5]==27;
    if((!single && !bulk) || s[2]>15) return 0;
    unsigned sum=0;
    for(size_t i=6;i<n-1;i++) sum+=s[i];
    if(sum&127) return 0;
    for(int i=0;i<(bulk?32:1);i++)
        if(!append(b,BANK_DX7,i,s+6+(bulk?128*i:0),bulk?128:155,bulk?118:145,10)) return 0;
    return 1;
}
static int korg(NativeBank *b,const uint8_t *s,size_t n) {
    if(n<7 || (s[2]&0xf0)!=0x30 || s[3]!=0x19) return 0;
    size_t start=5,offset=0;
    int count=1;
    if(s[4]==0x50) {
        if(n<9 || s[5]>3) return 0;
        /* All-data format has a 14-bit sequence length before the packed
           global, combinations, programs and sequencer sections. */
        start=8;count=(s[5]&2)?50:100;offset=861+124*(size_t)count;
    } else if(s[4]==0x4c) {
        if(s[5]>3) return 0;
        start=6;count=(s[5]&2)?50:100;
    } else if(s[4]!=0x40) return 0;
    uint8_t *raw=malloc(n);
    if(!raw) return 0;
    int size=unpack7(s+start,n-start-1,raw,n);
    size_t end=offset+143*(size_t)count;
    size_t expected=end;
    if(s[4]==0x50) expected+=1522+4u*(s[6]+128u*s[7]);
    int ok=size>=0 && (size_t)size==expected;
    for(int i=0;ok && i<count;i++) {
        const uint8_t *program=raw+offset+i*143;
        ok=append(b,BANK_M1,i,program,143,0,10);
        if(ok && s[4]==0x50 && program[10]==2 && program[12]<4) {
            BankProgram *v=&b->programs[b->count-1];
            memcpy(v->bytes+143,raw+21+program[12]*210,210);v->length=353;
        }
    }
    free(raw);
    return ok;
}
static int message(NativeBank *b,const uint8_t *p,size_t n) {
    if(n<7) return 0;
    if(p[1]==0x43) return yamaha(b,p,n);
    if(p[1]==0x42) return korg(b,p,n);
    if(p[1]==0x41 && p[4]==0x21 && p[3]<16 && p[5]==0x20 && p[6]==1) {
        if(p[2]==0x34 && n==11 && b->count && b->programs[b->count-1].model==BANK_JX8P) {
            b->programs[b->count-1].slot=p[8];return 1;
        }
        return p[2]==0x35 && n==67 && append(b,BANK_JX8P,b->count,p+7,59,0,10);
    }
    if(p[1]==0x41)
        return n==24 && p[2]==0x30 && p[3]<16 && append(b,BANK_JUNO106,p[4],p+5,18,0,0);
    if(p[1]!=1 || (p[2]!=0x32 && p[2]!=0x31 && p[2]!=0x2e) || (p[3]!=2 && p[3]!=3)) return 0;
    int ob=p[2]==0x2e, size=ob?1024:p[2]==0x32?133:128;
    int header=p[3]==2?6:4,slot=0;
    if(p[3]==2) {
        if(ob?(p[4]>=10 || p[5]>=100):(p[4]>=10 || p[5]>=40)) return 0;
        slot=p[4]*(ob?100:40)+p[5];
    }
    uint8_t raw[1024];
    return unpack7(p+header,n-header-1,raw,sizeof raw)==size &&
           append(b,ob?BANK_OB6:BANK_PROPHET5,slot,raw,size,ob?107:65,20);
}
/* DT1 packets can straddle structures. Check the addresses and checksum
   before exposing any program to the instrument picker. */
static int roland_image(NativeBank *bank,const uint8_t *bytes,size_t size,int jp) {
    enum { CAP=32768 };
    uint8_t *memory=calloc(2,CAP);
    if(!memory) return 0;
    uint8_t *seen=memory+CAP;
    int ok=1;
    for(size_t pos=0;ok && pos<size;) {
        const uint8_t *p=bytes+pos;
        const uint8_t *tail=memchr(p,0xf7,size-pos);
        if(!tail){ok=0;break;}
        size_t n=(size_t)(tail-p+1);pos+=n;
        int header=jp?10:8,addr=jp?6:5;
        if(n<(size_t)header+3 || p[0]!=0xf0 || p[1]!=0x41 || p[2]>31 ||
           (jp?(p[3]!=0 || p[4]!=6 || p[5]!=0x12):(p[3]!=0x14 || p[4]!=0x12))) {ok=0;break;}
        unsigned sum=0;
        for(size_t i=addr;i<n-1;i++){if(p[i]>127){ok=0;break;}sum+=p[i];}
        if(!ok || (sum&127)){ok=0;break;}
        int address=0;
        for(int i=addr;i<header;i++) address=address*128+p[i];
        size_t count=n-header-2;
        if(jp && p[6]!=2) {
            if(p[6]==1 && (p[7]==0 && (p[8]==0x40 || p[8]==0x41 || p[8]==0x42 || p[8]==0x43)))
                address=(p[8]-0x40)*128+p[9];
            else continue;
        } else address-=jp?2*128*128*128:32768;
        int limit=jp?CAP:448*64;
        if(!jp && address>=limit && address<limit+6400) continue;
        if(address<0 || address>=limit || count>(size_t)(limit-address)){ok=0;break;}
        for(size_t i=0;i<count;i++) {
            if(seen[address+i] && memory[address+i]!=p[header+i]) {ok=0;break;}
            memory[address+i]=p[header+i];seen[address+i]=1;
        }
    }
    int stride=jp?256:448,len=jp?239:448;
    for(int i=0;ok && i<(jp?128:64);i++) {
        uint8_t *valid=seen+i*stride;int touched=memchr(valid,1,len)!=NULL;
        if(touched) ok=!memchr(valid,0,len) && append(bank,jp?BANK_JP8000:BANK_D50,i,memory+i*stride,len,jp?0:384,jp?16:18);
    }
    free(memory);return ok && bank->count;
}
static int hex_nibble(unsigned char c) {
    if(c>='0' && c<='9') return c-'0';
    if(c>='a' && c<='f') return c-'a'+10;
    if(c>='A' && c<='F') return c-'A'+10;
    return -1;
}
/* Each line is a Jupiter-8 Editor/Assigner panel export. The first field is
   the program name, followed by sixty numeric panel settings. */
static int panel_rows(NativeBank *b,const uint8_t *d,size_t size,int model,int extended) {
    int fields=model==BANK_TB303?(extended?11:6):model==BANK_MINID?32:60;
    int separator=model==BANK_JUPITER?',':'\t';
    for(size_t p=0;p<size;) {
        if(b->count==64) return 0;
        size_t start=p;
        while(p<size && d[p]>=32 && d[p]<127 && d[p]!=separator) p++;
        if(p==start || p-start>23 || p>=size || d[p]!=separator) return 0;
        char name[24]={0};memcpy(name,d+start,p-start);
        uint8_t values[12+3*64]={0};
        for(int i=1;i<=fields;i++) {
            if(p>=size || d[p++]!=separator || p>=size || d[p]<'0' || d[p]>'9') return 0;
            unsigned n=0;
            do {n=n*10+d[p++]-'0';if(n>255) return 0;} while(p<size && d[p]>='0' && d[p]<='9');
            if(model==BANK_TB303 && (i==1?(n!=1 && n!=2):(i==7 || i==8)?n>2:n>100)) return 0;
            values[i]=n;
        }
        int bytes=fields+1;
        if(extended) {
            if(p>=size || d[p++]!=separator) return 0;
            while(p<size && d[p]!='\r' && d[p]!='\n') {
                if(p+1>=size || bytes>=(int)sizeof values) return 0;
                int a=hex_nibble(d[p++]),b=hex_nibble(d[p++]);
                if(a<0 || b<0) return 0;
                values[bytes++]=(uint8_t)((a<<4)|b);
            }
            if(bytes==12 || (bytes-12)%3) return 0;
            for(int j=12;j<bytes;j+=3)
                if(values[j]>120 || !values[j+1] || values[j+1]>127 || !values[j+2] || values[j+2]>101) return 0;
        }
        if(p<size && d[p]!='\r' && d[p]!='\n') return 0;
        while(p<size && (d[p]=='\r' || d[p]=='\n')) p++;
        if(!append(b,model,b->count,values,bytes,0,0)) return 0;
        snprintf(b->programs[b->count-1].name,24,"%s",name);
    }
    return b->count>0;
}
#include "cassette_titles.inc"
static void name_factory_tape(NativeBank *bank) {
    uint64_t signature=UINT64_C(14695981039346656037);
    for(int i=0;i<bank->count;i++) {
        const BankProgram *p=&bank->programs[i];
        for(int j=0;j<p->length;j++) signature=(signature^p->bytes[j])*UINT64_C(1099511628211);
    }
    for(unsigned i=0;i<sizeof cassette_titles/sizeof *cassette_titles;i++) {
        if(signature!=cassette_titles[i].signature) continue;
        for(int j=0;j<bank->count;j++)
            snprintf(bank->programs[j].name,sizeof bank->programs[j].name,"%s",cassette_titles[i].names[j]);
        return;
    }
}
int native_bank_read(NativeBank *bank,const char *path) {
    FILE *f=fopen(path,"rb");
    if(!f) return 0;
    uint8_t tag[4];
    if(fread(tag,1,4,f)==4 && !memcmp(tag,"RIFF",4)) {
        fclose(f);
        uint8_t ram[64*28];NativeBank next={0};
        if(!juno_cassette(path,ram)) {
            if(!jupiter_cassette(path,ram)) return 0;
            for(int i=0;i<64;i++) {
                if(!append(&next,BANK_JUPITER,i,ram+28*i,28,0,0)) {native_bank_close(&next);return 0;}
                snprintf(next.programs[i].name,24,"Patch %d%d",1+i/8,1+i%8);
            }
            name_factory_tape(&next);native_bank_close(bank);*bank=next;return 1;
        }
        for(int i=0;i<56;i++) {
            uint8_t raw[18];memcpy(raw,ram+16*i,16);memcpy(raw+16,ram+896+2*i,2);
            if(!append(&next,BANK_JUNO60,i,raw,18,0,0)) {native_bank_close(&next);return 0;}
        }
        name_factory_tape(&next);native_bank_close(bank);*bank=next;return 1;
    }
    long n=fseek(f,0,SEEK_END)==0?ftell(f):-1;
    if(n<=0 || n>2*1024*1024 || fseek(f,0,SEEK_SET)!=0) {fclose(f);return 0;}
    uint8_t *data=malloc((size_t)n);
    int ok=data && fread(data,1,(size_t)n,f)==(size_t)n;
    fclose(f);
    NativeBank next={0};
    size_t length=(size_t)n;
    if(ok && length>=4 && !memcmp(data,"MThd",4)) ok=midi_bank_sysex(data,length,&length);
    int image=ok && length>=7 && data[0]==0xf0 && data[1]==0x41 &&
              ((data[3]==0x14 && data[4]==0x12) || (data[3]==0 && data[4]==6 && data[5]==0x12));
    int panel=ok && length>0 && data[0]>=32 && data[0]<127;
    if(panel) {
        const char header[]="MINIMOOG PANEL 1\n";size_t skip=sizeof header-1;
        if(length>=skip && !memcmp(data,header,skip)) ok=panel_rows(&next,data+skip,length-skip,BANK_MINID,0);
        else if(length>=14 && !memcmp(data,"TB303 PANEL ",12) && (data[12]=='1' || data[12]=='2') && data[13]=='\n') {
            ok=panel_rows(&next,data+14,length-14,BANK_TB303,data[12]=='2');
        } else ok=panel_rows(&next,data,length,BANK_JUPITER,0);
    }
    if(image) ok=roland_image(&next,data,length,data[3]==0);
    for(size_t pos=0;ok && !image && !panel && pos<length;) {
        size_t start=pos++;
        while(pos<length && data[pos]<128) pos++;
        ok=data[start]==0xf0 && pos<length && data[pos]==0xf7 && message(&next,data+start,pos-start+1);
        pos++;
    }
    free(data);
    if(!ok || !next.count) {native_bank_close(&next);return 0;}
    native_bank_close(bank);*bank=next;
    return 1;
}
