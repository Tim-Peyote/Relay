#include "user_presets.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
/* The slot is independent of project and track numbering. Embedded DX and WT data
   travel with it. A sampler keeps its library key, just as a project does. */
typedef struct {
    Patch patch;
    Sound sound;
    OscBank bank;
    DrumPad pads[9];
    VoiceMod modulation;
    uint8_t region[4],timbre[5],mono,kit,filter,pwm_rate,pwm_depth,keytrack;
    SampleEdit sampler;
    PlaySettings play;
    ExpressionMap expression;
    uint8_t output_trim;
    Articulation articulation;
    DrumVoice percussion;
} StoredPatch;
_Static_assert(sizeof(((Project *)0)->sample_opts[0])==4 && sizeof(((Project *)0)->timbre[0])==5,"preset layout");
typedef struct {char name[21];} Entry;
static Entry *entries;
static int count,ready;
static StoredPatch selected;
static CueTrace trace;
const CueTrace *user_trace(void) {return ready?&trace:NULL;}
static Project model;
static int16_t audio[CUE_FRAMES];
static char loaded_name[21];

static void unpack(Project *p,int i,const StoredPatch *s) {
    p->articulation[i]=s->articulation;p->percussion[i]=s->percussion;
    p->output_trim[i]=s->output_trim;
    p->sample_edit[i]=s->sampler;p->play[i]=s->play;p->expression[i]=s->expression;
    p->patch[i]=s->patch;p->sound[i]=s->sound;p->bank[i]=s->bank;p->modulation[i]=s->modulation;
    memcpy(p->pad[i],s->pads,sizeof s->pads);
    memcpy(&p->sample_opts[i],s->region,sizeof s->region);memcpy(&p->timbre[i],s->timbre,sizeof s->timbre);
    p->mono[i]=s->mono;p->kit[i]=s->kit;p->filter_mode[i]=s->filter;
    p->pwm_rate[i]=s->pwm_rate;p->pwm_depth[i]=s->pwm_depth;p->keytrack[i]=s->keytrack;
    p->factory_id_high[i]=p->factory_id[i]=p->preset_ref[i]=0;
}
static uint32_t digest(const void *data,size_t size) {
    const uint8_t *bytes=data;uint32_t hash=2166136261u;
    while(size--) hash=(hash^*bytes++)*16777619u;
    return hash;
}
static int safe_name(const char *s) {
    size_t n=strlen(s);
    if(!n || n>20 || *s==' ' || s[n-1]==' ') return 0;
    for(;*s;s++) if(!isalnum((unsigned char)*s) && *s!=' ' && *s!='-') return 0;
    return 1;
}
static int compare(const void *a,const void *b) {return strcasecmp(((const Entry*)a)->name,((const Entry*)b)->name);}
void user_index(int engine) {
    count=ready=0;free(entries);entries=NULL;
    char path[64];snprintf(path,sizeof path,"presets/%02d",engine);
    DIR *dir=opendir(path);
    if(!dir) return;
    struct dirent *ent;
    size_t cap=0;
    while((ent=readdir(dir))) {
        size_t len=strlen(ent->d_name);
        if(len<5 || len>24 || strcmp(ent->d_name+len-4,".rps")) continue;
        Entry e={0};memcpy(e.name,ent->d_name,len-4);
        if(!safe_name(e.name)) continue;
        if((size_t)count==cap) {
            size_t next=cap?cap*2:16;Entry *tmp=realloc(entries,next*sizeof *entries);
            if(!tmp) break;
            entries=tmp;cap=next;
        }
        entries[count++]=e;
    }
    closedir(dir);
    if(count>1) qsort(entries,count,sizeof *entries,compare);
}
int user_count(void) {return count;}
const char *user_name(int row) {return row>=0 && row<count?entries[row].name:"";}
int user_find(const char *name) {
    for(int i=0;i<count;i++) if(!strcasecmp(name,entries[i].name)) return i;
    return -1;
}
static int read_patch(FILE *f,StoredPatch *s) {
    char tag[8];uint32_t hash;
    if(fread(tag,1,8,f)!=8 || fread(&hash,4,1,f)!=1) return 0;
    size_t size=sizeof *s;
    s->articulation=ARTICULATION_DEFAULT;s->percussion=DRUM_VOICE_DEFAULT;
    s->output_trim=48;play_defaults(&s->play);s->expression=EXPRESSION_DEFAULT;
    if(!memcmp(tag,"RELAYPS1",8)) {
        size=offsetof(StoredPatch,sampler);
        s->sampler=SAMPLE_EDIT_DEFAULT;s->sampler.stereo=0;
    } else if(!memcmp(tag,"RELAYPS2",8)) size=offsetof(StoredPatch,play);
    else if(!memcmp(tag,"RELAYPS3",8)) size=offsetof(StoredPatch,expression);
    else if(!memcmp(tag,"RELAYPS4",8)) size=offsetof(StoredPatch,output_trim);
    else if(!memcmp(tag,"RELAYPS5",8)) size=offsetof(StoredPatch,articulation);
    else if(!memcmp(tag,"RELAYPS6",8)) size=offsetof(StoredPatch,percussion);
    else if(memcmp(tag,"RELAYPS7",8)) return 0;
    if(fread(s,size,1,f)!=1 || digest(s,size)!=hash) return 0;
    if(size<=offsetof(StoredPatch,play) && s->patch.type==GRANULAR) s->sampler.stereo=0;
    return 1;
}
int user_select(int engine,int row) {
    ready=0;
    if(row<0 || row>=count) return 0;
    char path[96];snprintf(path,sizeof path,"presets/%02d/%s.rps",engine,user_name(row));
    FILE *f=fopen(path,"rb");if(!f) return 0;
    uint32_t hash;
    int ok=read_patch(f,&selected) && selected.patch.type==engine && fread(&hash,4,1,f)==1 &&
        fread(audio,sizeof audio,1,f)==1 && fgetc(f)==EOF && digest(audio,sizeof audio)==hash;
    fclose(f);
    if(ok) {blank(&model);unpack(&model,0,&selected);ready=valid(&model);}
    if(ready) cue_trace(audio,&trace);
    if(ready) snprintf(loaded_name,sizeof loaded_name,"%s",user_name(row));
    return ready;
}
const Project *user_model(void) {return ready?&model:NULL;}
const int16_t *user_audio(void) {return ready?audio:NULL;}
void user_apply(Project *p,int i) {
    if(!ready) return;
    unpack(p,i,&selected);
    snprintf(p->user_sound[i],sizeof p->user_sound[i],"%s",loaded_name);
}
int render_user_file(const char *path,const char *sample_path) {
    StoredPatch patch;
    FILE *f=fopen(path,"r+b");if(!f) return 0;
    int ok=read_patch(f,&patch);
    static int16_t take[CUE_FRAMES];
    if(ok) {blank(&song);unpack(&song,0,&patch);ok=valid(&song);}
    if(ok) {
        if(*sample_path) load_sample_asset(sample_path,patch.patch.sample);
        for(int z=0;z<SAMPLE_ZONES;z++) for(int l=0;l<2;l++) {
            const char *name=patch.play.zone[z].wav[l];
            if(*name && resolve_sample(name)<0) {fclose(f);free_samples();return 0;}
        }
        engine_init();
        render_patch_cue(take); /* Silent patches are valid user sounds. */
        uint32_t hash=digest(take,sizeof take);
        ok=!fseek(f,0,SEEK_END) && fwrite(&hash,4,1,f)==1 && fwrite(take,sizeof take,1,f)==1 &&
           !fflush(f) && !fsync(fileno(f));
        decks_close();free_samples();
    }
    return !fclose(f) && ok;
}
int user_store(const Project *p,int i,const char *name,int replace) {
    if(!safe_name(name)) return 0;
    char dir[64],dest[96],tmp[96];
    snprintf(dir,sizeof dir,"presets/%02d",p->patch[i].type);
    if(mkdir("presets",0755) && errno!=EEXIST) return 0;
    if(mkdir(dir,0755) && errno!=EEXIST) return 0;
    snprintf(dest,sizeof dest,"%s/%s.rps",dir,name);
    snprintf(tmp,sizeof tmp,"%s/.save-XXXXXX",dir);
    int fd=mkstemp(tmp);if(fd<0) return 0;
    FILE *f=fdopen(fd,"wb");if(!f) {close(fd);unlink(tmp);return 0;}
    StoredPatch s={.percussion=p->percussion[i],.articulation=p->articulation[i],.output_trim=p->output_trim[i],.expression=p->expression[i],.play=p->play[i],.sampler=p->sample_edit[i],.patch=p->patch[i],.sound=p->sound[i],.bank=p->bank[i],.modulation=p->modulation[i],
        .mono=p->mono[i],.kit=p->kit[i],.filter=p->filter_mode[i],.pwm_rate=p->pwm_rate[i],
        .pwm_depth=p->pwm_depth[i],.keytrack=p->keytrack[i]};
    memcpy(s.pads,p->pad[i],sizeof s.pads);memcpy(s.region,&p->sample_opts[i],sizeof s.region);
    memcpy(s.timbre,&p->timbre[i],sizeof s.timbre);
    int new_voice=drum_voice_changed(s.percussion);
    size_t bytes=new_voice?sizeof s:offsetof(StoredPatch,percussion);
    uint32_t hash=digest(&s,bytes);
    int ok=fwrite(new_voice?"RELAYPS7":"RELAYPS6",1,8,f)==8 && fwrite(&hash,4,1,f)==1 && fwrite(&s,bytes,1,f)==1;
    if(fclose(f)) ok=0;
    char *source="";
    if(s.patch.type==SAMPLE || s.patch.type==GRANULAR)
        for(int j=0;j<nsamples;j++) if(!strcmp(samples[j].name,s.patch.sample)) {source=samples[j].path;break;}
    char *args[]={"/proc/self/exe","--render-user",tmp,source,NULL};
    pid_t child;
    if(ok) ok=posix_spawn(&child,args[0],NULL,NULL,args,environ)==0;
    if(ok) {
        int status;pid_t result;
        do {result=waitpid(child,&status,0);} while(result<0 && errno==EINTR);
        ok=result==child && WIFEXITED(status) && WEXITSTATUS(status)==0;
    }
    if(ok) ok=replace?rename(tmp,dest)==0:link(tmp,dest)==0;
    unlink(tmp);
    if(ok) {int d=open(dir,O_RDONLY);if(d>=0) {fsync(d);close(d);}}
    return ok;
}
int user_remove(int engine,const char *name) {
    if(!safe_name(name)) return 0;
    char path[96];snprintf(path,sizeof path,"presets/%02d/%s.rps",engine,name);
    return unlink(path)==0;
}

