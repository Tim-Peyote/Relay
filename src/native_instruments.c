#include "native_instruments.h"
#include "native_pcm.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

NativeBank instrument_bank;
int instrument_bank_row;
int native_engine_for(int model) {
    switch(model) {
    case BANK_DX7: return DX;
    case BANK_M1: return PCM_KEYS;
    case BANK_JUNO106: return JUNO;
    case BANK_JUNO60: return JUNO60;
    case BANK_PROPHET5: return PROPHET;
    case BANK_MINID: return MINID;
    case BANK_TB303: return BASS303;
    case BANK_JX8P: return JX8P;
    case BANK_JP8000: return JP8000;
    case BANK_D50: return D50;
    case BANK_JUPITER: return JUPITER;
    case BANK_OB6: return OB_SIX;
    default: return -1;
    }
}
static int have_source(int n) {return native_pcm_source(BANK_M1,n) || n==0 || n==6 || n==89 || n==91 || n==93 || n==94 || n==98 || n==99;}
int native_playable(const BankProgram *v) {
    static const int lens[]={128,143,18,133,1024,18,59,448,239,61,33,7};
    if(v->model<0 || (unsigned)v->model>=sizeof lens/sizeof *lens || native_engine_for(v->model)<0) return 0;
    if(v->model==BANK_TB303 && v->length>=15 && v->length<=204 && (v->length-12)%3==0) return 1;
    if(v->length!=lens[v->model] && !(v->model==BANK_DX7 && v->length==155) &&
       !(v->model==BANK_PROPHET5 && v->length==128) && !(v->model==BANK_JUPITER && v->length==28) && !(v->model==BANK_M1 && v->length==353)) return 0;
    if(v->model==BANK_D50) {
        static const int pcm[]={0,0,1,1,2,3,3};
        for(int t=0;t<((v->bytes[402]==0 || v->bytes[402]==4)?1:2);t++) {
            const uint8_t *common=v->bytes+192*t+128;
            if(common[10]>6) return 0;
            for(int j=0;j<2;j++)
                if((common[46]&pcm[common[10]]&(1<<j)) && !native_pcm_source(BANK_D50,v->bytes[192*t+64*j+7])) return 0;
        }
    }
    if(v->model!=BANK_M1) return 1;
    if(v->bytes[10]==2) {
        if(v->length!=353) return 0;
        int assigned=0;
        for(int i=0;i<30;i++) {
            int sample=v->bytes[143+7*i];if(!sample) continue;
            if(!native_pcm_source(PCM_M1_DRUM,sample)) return 0;
            assigned++;
        }
        return assigned>0;
    }
    return v->bytes[10]<=1 && have_source(v->bytes[12]) && (!v->bytes[10] || have_source(v->bytes[14]));
}
static int modeled_wave(int model,int id) {
    const NativePCM *wave=native_pcm_source(model,id);
    return !wave || wave->modeled;
}
int native_uses_modeled_pcm(const BankProgram *v) {
    if(v->model==BANK_M1 && v->length>=143) {
        if(v->bytes[10]!=2) return modeled_wave(BANK_M1,v->bytes[12]) ||
            (v->bytes[10]==1 && modeled_wave(BANK_M1,v->bytes[14]));
        if(v->length==353) for(int j=0;j<30;j++) {
            int id=v->bytes[143+7*j];
            if(id && modeled_wave(PCM_M1_DRUM,id)) return 1;
        }
    }
    if(v->model==BANK_D50 && v->length==448) {
        static const int pcm[]={0,0,1,1,2,3,3};
        int tones=(v->bytes[402]==0 || v->bytes[402]==4)?1:2;
        for(int t=0;t<tones;t++) {
            const uint8_t *d=v->bytes+192*t, *c=d+128;
            if(c[10]>=7) continue;
            for(int j=0;j<2;j++)
                if((c[46]&pcm[c[10]]&(1<<j)) && modeled_wave(BANK_D50,d[64*j+7])) return 1;
        }
    }
    return 0;
}
const char *native_patch_name(const Project *p,int id) {
    const char *name=p->sound[id].osc[0].native.name;
    return (p->patch[id].type==DX || p->patch[id].type>=PCM_KEYS) && !memcmp(p->sound[id].osc[0].native.tag,"RBN1",4) && memchr(name,0,24) && *name ? name : "Project sound";
}
void native_init_patch(Project *p,int id,int variant,const char *name) {
    Sound *s=&p->sound[id];
    memset(&s->osc[0],0,sizeof s->osc[0]);
    uint8_t *d=s->osc[0].native.data;
    memcpy(s->osc[0].native.tag,"RBN1",4);
    snprintf(s->osc[0].native.name,24,"%s",name);
    switch(p->patch[id].type) {
    case JP8000:
        d[17]=37;d[18]=13;d[23]=variant?25:4;d[25]=64;d[27]=64;d[30]=variant?4:0;
        d[31]=variant?54:69;d[32]=variant?0:92;d[33]=2;d[35]=variant?13:25;d[36]=53;d[37]=60;
        d[39]=2;d[40]=1;d[41]=variant?54:90;d[42]=variant?59:25;d[43]=36;d[44]=64;
        d[46]=variant?111:82;d[47]=variant?0:27;d[48]=62;d[49]=56;d[50]=36;
        d[51]=116;d[52]=64;d[54]=variant?0:27;d[55]=48;d[56]=103;d[57]=variant?19:45;d[59]=d[60]=64;d[61]=1;d[62]=variant?0:24;d[73]=2;
        break;
    case JX8P:
        d[11]=d[16]=32;d[12]=32;d[17]=variant?96:32;d[13]=d[19]=64;d[20]=variant?64:70;
        d[18]=variant?32:0;d[22]=variant?76:0;d[27]=96;d[28]=107;d[29]=79;
        d[34]=variant?59:86;d[35]=variant?66:34;d[37]=68;d[38]=43;d[40]=96;
        d[41]=119;d[43]=variant?0:32;d[46]=30;d[47]=variant?0:32;d[48]=55;d[49]=49;
        d[50]=36;d[52]=variant?0:34;d[53]=67;d[54]=100;d[55]=variant?15:45;
        break;
    case JUPITER:
        d[9]=42;d[16]=2;d[17]=1;d[18]=128;d[19]=variant?129:136;d[20]=variant?2:1;
        d[21]=116;d[23]=variant?105:145;d[24]=variant?142:58;d[25]=156;d[27]=67;d[28]=225;
        d[29]=variant?0:53;d[30]=117;d[31]=111;d[32]=69;d[33]=variant?0:35;
        d[34]=110;d[35]=201;d[36]=variant?25:76;d[46]=variant;d[48]=1;d[51]=variant;
        break;
    case D50:
        d[402]=1;d[406]=d[407]=24;d[408]=d[409]=50;d[416]=100;d[417]=50;
        for(int i=0;i<4;i++) {
            uint8_t *r=d+(i/2)*192+(i%2)*64,*com=d+(i/2)*192+128;
            r[0]=(uint8_t[]){24,24,variant?43:36,variant?48:24}[i];r[1]=50+(i&1)*4;r[2]=11;r[6]=!variant;
            r[8]=variant?43:(i%2?70:21);r[9]=variant?9:7;r[15]=7;r[13]=variant?89:72;r[35]=92;r[36]=65;r[39]=variant?0:30;r[40]=59;r[41]=37;r[43]=43;r[44]=100;r[45]=variant?32:90;r[46]=variant?10:88;r[47]=variant?3:85;
            com[10]=variant?1:0;com[46]=3;com[47]=47;
        }
        break;
    case PCM_KEYS:
        d[12]=variant?0:6;d[13]=0;d[71]=86;d[86]=96;d[89]=variant?68:16;
        d[93]=99;d[94]=54;d[95]=99;d[96]=80;d[97]=99;d[98]=variant?28:6;
        break;
    case JUNO60: {
        /* Separate programs for the 60 panel: moving pulse width and a slow
           string contour, or a dry divided sub with a short plucked VCF. */
        const uint8_t strings[]={17,34,2,68,4,79,14,32,5,55,115,74,78,99,69,12,90,24,0};
        const uint8_t sub[]={8,0,0,58,0,46,36,82,0,44,118,0,57,38,28,106,42,25,0};
        memcpy(d,variant?sub:strings,sizeof strings);
        break;
    }
    case JUNO: {
        const uint8_t settings[]={32,8,2,45,2,72,30,57,8,47,105,4,50,82,30,35,90,25};
        memcpy(d,settings,sizeof settings);
        if(variant) {d[5]=46;d[6]=60;d[7]=85;d[11]=0;d[12]=36;d[13]=28;d[15]=95;d[16]=42;}
        break;
    }
    case OB_SIX:
        d[0]=24;d[1]=variant?12:24;d[2]=variant?127:137;d[3]=variant?222:85;d[4]=199;
        d[5]=125;d[6]=148;d[7]=103;d[8]=81;d[9]=variant?63:0;d[12]=1;d[19]=variant?79:89;
        d[20]=variant?67:35;d[21]=1;d[23]=variant?0:36;d[27]=112;d[29]=174;d[31]=120;
        d[35]=variant?0:22;d[36]=variant?0:35;d[37]=60;d[38]=52;d[39]=46;d[40]=99;d[41]=45;d[42]=45;
        break;
    case PROPHET:
        d[0]=48;d[1]=variant?72:48;d[2]=variant?0:10;d[3]=d[5]=d[12]=1;d[6]=!variant;
        d[8]=56;d[9]=66;d[10]=variant;d[14]=102;d[15]=84;d[17]=variant?45:59;
        d[18]=variant?64:23;d[19]=1;d[20]=1;d[32]=variant?62:24;d[34]=variant;
        d[40]=81;d[43]=variant?0:28;d[44]=variant?0:12;d[45]=56;d[46]=60;
        d[47]=45;d[48]=85;d[49]=33;d[50]=29;d[51]=1;
        break;
    }
}
int acid_pattern_length(const BankProgram *v) {
    return v->model==BANK_TB303 && v->length>=15?(v->length-12)/3:0;
}
int acid_pattern_fits(const Project *p,int scene,int track) {
    const Clip *c=&p->clip[scene][track];
    for(int i=0;i<STEPS;i++)
        if(c->steps[i].note || p->chord[scene][track][i][0] || p->chord[scene][track][i][1] || p->chord[scene][track][i][2]) return 0;
    return 1;
}
void acid_write_pattern(Project *p,int scene,int track,int patch,const BankProgram *v) {
    int length=acid_pattern_length(v);
    Clip *c=&p->clip[scene][track];c->length=length;c->patch=patch;
    for(int i=0;i<length;i++) {
        const uint8_t *d=v->bytes+12+i*3;
        c->steps[i]=d[0]?(Step){.note=d[0],.vel=d[1],.gate=d[2]==101?100:bound(d[2],1,99),.chance=100,.repeat=1}:(Step){0};
        /* The 303 scheduler overlaps a full gate with the following step. */
        p->lengths[scene][track][i][0]=d[0]?1:0;
        p->timing[scene][track][i]=0;
    }
}
int native_apply(Project *p,int id,const BankProgram *v) {
    if(id<0 || id>=PATCHES || !native_playable(v)) return 0;
    int engine=native_engine_for(v->model);
    if(engine==BASS303) {
        const uint8_t *d=v->bytes;
        load_preset(p,id,preset_by_name("Acid Saw Line"));
        p->articulation[id].acid_wave=d[1];
        p->patch[id].cutoff=d[2];p->patch[id].resonance=d[3];
        p->bank[id].contour=d[4];p->patch[id].decay=d[5];p->articulation[id].acid_accent=d[6];
        p->factory_id[id]=p->factory_id_high[id]=p->preset_ref[id]=0;p->user_sound[id][0]=0;
        WaveBank *wave=&p->sound[id].osc[0];
        memcpy(wave->native.tag,"RBN1",4);
        memset(wave->native.data,0,12);
        if(acid_pattern_length(v)) {
            memcpy(wave->native.data,"ACV2",4);
            memcpy(wave->native.data+4,d+7,5);
        }
        snprintf(wave->native.name,sizeof wave->native.name,"%s",v->name);
        return 1;
    }
    p->patch[id]=(Patch){.type=engine,.sustain=100,.cutoff=100,.release=engine==DX?74:55};
    play_defaults(&p->play[id]);p->expression[id]=EXPRESSION_DEFAULT;
    p->modulation[id]=(VoiceMod){0};p->filter_mode[id]=0;p->mono[id]=0;
    p->articulation[id]=ARTICULATION_DEFAULT;p->output_trim[id]=48;
    p->factory_id[id]=p->factory_id_high[id]=p->preset_ref[id]=0;p->user_sound[id][0]=0;
    Sound *s=&p->sound[id];
    memset(&s->osc[0],0,sizeof s->osc[0]);
    if(engine==DX) {
        if(v->length==128) dx_unpack(v->bytes,s->dx);
        else {memcpy(s->dx,v->bytes,155);s->dx[155]=63;}
        sanitize_dx(s->dx);
    } else if(engine==JUPITER && v->length==28) {
        const uint8_t *r=v->bytes;uint8_t *d=s->osc[0].native.data;
        static const uint8_t pots[]={0,18,12,13,14,15,19,21,23,24,25,31,35,9,10,22,26,27,28,29,30,32,33,34,36};
        for(int j=1;j<=24;j++) d[pots[j]]=r[j];
        d[11]=r[25]&3;d[44]=(r[25]>>2)&3;d[45]=(r[25]>>4)&3;
        d[16]=3-(r[25]>>6);d[17]=(r[26]>>2)&3;d[20]=(r[26]>>4)&3;d[50]=(r[26]>>6)&3;
        d[46]=!(r[27]&2);d[48]=!(r[27]&8);d[49]=!(r[27]&16);d[51]=!(r[27]&64);d[52]=!(r[27]&128);
        d[53]=!(r[27]&32);d[60]=!(r[27]&4);memcpy(d+64,r,28);
    } else if(engine==JUNO60) {
        const uint8_t *r=v->bytes;uint8_t *d=s->osc[0].native.data;
        /* The cassette stores 56 groups of sixteen pots, then two switch
           bytes per program. Relay normalizes the panel only at import. */
        static const uint8_t pots[]={13,15,14,12,9,8,11,0,1,2,3,4,6,7,5,10};
        for(int i=0;i<16;i++) d[i]=r[pots[i]]>>1;
        d[1]=127-d[1];
        int sw=r[16],sw2=r[17];
        if(!(sw2&8)) d[15]=0;
        int range=(sw2&64)?4:(sw2&128)?2:1;
        d[16]=range|((sw2&2)?8:0)|((sw2&4)?16:0)|((sw2&32)?32:0)|((sw2&16)?0:64);
        int hp=(sw&8)?0:(sw&16)?2:1;
        d[17]=(!!(sw&2))|((sw&1)?2:0)|((sw&32)?0:4)|((3-hp)<<3);
        d[18]=!!(sw&4); /* The 60 has envelope-driven PWM. */
        memcpy(d+32,r,18);
    } else memcpy(s->osc[0].native.data,v->bytes,v->length);
    memcpy(s->osc[0].native.tag,"RBN1",4);
    snprintf(s->osc[0].native.name,24,"%s",v->name);
    if(engine==MINID) {
        const uint8_t *d=v->bytes;OscBank *o=&p->bank[id];*o=(OscBank){.pulse=50,.contour=d[16]};
        for(int i=0;i<3;i++) {
            int tune=((int)d[i+1]-3)*12+(int)roundf(((int)d[7+i]-70)*.1f);
            o->tune[i]=bound(24+tune,0,48);o->fine[i]=bound(50+(((int)d[7+i]-70)*10-100*(int)roundf(((int)d[7+i]-70)*.1f)),0,100);
            o->wave[i]=d[4+i]<=1?0:d[4+i]<=3?1:2;o->level[i]=bound(d[10+i],0,100);
        }
        p->keytrack[id]=bound(d[24]*33,0,100);p->mono[id]=1;p->play[id].legato=1;
        p->patch[id].cutoff=bound(d[14],0,100);p->patch[id].resonance=bound(d[15],0,100);
        p->patch[id].shape=42;p->patch[id].sustain=bound(d[22],0,100);p->articulation[id].acid_wave=0;
    }
    if(engine==JP8000) {p->mono[id]=!!v->bytes[71];p->play[id].legato=!!v->bytes[72];}
    if(engine==PCM_KEYS) p->mono[id]=v->bytes[11]&1;
    return 1;
}
