#include "settings.h"
#include <stdlib.h>
#include <string.h>

typedef struct {const char *en,*ru;} Translation;
static const Translation russian[]={
#include "russian.inc"
};
static int compare(const void *key,const void *entry){return strcmp(key,((const Translation *)entry)->en);}
const char *tr(const char *s){
    if(!relay_language || !s || !*s) return s;
    const Translation *t=bsearch(s,russian,sizeof russian/sizeof russian[0],sizeof russian[0],compare);
    return t?t->ru:s;
}
// Atlas order is ASCII, U+0410..044F, then the two forms of Yo.
int next_glyph(const unsigned char **text){
    const unsigned char *p=*text;
    int a=*p++;*text=p;
    if(a>=32 && a<=126) return a-32;
    if((a==0xd0 || a==0xd1) && (*p&0xc0)==0x80){
        int cp=((a&31)<<6)|(*p&63);*text=p+1;
        if(cp>=0x410 && cp<=0x44f)return 95+cp-0x410;
        if(cp==0x401)return 159;
        if(cp==0x451)return 160;
    }else if(a>=0xc2){while((*p&0xc0)==0x80)p++;*text=p;}
    return '?'-32;
}