/* Factory IDs are append-only. Pinned sounds retain their order within the
   instrument and use a separate preference file from songs and user patches. */
static uint8_t *pinned;
static int prepare_pins(void) {
    if(!pinned) pinned=calloc(preset_count(),1);
    return pinned!=NULL;
}
int preset_pinned(int id) {return pinned && id>=0 && id<preset_count() && pinned[id];}
void read_pins(void) {
    if(!prepare_pins()) return;
    size_t bytes=preset_count();
    memset(pinned,0,bytes);
    FILE *f=fopen("presets/favorites.bin","rb");
    if(!f) return;
    /* Previous builds stored one byte per favorite, padded to 256 bytes. */
    size_t got=fread(pinned,1,bytes,f);
    if(ferror(f) || !got) memset(pinned,0,bytes);
    fclose(f);
}
int toggle_pin(int id) {
    if(id<0 || id>=preset_count() || !prepare_pins()) return 0;
    if(mkdir("presets",0755) && errno!=EEXIST) return 0;
    char tmp[]="presets/.pins-XXXXXX";int fd=mkstemp(tmp);if(fd<0) return 0;
    size_t bytes=preset_count();
    pinned[id]=!pinned[id];
    int ok=write(fd,pinned,bytes)==(ssize_t)bytes && fsync(fd)==0;
    if(close(fd)) ok=0;
    if(ok) ok=rename(tmp,"presets/favorites.bin")==0;
    if(!ok) {pinned[id]=!pinned[id];unlink(tmp);}
    return ok;
}
int browser_presets(int engine,int *ids) {
    int factory[128],n=engine_presets(engine,factory),count=0;
    for(int group=1;group>=0;group--)
        for(int i=0;i<n;i++) if(!!preset_pinned(factory[i])==group) ids[count++]=factory[i];
    return n;
}
