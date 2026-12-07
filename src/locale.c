#include "settings.h"
#include <stdlib.h>
#include <string.h>

typedef struct {const char *en,*ru;} Translation;
static const Translation russian[]={
#include "russian.inc"
};
typedef struct {const char *en,*values[5];} Localized;
static const Localized catalog[]={
#include "languages.inc"
};
static int compare(const void *key,const void *entry){return strcmp(key,*(const char *const*)entry);}
const char *tr(const char *s){
    if(!s || !*s) return s;
    if(relay_language==1) {
        const Translation *t=bsearch(s,russian,sizeof russian/sizeof russian[0],sizeof russian[0],compare);
        return t?t->ru:s;
    }
    if(relay_language>=2 && relay_language<LANGUAGE_COUNT) {
        const Localized *t=bsearch(s,catalog,sizeof catalog/sizeof catalog[0],sizeof catalog[0],compare);
        if(t) return t->values[relay_language-2];
    }
    return s;
}
#include "glyphs.inc"
static int code_index(unsigned cp,const unsigned *codes,int count) {
    int lo=0,hi=count;
    while(lo<hi) {int mid=lo+(hi-lo)/2;if(codes[mid]<cp)lo=mid+1;else hi=mid;}
    return lo<count && codes[lo]==cp?lo:-1;
}
int next_glyph(const unsigned char **text) {
    const unsigned char *p=*text;
    unsigned a=*p++;*text=p;
    if(a>=32 && a<=126) return a-32;
    int n=a>=0xc2 && a<=0xdf?1:a>=0xe0 && a<=0xef?2:a>=0xf0 && a<=0xf4?3:0;
    if(!n) return '?'-32;
    unsigned cp=a&((1u<<(6-n))-1);
    for(int i=0;i<n;i++) {if((*p&0xc0)!=0x80) return '?'-32;cp=(cp<<6)|(*p++&63);}
    *text=p;
    if(cp>=0x410 && cp<=0x44f)return 95+cp-0x410;
    if(cp==0x401)return 159;
    if(cp==0x451)return 160;
    int count=sizeof extra_codes/sizeof extra_codes[0];
    if(relay_language==2 && cp>=0x3400 && cp<=0x9fff) {
        int regional=code_index(cp,chinese_codes,sizeof chinese_codes/sizeof chinese_codes[0]);
        if(regional>=0)return WESTERN_COUNT+count+regional;
    }
    int index=code_index(cp,extra_codes,count);
    return index<0?'?'-32:WESTERN_COUNT+index;
}
