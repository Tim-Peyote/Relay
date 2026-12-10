#include "handheld.h"
#include "library.h"
#include "settings.h"
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <SDL.h>
char library_slots[32][21];
LibraryPatternMap library_patterns[32];
int project_slots[32], project_count, library_bpm[32], has_deleted, has_drafts;
static const char draft_dir[] = "projects/drafts";
static struct {
    int present, readable;
    struct stat file;
} index_cache[32];
static const char trash_dir[] = "projects/deleted";
static int ends(const char *name, const char *ext);
Entry *entries;
int nentries, entry_index, browse_kind, browse_sd;
char browdir[512];
static char root[512];
static int contains_projects(const char *path) {
    DIR *d=opendir(path);
    if (!d) return 0;
    struct dirent *e;
    int found=0;
    while ((e=readdir(d))) if(e->d_name[0]!='.' && ends(e->d_name,".rly")) {found=1;break;}
    closedir(d);
    return found;
}
/* A handoff owns one snapshot until its atomic write succeeds. Deck B cannot
   be replaced again until that write completes. Only the UI calls these APIs. */
static Project draft_snapshot;
static int draft_pending, draft_slot;
static char draft_path[160];
static SDL_Thread *draft_thread;
static int write_live_draft(void *unused) {
    (void)unused;
    if ((mkdir("projects",0755) && errno!=EEXIST) ||
        (mkdir(draft_dir,0755) && errno!=EEXIST)) return 0;
    if(!draft_path[0]) {
        char title[sizeof draft_snapshot.name];
        snprintf(title,sizeof title,"%s",draft_snapshot.name[0]?draft_snapshot.name:"Untitled");
        for(char *c=title;*c;c++) if(*c=='.' || *c=='/' || *c=='\\' || (unsigned char)*c<32) *c='-';
        if(draft_slot>=0) snprintf(draft_path,sizeof draft_path,"%s/%s - set %02d.rly",draft_dir,title,draft_slot+1);
        else {
            for(int i=1;;i++) {
                if(i>9999) return 0;
                snprintf(draft_path,sizeof draft_path,"%s/%s - take %04d.rly",draft_dir,title,i);
                if(access(draft_path,F_OK)<0) {
                    if(errno==ENOENT) break;
                    draft_path[0]=0;return 0;
                }
                draft_path[0]=0;
            }
        }
    }
    if(!write_file(draft_path,&draft_snapshot)) return 0;
    int dir=open(draft_dir,O_RDONLY);
    if(dir<0) return 0;
    int ok=!fsync(dir);
    close(dir);
    return ok;
}
void start_live_draft(const Project *p,int slot) {
    draft_snapshot=*p;
    draft_slot=slot;
    draft_path[0]=0;
    draft_pending=1;
    draft_thread=SDL_CreateThread(write_live_draft,"Relay live draft",NULL);
}
int finish_live_draft(void) {
    if(!draft_pending) return 1;
    int ok=0;
    if(draft_thread) {SDL_WaitThread(draft_thread,&ok);draft_thread=NULL;}
    if(!ok) ok=write_live_draft(NULL);
    if(ok) draft_pending=0;
    return ok;
}
static int same_file(const struct stat *a,const struct stat *b) {
    return a->st_dev==b->st_dev && a->st_ino==b->st_ino && a->st_size==b->st_size &&
           a->st_mtim.tv_sec==b->st_mtim.tv_sec && a->st_mtim.tv_nsec==b->st_mtim.tv_nsec &&
           a->st_ctim.tv_sec==b->st_ctim.tv_sec && a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;
}
void library_refresh(void) {
    static Project p;
    has_deleted=contains_projects(trash_dir);
    has_drafts=contains_projects(draft_dir);
    project_count=0;
    for(int i=0;i<32;i++) {
        char path[64]; struct stat st;
        slot_path(path,i);
        if(stat(path,&st)) {index_cache[i].present=0;library_slots[i][0]=0;continue;}
        if(!index_cache[i].present || !same_file(&st,&index_cache[i].file)) {
            index_cache[i].present=1;
            index_cache[i].file=st;
            index_cache[i].readable=read_file(path,&p);
            library_slots[i][0]=0;
            if(index_cache[i].readable) {
                library_bpm[i]=p.bpm;
                LibraryPatternMap *map=&library_patterns[i];
                *map=(LibraryPatternMap){0};
                for(int scene=0;scene<SCENES;scene++) for(int track=0;track<TRACKS;track++) {
                    if(!p.clip[scene][track].length) continue;
                    map->tracks[scene]|=(uint16_t)(1u<<track);
                    map->clips++;
                }
                snprintf(library_slots[i],21,"%s",p.name[0]?p.name:"Untitled");
            }
        }
        if(index_cache[i].readable) project_slots[project_count++]=i;
    }
}
int available_slot(void) {
    for (int i = 0; i < 32; i++)
        if (!slot_exists(i))
            return i;
    return -1;
}
static int ends(const char *name, const char *ext) {
    int n = strlen(name), k = strlen(ext);
    return n >= k && !strcasecmp(name + n - k, ext);
}
/* Only enumerate local demo names when entering the chooser. Full project
   validation and sample preparation run on the regular project loader. */
typedef struct { char file[256],title[256]; int factory; } LocalDemo;
static LocalDemo *demo_files;
int local_demo_count;
static int demo_candidate(const struct dirent *entry) {
    return entry->d_name[0]!='.' && ends(entry->d_name,".rly") &&
           (entry->d_type==DT_REG || entry->d_type==DT_UNKNOWN);
}
/* Older installers wrote factory arrangements to the user demo folder. The
   project header carries the payload checksum, which changes on a normal save.
   Selection is read-only, including during a trial boot before consolidation. */
static int previous_factory_demo(const char *folder,const char *name) {
    static const struct {const char *name; uint32_t checksums[9];} copies[]={
        {"Confusion.rly", {0x5b5180adu, 0x70cfb290u, 0xabe51c07u, 0x3a324e78u, 0x9ce4e681u, 0x1c149963u}},
        {"Flower in a Hurricane.rly", {0x2f1d6cf6u, 0xc350c00u, 0x92ab5ca8u, 0x396b059au, 0x3439780fu, 0x995b6879u}},
        {"Control.rly", {0xf2c74c92u, 0xebc5497bu, 0x4541caabu, 0x80aaa8e3u, 0xba1282d5u, 0x685bec02u}},
        {"Show Me Love.rly", {0x6d0c4df4u, 0xf524d73du, 0x88c10129u, 0x225ce064u, 0x49011c62u, 0xb03d12d2u, 0xe22cc486u, 0xcb12a11du, 0xe4c77040u}},
        {"The Logical Song.rly", {0x0ebea594u, 0x2811cbc4u, 0x9aa59d92u, 0x70140cafu, 0x3f1620ccu, 0x11fad60eu, 0xd224e717u, 0x3228bd63u}},
    };
    for(size_t i=0;i<sizeof copies/sizeof copies[0];i++) {
        if(strcmp(name,copies[i].name)) continue;
        char path[4096], tag[8];
        uint32_t hash;
        if(snprintf(path,sizeof path,"%s/%s",folder,name)>=(int)sizeof path) return 0;
        FILE *f=fopen(path,"rb");
        if(!f) return 0;
        int valid_header=fread(tag,1,8,f)==8 && !memcmp(tag,"RELAY",5) && fread(&hash,4,1,f)==1;
        fclose(f);
        if(valid_header && hash)
            for(size_t j=0;j<sizeof copies[i].checksums/sizeof copies[i].checksums[0];j++) if(hash==copies[i].checksums[j]) return 1;
    }
    return 0;
}
static void scan_demo_folder(const char *folder,int factory) {
    struct dirent **list=NULL;
    int count=scandir(folder,&list,demo_candidate,alphasort);
    if(count<=0) {free(list);return;}
    LocalDemo *grown=realloc(demo_files,((size_t)local_demo_count+count)*sizeof *demo_files);
    int prior=local_demo_count;
    if(grown) demo_files=grown;
    for(int i=0;i<count;i++) {
        struct dirent *entry=list[i];
        if(grown && (strcmp(entry->d_name,"Flower in a Hurricane.rly") || !previous_factory_demo(folder,entry->d_name))) {
            char path[4096];struct stat st;
            int duplicate=0;
            for(int j=0;j<prior;j++) if(!strcmp(demo_files[j].file,entry->d_name)) {
                if(factory && previous_factory_demo("projects/demos",entry->d_name)) demo_files[j].factory=1;
                duplicate=1;
                break;
            }
            int n=snprintf(path,sizeof path,"%s/%s",folder,entry->d_name);
            if(!duplicate && n>0 && (size_t)n<sizeof path &&
               (entry->d_type==DT_REG || (!stat(path,&st) && S_ISREG(st.st_mode)))) {
                LocalDemo *demo=&demo_files[local_demo_count++];
                snprintf(demo->file,sizeof demo->file,"%s",entry->d_name);
                snprintf(demo->title,sizeof demo->title,"%.*s",(int)strlen(demo->file)-4,demo->file);
                demo->factory=factory;
            }
        }
        free(entry);
    }
    free(list);
}
static int compare_demos(const void *a,const void *b) {
    return strcmp(((const LocalDemo*)a)->file,((const LocalDemo*)b)->file);
}
void refresh_local_demos(void) {
    char path[4096];
    free(demo_files);demo_files=NULL;local_demo_count=0;
    scan_demo_folder("projects/demos",0);
    scan_demo_folder(relay_asset("factory/sessions",path,sizeof path),1);
    if(local_demo_count>1) qsort(demo_files,local_demo_count,sizeof *demo_files,compare_demos);
}
DemoInfo library_demo_info(int index) {
    if(index<0 || index>=local_demo_count) return (DemoInfo){"","",0};
    LocalDemo *demo=&demo_files[index];
    return (DemoInfo){demo->title,demo->factory?"Factory":"Local demo",0};
}
const char *library_demo_path(int index,char *buf,size_t cap) {
    if(index<0 || index>=local_demo_count) return NULL;
    LocalDemo *demo=&demo_files[index];
    char path[4096];
    const char *folder=demo->factory?relay_asset("factory/sessions",path,sizeof path):"projects/demos";
    int n=snprintf(buf,cap,"%s/%s",folder,demo->file);
    return n>=0 && (size_t)n<cap?buf:NULL;
}
int library_load_demo(Project *out,int index) {
    char buf[4096];const char *path=library_demo_path(index,buf,sizeof buf);
    return path && read_file(path,out);
}
static int compare(const void *ap, const void *bp) {
    const Entry *a = ap, *b = bp;
    if (a->dir != b->dir)
        return b->dir - a->dir;
    return strcasecmp(a->name, b->name);
}
static int listdir(void) {
    DIR *d = opendir(browdir);
    if (!d)
        return 0;
    nentries = 0;
    entry_index = 0;
    struct dirent *de;
    while ((de = readdir(d)) && nentries < 8192) {
        if (de->d_name[0] == '.')
            continue;
        char fn[800];
        snprintf(fn, sizeof fn, "%s/%s", browdir, de->d_name);
        struct stat st;
        if (lstat(fn, &st) || S_ISLNK(st.st_mode))
            continue;
        int dir = S_ISDIR(st.st_mode);
        if (!dir && !S_ISREG(st.st_mode))
            continue;
        if (browse_kind == BROWSE_DELETED || browse_kind == BROWSE_DRAFT) {
            if (dir || !ends(fn, ".rly")) continue;
        } else if (browse_kind == BROWSE_TEMPLATE) {
            if (dir || !(ends(fn, ".rlt") || ends(fn, ".rly")))
                continue;
        } else if (!dir && !((browse_kind == BROWSE_PROJECT && ends(fn, ".rly")) ||
                      (browse_kind == BROWSE_DX && (ends(fn, ".syx") || ends(fn, ".sysex") || ends(fn,".wav") || ends(fn,".mid") || ends(fn,".midi") || ends(fn,".csv") || (ends(fn,".mdp") || ends(fn,".303")))) ||
                      (browse_kind != BROWSE_PROJECT && browse_kind != BROWSE_DX && ends(fn, ".wav"))))
            continue;
        if (dir && ends(fn, ".relay") && browse_kind != BROWSE_PROJECT)
            continue;
        Entry *e = &entries[nentries++];
        snprintf(e->name, sizeof e->name, "%s", de->d_name);
        e->dir = dir && !ends(fn, ".relay");
    }
    closedir(d);
    qsort(entries, nentries, sizeof *entries, compare);
    return 1;
}
int browser_start(int kind, int sd) {
    if (!entries)
        entries = calloc(8192, sizeof *entries);
    if (!entries)
        return 0;
    browse_kind = kind;
    browse_sd = sd;
    const char *local[] = {"exchange", "samples", "waves", "waves", "banks", "templates", trash_dir, draft_dir};
    const char *location=local[kind];
    char runtime[sizeof root];
    if(sd==1) location=card_root();
    else if(sd==2) location=grain_root(0);
    else if(kind==BROWSE_DX && (sd>=3 && sd<=5))
        location=relay_asset(sd==3?"factory/JP-8000":sd==4?"factory/Minimoog-D":"factory/TB-303",runtime,sizeof runtime);
    if(!location || !*location || snprintf(root,sizeof root,"%s",location)>=(int)sizeof root) return 0;
    strcpy(browdir, root);
    return listdir();
}
int browser_instrument(int engine) {
    static const char *const paths[ENGINES]={
        [BASS303]="TB-303",[DX]="DX7",[PCM_KEYS]="M1",[JUNO]="JUNO-106",[JUNO60]="JUNO-60",
        [JX8P]="JX-8P",[JUPITER]="Jupiter-8",[D50]="D-50",
        [PROPHET]="Prophet-5",[OB_SIX]="OB-6",[JP8000]="JP-8000",[MINID]="Minimoog-D"
    };
    if((unsigned)engine>=ENGINES || !paths[engine] || !browser_start(BROWSE_DX,0)) return 0;
    snprintf(browdir,sizeof browdir,"banks/%s",paths[engine]);
    if(listdir() && nentries) { strcpy(root,browdir);return 1; }
    strcpy(browdir,root);
    return listdir();
}
int browser_path(char *buf, int cap) {
    return nentries && snprintf(buf, cap, "%s/%s", browdir, entries[entry_index].name) < cap;
}
int browser_enter(void) {
    char fn[512];
    if (!browser_path(fn, sizeof fn) || !entries[entry_index].dir)
        return 0;
    strcpy(browdir, fn);
    if (listdir())
        return 1;
    browser_parent();
    return 0;
}
int browser_parent(void) {
    if (!strcmp(root, browdir))
        return 0;
    char *p = strrchr(browdir, '/');
    if (!p)
        return 0;
    char child[256];
    snprintf(child, sizeof child, "%s", p + 1);
    *p = 0;
    if (!listdir()) return 0;
    for (int i = 0; i < nentries; i++)
        if (!strcmp(entries[i].name, child)) { entry_index = i; break; }
    return 1;
}
int save_template(Project *snapshot, const char *name) {
    char tag[21], path[80];
    int j = 0;
    for (const unsigned char *c = (const unsigned char *)name; *c && j < 20; c++) {
        if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9'))
            tag[j++] = *c;
        else if (j && tag[j-1] != ' ')
            tag[j++] = ' ';
    }
    while (j && tag[j-1] == ' ') j--;
    if (!j) return 0;
    tag[j] = 0;
    clear_performance(snapshot);
    snprintf(snapshot->name, sizeof snapshot->name, "%s", tag);
    if (mkdir("templates", 0755) && errno != EEXIST) return 0;
    for (int n = 1; n <= 999; n++) {
        if (n == 1) snprintf(path, sizeof path, "templates/%s.rlt", tag);
        else snprintf(path, sizeof path, "templates/%s %d.rlt", tag, n);
        if (access(path, F_OK) && errno == ENOENT)
            return write_file(path, snapshot);
    }
    return 0;
}
static int move_to_deleted(const char *src,const char *name) {
    if(mkdir(trash_dir,0755) && errno!=EEXIST) return 0;
    for(int n=1;n<=9999;n++) {
        char dest[512];
        int length=n==1?snprintf(dest,sizeof dest,"%s/%s.rly",trash_dir,name):
            snprintf(dest,sizeof dest,"%s/%s (%d).rly",trash_dir,name,n);
        if(length<0 || (size_t)length>=sizeof dest) return 0;
        struct stat st;
        if(!lstat(dest,&st)) continue;
        return errno==ENOENT && !rename(src,dest);
    }
    return 0;
}
int trash_project(int slot) {
    if(slot<0 || slot>=32 || !library_slots[slot][0]) return 0;
    char src[64],name[40];
    slot_path(src,slot);
    snprintf(name,sizeof name,"%s - %d BPM",library_slots[slot],library_bpm[slot]);
    for(char *p=name;*p;p++)
        if(strchr("/\\:*?\"<>|",*p) || (unsigned char)*p<32 || *p=='.') *p='-';
    return move_to_deleted(src,name);
}
int trash_selected_draft(void) {
    char src[512],name[256];
    if(browse_kind!=BROWSE_DRAFT || strcmp(browdir,draft_dir) ||
       !browser_path(src,sizeof src) || entries[entry_index].dir || !ends(src,".rly")) return 0;
    const char *entry=entries[entry_index].name;
    int length=(int)strlen(entry)-4;
    snprintf(name,sizeof name,"%.*s",length,entry);
    return move_to_deleted(src,name);
}
static int deleted_path(char *p, int cap) {
    return browse_kind == BROWSE_DELETED && !strcmp(browdir, trash_dir) && browser_path(p, cap) &&
           !entries[entry_index].dir && ends(p, ".rly");
}
int restore_selected_project(void) {
    char src[512], dest[64];
    int slot = available_slot();
    if (slot < 0 || !deleted_path(src, sizeof src)) return -1;
    slot_path(dest, slot);
    return rename(src, dest) ? -1 : slot;
}
int purge_selected_project(void) {
    char src[512];
    return deleted_path(src, sizeof src) && !unlink(src);
}
int remove_selected_template(void) {
    char path[800];
    if (browse_kind != BROWSE_TEMPLATE || strcmp(browdir, "templates") ||
        !browser_path(path, sizeof path) || entries[entry_index].dir ||
        !(ends(path, ".rlt") || ends(path, ".rly"))) return 0;
    int i = entry_index;
    if (unlink(path) || !listdir()) return 0;
    entry_index = bound(i, 0, nentries ? nentries - 1 : 0);
    return 1;
}
static int copyfile(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in)
        return 0;
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return 0;
    }
    char buf[32768];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) != 0)
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
    if (ferror(in) || fflush(out) || fsync(fileno(out)))
        ok = 0;
    fclose(in);
    if (fclose(out))
        ok = 0;
    if (!ok)
        unlink(dst);
    return ok;
}
static int ingest_file(const char *file, int *created) {
    *created = 0;
    struct stat st;
    if (lstat(file, &st) || !S_ISREG(st.st_mode) || st.st_size > 32 * 1024 * 1024)
        return -1;
    const char *local = !strncmp(file, "./", 2) ? file + 2 : file;
    if (!strncmp(local, "samples/", 8) && !strchr(local + 8, '/'))
        return load_sample_asset(local, local + 8);
    for (int i = 0; i < nsamples; i++)
        if (!strcmp(samples[i].path, file))
            return resolve_sample(samples[i].name);
    FILE *f = fopen(file, "rb");
    if (!f)
        return -1;
    uint64_t h = 14695981039346656037ull;
    uint8_t buf[32768];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)))
        for (size_t i = 0; i < n; i++)
            h = (h ^ buf[i]) * 1099511628211ull;
    int ok = !ferror(f);
    fclose(f);
    if (!ok)
        return -1;
    const char *base = strrchr(file, '/');
    base = base ? base + 1 : file;
    char name[98], dst[120], temp[140];
    /* Preserve the extension and the final UTF-8 code point when shortening
       a long card filename. The scanner can rediscover the copy after reboot. */
    size_t bytes=strlen(base);
    if(bytes>60 && bytes>=4 && !strcasecmp(base+bytes-4,".wav")) {
        size_t keep=56;
        while(keep && ((unsigned char)base[keep]&0xc0)==0x80) keep--;
        snprintf(name,sizeof name,"%016llx-%.*s.wav",(unsigned long long)h,(int)keep,base);
    } else snprintf(name,sizeof name,"%016llx-%.60s",(unsigned long long)h,base);
    snprintf(dst, sizeof dst, "samples/%s", name);
    for (int i = 0; i < nsamples; i++)
        if (!strcmp(name, samples[i].name))
            return resolve_sample(name);
    mkdir("samples", 0755);
    int fresh = access(dst, F_OK) != 0;
    if (fresh) {
        snprintf(temp, sizeof temp, "%s.part", dst);
        if (!copyfile(file, temp) || rename(temp, dst)) {
            unlink(temp);
            return -1;
        }
    }
    int index = load_sample_asset(dst, name);
    if (index < 0 && fresh)
        unlink(dst);
    *created = fresh && index >= 0;
    return index;
}
int ingest_wav(const char *file) {
    int created;
    return ingest_file(file, &created);
}
int export_pack(const Project *p) {
    mkdir("exchange", 0755);
    char out[160], tmp[160], dest[220], tag[28];
    int k;
    char used[PATCHES*PATCH_MEDIA][24] = {{0}};
    int j = 0;
    for (const char *s = p->name; *s && j < 20; s++)
        tag[j++] = ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9'))
                       ? *s
                       : '-';
    tag[j] = 0;
    for (k = 1; k <= 9999; k++) {
        snprintf(out, sizeof out, "exchange/%s-%03d.relay", tag, k);
        snprintf(tmp, sizeof tmp, "exchange/.pack-%03d", k);
        if (access(out, F_OK) && mkdir(tmp, 0755) == 0)
            break;
    }
    if (k > 9999)
        return 0;
    Project *copy = malloc(sizeof *copy);
    int ok = copy != NULL;
    if (ok)
        *copy = *p;
    for (int i = 0; i < PATCHES*PATCH_MEDIA && ok; i++) {
        char *sample=project_media_edit(copy,i);
        if (!sample[0])
            continue;
        int s = 0;
        while (s < nsamples && strcmp(samples[s].name, sample))
            s++;
        if (s == nsamples) {
            ok = 0;
            break;
        }
        int earlier = -1;
        for (int j = 0; j < i; j++)
            if (!strcmp(project_media(p,j),project_media(p,i))) {
                earlier = j;
                break;
            }
        if (earlier >= 0) {
            strcpy(sample, project_media(copy,earlier));
            continue;
        }
        snprintf(used[i], 24, "media-%02d.wav", i);
        snprintf(dest, sizeof dest, "%s/%s", tmp, used[i]);
        ok = copyfile(samples[s].path, dest);
        snprintf(sample, 100, "%s", used[i]);
    }
    snprintf(dest, sizeof dest, "%s/project.rly", tmp);
    if (ok)
        ok = write_file(dest, copy);
    if (ok)
        ok = rename(tmp, out) == 0;
    if (!ok) {
        unlink(dest);
        for (int i = 0; i < PATCHES*PATCH_MEDIA; i++)
            if (used[i][0]) {
                snprintf(dest, sizeof dest, "%s/%s", tmp, used[i]);
                unlink(dest);
            }
        rmdir(tmp);
    }
    free(copy);
    return ok;
}
int read_pack(const char *folder, Project *out) {
    if (ends(folder, ".rly"))
        return read_file(folder, out);
    char file[800];
    snprintf(file, sizeof file, "%s/project.rly", folder);
    Project *candidate = malloc(sizeof *candidate);
    if (!candidate) return 0;
    int ok = read_file(file, candidate), before = nsamples;
    uint8_t created[BANK] = {0};
    int media[PATCHES*PATCH_MEDIA];
    for (int i = 0; i < PATCHES*PATCH_MEDIA; i++) media[i] = -1;
    for (int i = 0; ok && i < PATCHES*PATCH_MEDIA; i++) {
        char *sample=project_media_edit(candidate,i);
        if (!sample[0]) continue;
        int id=-1;
        char canonical[32];
        if(sscanf(sample,"media-%3d.wav",&id)!=1 || id<0 || id>=PATCHES*PATCH_MEDIA) {ok=0;break;}
        snprintf(canonical,sizeof canonical,"media-%02d.wav",id);
        if(strcmp(sample,canonical)) {ok=0;break;}
        if (media[id] < 0) {
            snprintf(file, sizeof file, "%s/media-%02d.wav", folder, id);
            int fresh;
            media[id] = ingest_file(file, &fresh);
            if (media[id] < 0) { ok = 0; break; }
            if (fresh) created[media[id]] = 1;
        }
        snprintf(sample, 100, "%s", samples[media[id]].name);
    }
    if (ok) *out = *candidate;
    else {
        for (int i = before; i < nsamples; i++)
            if (created[i]) unlink(samples[i].path);
        drop_samples_after(before);
    }
    free(candidate);
    return ok;
}
