#include "studio.h"
#include "drive_curve.h"
#include "native_instruments.h"
#include "settings.h"
#include "touch_roll.h"
#include <stdlib.h>
#include "interface.h"
#include "handheld.h"
#include "live_surface.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <fcntl.h>
typedef uint32_t Color;
enum {
    BG = 0x14191a,
    PANEL = 0x1c2324,
    CELL = 0x252e2d,
    LINE = 0x394441,
    TEXT = 0xeeeade,
    MUTED = 0xa0aaa4,
    FAINT = 0x77847d,
    LIME = 0xc4dd9c,
    CORAL = 0xff9672,
    INK = 0x19241e
};
typedef struct {
    uint16_t x, y, w, h, advance;
} Glyph;
#include "glyphs.inc"
static Glyph glyph[4][GLYPH_COUNT];
static float glyph_scale(Glyph g,int face) {
    static const float sizes[]={16,20,24,42};return g.h==37?sizes[face]/26.f:1.f;
}
static int glyph_advance(int face,int index) {Glyph g=glyph[face][index];return (int)lroundf(g.advance*glyph_scale(g,face));}
static SDL_Renderer *ren;
static SDL_Texture *atlas;
static SDL_Window *primary_window, *touch_window;
static SDL_Renderer *lower_renderer;
static SDL_Texture *lower_atlas;
static int primary_height=768,joined_panels;
int companion_active(void) { return joined_panels || lower_renderer!=NULL; }
int internal_display_focus(Uint32 from_id) {
    if(!touch_window || !primary_window) return 0;
    SDL_Window *focus=SDL_GetKeyboardFocus();
    return (focus==primary_window || focus==touch_window) && SDL_GetWindowID(focus)!=from_id;
}
static void panel_viewport(int panel) {
    SDL_Rect r={joined_panels==2?panel*1024:0,joined_panels==1?panel*768:0,1024,768};
    SDL_RenderSetViewport(ren,panel<0?NULL:&r);
}
static void panel_size(SDL_Window *w,SDL_Renderer *renderer,int *width,int *height) {
    if(w) SDL_GetWindowSize(w,width,height);
    else if(!renderer || SDL_GetRendererOutputSize(renderer,width,height)<0) { *width=1024; *height=768; }
}
static int touch_pattern_dialog(void) {
    return ui.modal==PATTERN_LENGTH || ui.modal==STEP_DETAIL || ui.modal==CLIPMENU ||
           (ui.modal==CONFIRM && (ui.confirm==1 || ui.confirm==2));
}
static int primary_editor(void) {
    if(brick_controls || companion_active() || !ren) return 0;
    int w,h;
    panel_size(primary_window,ren,&w,&h);
    int context=surface_page();
    if((ui.modal==ROLL || touch_pattern_dialog()) && SDL_GetNumTouchDevices()>0) return 1;
    /* Keep the source browser and waveform visible together on small screens. */
    if(ui.page==INSTRUMENT && ui.instrument_open==EDIT_ENGINE && song.patch[selected_patch()].type==GRANULAR &&
       (instrument_section()==6 || instrument_section()==2)) return 0;
    return w<=720 && (context==SURFACE_PARAMETER || context==SURFACE_EQ);
}
int surface_available(void) { return companion_active() || (!brick_controls && ui.modal==PERFORM) || primary_editor(); }
static int live_height(SDL_Window *w) {
    if(joined_panels) return 768;
    int width,height;
    panel_size(w,ren,&width,&height);
    return height*10>=width*9 ? 1024 : 768;
}
int compact_live_view(void) {
    return !brick_controls && !companion_active() && ui.modal==PERFORM && !ui.fx_tab && !ui.xy;
}
static SDL_Vertex verts[6 * 4096];
static int nv;
int ui_skin = 1;
static const struct {
    const char *name;
    Color dark, light;
} accents[TRACK_COLORS] = {
    {"Neutral", FAINT, FAINT},
    {"Clay", 0xd39c87, 0x8c5b48},
    {"Ochre", 0xc0a876, 0x7c6635},
    {"Moss", 0x98b587, 0x587247},
    {"Sea glass", 0x74bab1, 0x2f766e},
    {"Slate", 0x81b1d4, 0x406e8e},
    {"Iris", 0xaaa3d5, 0x696290},
    {"Rose", 0xce99b3, 0x885870},
};
static Color accent_ink(int index) {
    return ui_skin == 1 ? accents[index].light : accents[index].dark;
}
static SDL_Color color(Color c) {
    if (ui_skin == 1) {
        switch (c) {
        case BG:
            c = 0xdfddd5;
            break;
        case PANEL:
            c = 0xece9e0;
            break;
        case CELL:
            c = 0xc6c5bf;
            break;
        case LINE:
            c = 0x9b9b96;
            break;
        case TEXT:
            c = 0x202122;
            break;
        case MUTED:
            c = 0x454646;
            break;
        case FAINT:
            c = 0x595a59;
            break;
        case LIME:
            c = 0x303132;
            break;
        case CORAL:
            c = 0xa83c1d;
            break;
        case INK:
            c = 0xf6f2e8;
            break;
        case 0x35423a:
        case 0x354539:
        case 0x333b37:
            c = 0xc4c4be;
            break;
        case 0x4d4137:
            c = 0xf3c4ad;
            break;
        case 0x293532: c = 0xc5c2b9; break;
        case 0x222a29: c = 0xe3e0d7; break;
        case 0x252d2e: c = 0xb6b4ae; break;
        case 0x434c48: c = 0xf4f0e6; break;
        case 0x101516:
            c = 0xdfddd5;
            break;
        default:
            break;
        }
    }
    if (ui_skin == 2) {
        switch (c) {
        case BG: c = 0x18191a; break;
        case PANEL: c = 0x222325; break;
        case CELL: c = 0x303133; break;
        case LINE: c = 0x505153; break;
        case TEXT: c = 0xf0ede4; break;
        case MUTED: c = 0xbdbbb4; break;
        case FAINT: c = 0x9b9b97; break;
        case LIME: c = 0xd8d5cb; break;
        case CORAL: c = 0xff9467; break;
        case INK: c = 0x202122; break;
        case 0x35423a: case 0x354539: case 0x333b37: c = 0x393a3b; break;
        case 0x4d4137: c = 0x5a3a2e; break;
        case 0x293532: c = 0x38393a; break;
        case 0x222a29: c = 0x27282a; break;
        case 0x252d2e: c = 0x222325; break;
        case 0x434c48: c = 0x404143; break;
        default: break;
        }
    }
    return (SDL_Color){c >> 16, c >> 8, c, 255};
}
static void rect(int x, int y, int w, int h, Color c) {
    if (w <= 0 || h <= 0)
        return;
    SDL_Color a = color(c);
    SDL_SetRenderDrawColor(ren, a.r, a.g, a.b, 255);
    SDL_Rect r = {x, y, w, h};
    SDL_RenderFillRect(ren, &r);
}
static void edge(int x, int y, int w, int h, Color c) {
    rect(x, y, w, 2, c);
    rect(x, y + h - 2, w, 2, c);
    rect(x, y, 2, h, c);
    rect(x + w - 2, y, 2, h, c);
}
static void flush(void) {
    if (nv)
        SDL_RenderGeometry(ren, atlas, verts, nv, NULL, 0);
    nv = 0;
}
static void label_raw(int x, int y, int face, Color c, const char *str) {
    SDL_Color col = color(c);
    for (const unsigned char *s = (const unsigned char *)str; *s;) {
        int index=next_glyph(&s);
        Glyph g=glyph[face][index];
        if (index) {
            float scale=glyph_scale(g,face);
            float x1 = x + g.w*scale, y1 = y + g.h*scale, u = g.x / 2048.f, v = (float)g.y / ATLAS_HEIGHT,
                  u1 = (g.x + g.w) / 2048.f, v1 = (float)(g.y + g.h) / ATLAS_HEIGHT;
            SDL_Vertex q[4] = {{{x, y}, col, {u, v}},
                               {{x1, y}, col, {u1, v}},
                               {{x1, y1}, col, {u1, v1}},
                               {{x, y1}, col, {u, v1}}};
            if (nv + 6 > (int)(sizeof verts / sizeof *verts))
                flush();
            const int ids[] = {0, 1, 2, 0, 2, 3};
            for (int j = 0; j < 6; j++)
                verts[nv++] = q[ids[j]];
        }
        x += glyph_advance(face,index);
    }
}
static void label_fit(int x,int y,int face,Color color,const char *name,int width) {
    char text[256];
    const unsigned char *start=(const unsigned char *)name,*end=start,*cursor=start;
    while(*cursor) {
        int g=next_glyph(&cursor);
        width-=glyph_advance(face,g);
        if(width<0 || (size_t)(cursor-start)>=sizeof text) break;
        end=cursor;
    }
    size_t n=end-start;
    memcpy(text,name,n);text[n]=0;
    label_raw(x,y,face,color,text);
}
static void label(int x,int y,int face,Color color,const char *s) {label_raw(x,y,face,color,tr(s));}
static void txt(int x, int y, int f, Color c, const char *fmt, ...) {
    char s[150];
    va_list args;
    va_start(args, fmt);
    vsnprintf(s, sizeof s, tr(fmt), args);
    va_end(args);
    label_raw(x, y, f, c, s);
}
static int load_atlas(void) {
    SDL_RenderSetLogicalSize(ren, 1024, 768);
    char resolved[4096];
    FILE *f = fopen(relay_asset("text.atlas",resolved,sizeof resolved), "rb");
    if (!f)
        return 0;
    size_t n = 2048 * ATLAS_HEIGHT;
    uint8_t *a = malloc(n);
    uint32_t *rgba = malloc(n * 4);
    int ok = a && rgba && fread(glyph, 1, sizeof glyph, f) == sizeof glyph && fread(a, 1, n, f) == n;
    fclose(f);
    if (ok) {
        for (size_t i = 0; i < n; i++)
            rgba[i] = 0xffffffu | ((uint32_t)a[i] << 24);
        atlas = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, 2048, ATLAS_HEIGHT);
        ok = atlas && SDL_UpdateTexture(atlas, NULL, rgba, 8192) == 0 &&
             SDL_SetTextureBlendMode(atlas, SDL_BLENDMODE_BLEND) == 0;
    }
    free(a);
    free(rgba);
    return ok;
}
static int load_renderer(SDL_Window *w) {
    int separate_buffers=handheld_model==RG_DS_PLUS && getenv("SDL_BANANA_PANELS");
    ren = separate_buffers ? NULL : SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED);
    if (!ren)
        ren = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    if (!ren)
        return 0;
    return load_atlas();
}
int graphics(SDL_Window *w) {
    primary_window=w;
    if(!load_renderer(w)) return 0;
    const char *layout=getenv("RELAY_PANEL_LAYOUT");
    int width,height;SDL_GetWindowSize(w,&width,&height);
    int stack=width*3==height*2,side=width*3==height*8;
    if(layout && (!strcmp(layout,"stack") || !strcmp(layout,"side"))) {
        joined_panels=!strcmp(layout,"side")?2:1;
        if((joined_panels==1 && !stack) || (joined_panels==2 && !side)) {
            fprintf(stderr,"Panel layout %s disagrees with output %d x %d\n",layout,width,height);
            return 0;
        }
    } else if(!layout && handheld_model==RG_DS_PLUS && SDL_GetNumVideoDisplays()==1) {
        joined_panels=stack?1:side?2:0;
    }
    if(joined_panels && SDL_RenderSetLogicalSize(ren,side?2048:1024,stack?1536:768)<0) return 0;
    if(joined_panels) {
        SDL_RendererInfo info={0};
        SDL_GetRendererInfo(ren,&info);
        fprintf(stderr,"Relay panels: %dx%d, %s, renderer %s\n",width,height,side?"side":"stack",info.name?info.name:"unknown");
    }
    return 1;
}
void open_touch_window(void) {
    if(joined_panels) return;
    int display=touch_display_index();
    if(display<0) return;
    SDL_Rect bounds;
    if(SDL_GetDisplayBounds(display,&bounds)<0) return;
    SDL_Window *w=SDL_CreateWindow("Relay controls",SDL_WINDOWPOS_CENTERED_DISPLAY(display),
        SDL_WINDOWPOS_CENTERED_DISPLAY(display),bounds.w,bounds.h,SDL_WINDOW_FULLSCREEN_DESKTOP);
    if(!w) {fprintf(stderr,"Control display: %s\n",SDL_GetError());return;}
    SDL_Renderer *main_renderer=ren; SDL_Texture *main_atlas=atlas;
    ren=NULL; atlas=NULL;
    if(SDL_GetWindowDisplayIndex(w)==display && load_renderer(w)) {
        lower_renderer=ren; lower_atlas=atlas; touch_window=w;
        fprintf(stderr,"Relay companion display %d: %dx%d\n",display,bounds.w,bounds.h);
        SDL_RenderSetLogicalSize(ren,1024,live_height(w));
    } else {
        fprintf(stderr,"Control display unavailable: %s\n",SDL_GetError());
        SDL_DestroyTexture(atlas); SDL_DestroyRenderer(ren); SDL_DestroyWindow(w);
    }
    ren=main_renderer; atlas=main_atlas;
}
void release_graphics(void) {
    SDL_DestroyTexture(lower_atlas);
    SDL_DestroyRenderer(lower_renderer);
    SDL_DestroyWindow(touch_window);
    touch_window=NULL;lower_renderer=NULL;lower_atlas=NULL;
    SDL_DestroyTexture(atlas);
    SDL_DestroyRenderer(ren);
    ren=NULL;atlas=NULL;primary_window=NULL;primary_height=768;joined_panels=0;
}
void show_loading(const char *title,const char *step,int phase,int count) {
    if(!ren) return;
    if(joined_panels) {
        SDL_SetRenderDrawColor(ren,0,0,0,255);SDL_RenderClear(ren);panel_viewport(0);
    }
    rect(0,0,1024,768,BG);
    label(38,30,2,TEXT,"Relay");
    label(845,36,0,MUTED,"BUILD " RELAY_BUILD);
    rect(38,86,948,1,LINE);
    int pulse=(SDL_GetTicks()/120)%4;
    for(int i=0;i<4;i++)
        rect(72+i*59,312-i*22,54,17,i==pulse?CORAL:LIME);
    txt(72,390,3,TEXT,"%.42s",title);
    label(72,521,1,MUTED,step);
    int width=880/count;
    for(int i=0;i<count;i++)
        rect(72+i*width,575,width-4,5,i<phase?LIME:i==phase?CORAL:LINE);
    flush();
    if(joined_panels) panel_viewport(-1);
    SDL_RenderPresent(ren);
}
typedef struct {
    LoadWork work;
    void *arg;
    SDL_atomic_t phase;
    SDL_sem *done;
} DisplayLoad;
static int load_worker(void *arg) {
    DisplayLoad *job=arg;
    int ok=job->work(job->arg,&job->phase);
    SDL_SemPost(job->done);
    return ok;
}
/* The SDL renderer stays on the main thread. Completion wakes it immediately,
   including for small templates that finish before the next animation frame. */
int run_loading(const char *title,const char *const steps[],int count,LoadWork work,void *arg) {
    DisplayLoad job={.work=work,.arg=arg};
    if(!ren) return work(arg,&job.phase);
    show_loading(title,steps[0],0,count);
    job.done=SDL_CreateSemaphore(0);
    SDL_Thread *thread=job.done?SDL_CreateThread(load_worker,"Relay loading",&job):NULL;
    int ok;
    if(thread) {
        while(SDL_SemWaitTimeout(job.done,40)==SDL_MUTEX_TIMEDOUT) {
            int phase=bound(SDL_AtomicGet(&job.phase),0,count-1);
            SDL_PumpEvents();
            show_loading(title,steps[phase],phase,count);
        }
        SDL_WaitThread(thread,&ok);
    } else ok=work(arg,&job.phase);
    if(job.done) SDL_DestroySemaphore(job.done);
    return ok;
}
static int visible(int pos, int total, int n) {
    return bound(pos - n / 2, 0, total > n ? total - n : 0);
}
static void bar(int x, int y, int w, float v, Color c) {
    rect(x, y, w, 5, LINE);
    rect(x, y, (int)(w * fminf(1.f, fmaxf(0, v))), 5, c);
}
static void header(const Meter *m,const char *title) {
    rect(0, 0, 1024, primary_height, BG);
    rect(0, 0, 1024, 50, PANEL);
    for (int i = 0; i < 3; i++) {
        rect(26 + i * 8, 18 - (i == 1 ? 3 : 0), 5, 16 + (i == 1 ? 6 : 0), LIME);
    }
    label(63, 10, 2, TEXT, "Relay");
    rect(154, 12, 1, 26, LINE);
    txt(176, 14, 0, MUTED, "%.20s%s", song.name, ui.dirty ? " *" : "");
    if (recording())
        label(409, 14, 0, CORAL, record_failed() ? "REC ERROR" : "REC WAV");
    txt(554, 12, 1, TEXT, "%03.0f BPM", m->bpm);
    rect(676, 21, 9, 9, m->running ? LIME : FAINT);
    label(697, 13, 0, m->running ? LIME : MUTED, m->running ? "PLAY" : "STOP");
    uint64_t beat = m->tick ? m->tick - 1 : 0;
    txt(795, 10, 2, TEXT, "%03llu.%d", (unsigned long long)(beat / 16 + 1), (int)(beat % 16) / 4 + 1);
    for (int i = 0; i < 4; i++)
        rect(908 + i * 19, 22, 13, 6, m->running && i == (int)(beat % 16) / 4 ? CORAL : LINE);
    label(25, 62, 3, TEXT, title ? title : ui.page==INSTRUMENT && ui.instrument_open==EDIT_ENGINE ? engines[song.patch[selected_patch()].type] : ui.page==INSTRUMENT && ui.instrument_open==PICK_BANK ? "Banks" : ui.page==INSTRUMENT && ui.instrument_open==PICK_PRESET ? "Presets" : pages[ui.page]);
    const char *shortnames[] = {"LIVE","INST","FX","SEQ","MIX","SEND","MSTR","FILE","SET"};
    int active=ui.modal==APP_SETTINGS?PREFERENCES:ui.page;
    for (int i = 0; i < PAGES; i++) {
        int x=395+i*63+(i>=MIXER?20:0)+(i==PREFERENCES?22:0);
        if(i==MIXER || i==PREFERENCES) rect(x-13,81,1,33,LINE);
        label_fit(x,86,0,active==i?LIME:FAINT,tr(shortnames[i]),61);
        if (i == active)
            rect(x, 113, 39, 3, LIME);
    }
    rect(24, 130, 976, 1, LINE);
}
static void session(const Meter *m) {
    int w=1024,h=768;
    panel_size(primary_window,ren,&w,&h);
    int columns=!brick_controls && w<=720?4:6;
    int rows=7+(primary_height-768)/60, pitch=852/columns;
    int ft=visible(ui.track,TRACKS,columns),fs=visible(ui.scene,SCENES,rows);
    label(27, 151, 0, MUTED, "SCENE");
    for (int j = 0; j < columns; j++) {
        int t = ft + j, x = 150 + j * pitch;
        if (song.lane_name[t][0])
            txt(x + 5, 142, 0, FAINT, "T%02d", t + 1);
        if (song.track[t].free_mode) label(x + 43, 142, 0, CORAL, "FREE");
        if (m->queued[t] == -1) label(x + 85, 142, 0, CORAL, "STOP");
        else if(song.track[t].mute || song.track[t].solo) label(x+83,142,0,song.track[t].solo?LIME:CORAL,song.track[t].solo?(song.track[t].mute?"MS":"S"):"M");
        int playing = m->running && m->active[t] >= 0;
        int mark = track_accent(&song, t, playing ? m->active[t] : ui.scene, playing ? m->position[t] : -1);
        if (mark) rect(x + 5, 134, pitch-18, 3, accent_ink(mark));
        const char *name = track_name(&song, t);
        int face = 2;
        for (; face > 0; face--) {
            int width = 0;
            for (const unsigned char *ch = (const unsigned char *)name; *ch; )
                width += glyph_advance(face,next_glyph(&ch));
            if (width <= pitch-14) break;
        }
        label_raw(x + 5, 161, face, TEXT, name);
        bar(x + 5, 198, pitch-17, m->channels[t].level * 2.7f, LIME);
    }
    for (int i = 0; i < rows; i++) {
        int s = fs + i, y = 219 + i * 60;
        int focus = ui.scene_col && s == ui.scene;
        rect(24, y, 117, 53, focus ? LIME : PANEL);
        txt(34, y + 10, 1, focus ? INK : MUTED, "> %02d", s + 1);
        for (int j = 0; j < columns; j++) {
            int t = ft + j, x = 150 + j * pitch;
            Clip *c = &song.clip[s][t];
            int active = m->active[t] == s, queued = m->queued[t] == s,
                selected = !ui.scene_col && t == ui.track && s == ui.scene;
            rect(x, y, pitch-7, 53, c->length ? (active ? 0x354539 : CELL) : PANEL);
            Color lit = ui_skin == 1 && active ? 0xf4f0e6 : LIME;
            if (ui_skin != 0) {
                if (c->length)
                    rect(x, y, pitch-7, 53, ui_skin == 2 ? (active ? 0x464648 : CELL) : active ? 0x343536 : 0xeceae3);
                else {
                    rect(x, y, pitch-7, 53, BG);
                    rect(x + 6, y + 46, pitch-18, 1, LINE);
                    rect(x + 7, y + 25, 7, 1, LINE);
                }
            }
            if (active && c->length)
                rect(x, y, 4, 53, ui_skin == 1 ? 0xff784d : LIME);
            if (selected)
                edge(x, y, pitch-7, 53, CORAL);
            if (c->length) {
                int mark = track_accent(&song, t, s, active && m->running ? m->position[t] : -1);
                if (mark) rect(x + 10, y + 46, 24, 3, accent_ink(mark));
                txt(x + 11, y + 3, 1,
                    queued   ? (active && ui_skin == 1 ? 0xff9c76 : CORAL)
                    : active ? lit
                             : TEXT,
                    "%02d.%02d", t + 1, s + 1);
                if (song.track[t].free_mode)
                    rect(x + 91, y + 13, 3, 7, CORAL);
                int state=song.clip_state[s][t];
                if(state) label(x+91,y+25,0,state&2?LIME:CORAL,state==3?"MS":state&2?"S":"M");
                if (queued)
                    label(x + 101, y + 5, 0, active && ui_skin == 1 ? 0xff9c76 : CORAL, "Q");
                else if (active && m->running)
                    for (int col = 0; col < 8; col++)
                        rect(x + 110 + col, y + 9 + col / 2, 1, 10 - col, lit);
                for (int z = 0; z < 16; z++) {
                    int idx = z * c->length / 16;
                    int note = c->steps[idx].note;
                    rect(x + 11 + z * (pitch-30)/16, y + 37 - (note ? 3 : 0), 5, note ? 7 : 2,
                         active && m->position[t] == idx ? (ui_skin == 1 ? 0xff784d : CORAL)
                         : note                          ? (active ? lit : MUTED)
                                                         : LINE);
                }
            } else if (selected)
                label(x + 13, y + 10, 0, selected ? CORAL : FAINT, selected ? "Empty" : "-");
        }
    }
    txt(27, primary_height-122, 0, MUTED, "SCENES %02d-%02d / %02d", fs + 1, fs + rows, SCENES);
    txt(369, primary_height-122, 0, MUTED, "TRACKS %02d-%02d / %02d", ft + 1, ft + columns, TRACKS);
    txt(753, primary_height-122, 0, LIME, "GRID  %s", ((const char *[]){"1/16", "BEAT", "BAR"})[song.quant]);
}
static void pattern(const Meter *m) {
    Clip *c = &song.clip[ui.scene][ui.track];
    Track *t = &song.track[ui.track];
    int row=bound(ui.row,0,c->length?c->length-1:15);
    int current_patch=pattern_patch(&song,ui.track,ui.scene,row);
    const char *engine=song.patch[current_patch].type==KIT ? kit_names[song.kit[current_patch]] : engines[song.patch[current_patch].type];
    txt(26,146,1,TEXT,"%s   /   %s %02d",track_name(&song,ui.track),tr("Clip"),ui.scene+1);
    const Patch *instrument=&song.patch[current_patch];
    char source[150];
    if ((instrument->type==SAMPLE || instrument->type==GRANULAR) && instrument->sample[0]) {
        snprintf(source,sizeof source,"%s / %s",engine,sample_title(instrument->sample));
        engine=source;
    }
    label_fit(430,146,1,LIME,engine,295);
    txt(750,148,0,MUTED,"%s   /   %d %s",t->free_mode?"FREE":"TRACK",c->length,tr("Steps"));
    const int xs[]={93,485,640,805,995};
    const char *cols[]={t->free_mode?"Event":tracker_event_label(current_patch),"Velocity",
                        t->free_mode?"Length / Repeat":tracker_uses_repeat(current_patch)?"Repeat":"Length","Patch"};
    int count=t->free_mode?4:3;
    int col=bound(ui.col,0,count-1);
    label(35,196,0,MUTED,"Step");
    for (int j=0;j<count;j++) label_fit(xs[j],196,0,j==col?CORAL:MUTED,tr(cols[j]),xs[j+1]-xs[j]-12);
    if (!c->length) {label(35,275,2,MUTED,"Empty clip");return;}
    int rows=bound((primary_height-330)/34,4,12);
    int first=visible(row,c->length,rows);
    for (int i=0;i<rows && first+i<c->length;i++) {
        int r=first+i,y=230+34*i,current=r==row;
        Step hit=c->steps[r];
        int patch=pattern_patch(&song,ui.track,ui.scene,r);
        int selected=current?tracker_voice(r):0;
        rect(25,y,974,31,current?CELL:i%2?PANEL:BG);
        if (m->running && m->active[ui.track]==ui.scene && m->position[ui.track]==r) rect(25,y,4,31,LIME);
        if (current) {
            edge(xs[col]-5,y,xs[col+1]-xs[col]-5,31,ui.editing?CORAL:LINE);
            rect(xs[col]-5,y,3,31,CORAL);
        }
        txt(36,y+3,1,current?TEXT:FAINT,"%02d",r+1);
        if (!hit.note) {label(xs[0],y+3,1,FAINT,"---");continue;}
        int voices=1;
        for (int v=1;v<4;v++) if (step_pitch(r,v)) voices++;
        int width=(xs[1]-xs[0]-8)/voices, x=xs[0];
        for (int v=0;v<4;v++) {
            int pitch=step_pitch(r,v);
            if (!pitch) continue;
            char name[64];
            tracker_note_text(patch,pitch,name,sizeof name);
            if (current && v==selected && voices>1) {
                char focus[72];
                snprintf(focus,sizeof focus,"[%s]",name);
                label_fit(x,y+3,1,LIME,focus,width-8);
            } else label_fit(x,y+3,1,TEXT,name,width-8);
            x+=width;
        }
        txt(xs[1],y+3,1,TEXT,"%d",roll_note_velocity(r,selected));
        if (tracker_uses_repeat(patch)) txt(xs[2],y+3,1,TEXT,"%dx",hit.repeat);
        else {
            int duration=song.lengths[ui.scene][ui.track][r][selected];
            txt(xs[2],y+3,1,TEXT,"%d %s",duration?duration:1,tr(duration>1?"Steps":"Step"));
        }
        if (t->free_mode) {
            const char *name=song.patch[patch].type==KIT?kit_names[song.kit[patch]]:engines[song.patch[patch].type];
            char text[64];
            snprintf(text,sizeof text,"%02d %s",patch+1,name);
            label_fit(xs[3],y+3,0,hit.patch?TEXT:MUTED,text,xs[4]-xs[3]-8);
        }
    }
}
static const int *eq_trace(const Band *bands) {
    // Plot the exact four cascaded biquads using their complex frequency response.
    static Band previous[4];
    static int trace[267], ready;
    if (!ready || memcmp(previous, bands, sizeof previous)) {
        memcpy(previous, bands, sizeof previous);
        ready = 1;
        double co[4][5];
        for (int j = 0; j < 4; j++) {
            Band b = bands[j];
            double f = 30 * pow(600, b.freq * .01);
            double a = pow(10, ((int)b.gain - 18) / 40.), w = 6.28318530718 * f / SR;
            double alpha = sin(w) / (2 * (.35 + 5.65 * b.q * .01)), den = 1 + alpha / a;
            co[j][0] = (1 + alpha * a) / den;
            co[j][1] = -2 * cos(w) / den;
            co[j][2] = (1 - alpha * a) / den;
            co[j][3] = co[j][1];
            co[j][4] = (1 - alpha / a) / den;
        }
        for (int i = 0; i < 267; i++) {
            double w = 6.28318530718 * 30 * pow(600, i / 266.) / SR, v = 1, cs = cos(w), ss = sin(w),
                   c2 = cos(2 * w), s2 = sin(2 * w);
            for (int j = 0; j < 4; j++) {
                double *b = co[j];
                double real = b[0] + b[1] * cs + b[2] * c2, imag = b[1] * ss + b[2] * s2;
                double dr = 1 + b[3] * cs + b[4] * c2, di = b[3] * ss + b[4] * s2;
                v *= (real * real + imag * imag) / (dr * dr + di * di);
            }
            trace[i] = bound((int)lrint(10 * log10(fmax(v, .00001)) * 3), -74, 74);
        }
    }
    return trace;
}
static void eqplot(int x,int y,const Band *bands) {
    const int *trace=eq_trace(bands);
    rect(x, y, 268, 155, BG);
    for (int j = 0; j < 5; j++)
        rect(x + j * 66, y, 1, 155, LINE);
    rect(x, y + 77, 268, 1, FAINT);
    SDL_Color trace_ink = color(LIME);
    SDL_SetRenderDrawColor(ren, trace_ink.r, trace_ink.g, trace_ink.b, 255);
    SDL_Point pts[267];
    for (int i = 0; i < 267; i++)
        pts[i] = (SDL_Point){x + i, y + 77 - trace[i]};
    SDL_RenderDrawLines(ren, pts, 267);
    for (int i = 0; i < 267; i++)
        pts[i].y++;
    SDL_RenderDrawLines(ren, pts, 267);
}
#include "studio_draw.inc"
static void inspector(const Meter *m) {
    Field fieldsbuf[FIELD_CAPACITY];
    int n = fields(fieldsbuf);
    ui.field = bound(ui.field, 0, n - 1);
    int first = visible(ui.field, n, 9);
    int left = 25, w = 615;
    rect(662, 150, 337, 505, PANEL);
    for (int i = 0; i < 9 && first + i < n; i++) {
        int k = i + first, y = 151 + i * 54;
        Field f = fieldsbuf[k];
        int sel = k == ui.field;
        rect(left, y, w, 48, sel ? 0x35423a : PANEL);
        if (sel)
            rect(left, y, 4, 48, LIME);
        label(left + 15, y + 7, 2, sel ? TEXT : MUTED, f.label);
        char val[128];
        value_text(val, sizeof val, f);
        const unsigned char *cursor=(const unsigned char *)val;
        for(int count=0;*cursor;count++){
            if(count==19 && strlen((const char *)cursor)>3){memcpy((char *)cursor,"...",4);break;}
            next_glyph(&cursor);
        }
        label(left + 350, y + 12, 0, sel ? LIME : TEXT, val);
        if (sel && f.value)
            bar(left + 350, y + 38, 225, (float)(*f.value - f.lo) / (f.hi - f.lo), LIME);
    }
    int x = 685;
    char pbuf[40];
    if (ui.page == INSTRUMENT) {
        int k = selected_patch();
        Patch *p = &song.patch[k];
        int asset = sample_by_name(p->sample);
        txt(x, 169, 0, MUTED, "INSTRUMENT  /  %02d", k + 1);
        label(x, 202, 2, TEXT, engines[p->type]);
        if (p->type == DX) {
            extern int relay_dx_route(int, int);
            int source[3] = {-1, -1, -1};
            int algo = song.sound[k].dx[134];
            txt(x, 252, 0, MUTED, "ALGORITHM %02d / 32", algo + 1);
            for (int op = 0; op < 6; op++) {
                int bits = relay_dx_route(algo, op), in = (bits >> 4) & 3, out = bits & 3;
                int xx = x + op * 42, yy = 301 + (out ? 0 : 40);
                if (in && in < 3 && source[in] >= 0) {
                    int prev = x + source[in] * 42;
                    rect(prev + 15, 315, xx - prev, 2, LIME);
                    rect(xx + 14, 315, 2, yy > 315 ? yy - 315 : 8, LIME);
                }
                if (out && out < 3)
                    source[out] = op;
                rect(xx, yy, 31, 30, op == 5 - ui.op ? LIME : CELL);
                txt(xx + 9, yy + 3, 0, op == 5 - ui.op ? INK : TEXT, "%d", 6 - op);
            }
            txt(x, 387, 0, LIME, "%.10s", song.sound[k].dx + 145);
        } else
            for (int i = 0; i < 270; i++) {
                float q = i * .065f, amp = 0;
                if (table_engine(p->type) && (p->type!=ALLOY || song.sound[k].layers.mode[0]==3)) {
                    int frames = song.sound[k].osc[0].frames;
                    const int16_t *a, *b;
                    float frac;
                    vector_tables(deck_id(), k, 0, 0, frames, p->tone * .01f, &a, &b, &frac);
                    int idx = (i * 511 / 270) & 255;
                    amp = (a[idx] + frac * (b[idx] - a[idx])) / 32768.f;
                } else if (p->type == SAMPLE || p->type == GRANULAR) {
                    if(asset>=0 && samples[asset].pcm) {
                        int idx=(int)((int64_t)i*(samples[asset].count-1)/269);
                        amp=fmaxf(-1,fminf(1,samples[asset].pcm[idx]*2));
                    }
                } else
                    amp = (p->type == FM)     ? sinf(q + 2.7f * sinf(q * 2))
                          : p->type == ANALOG ? 2 * (q / 6.28f - floorf(q / 6.28f)) - 1
                                              : sinf(q) * (.6f + .4f * cosf(q * .5f));
                rect(x + i, 330 + (int)(amp * 40), 2, 3, LIME);
            }
        label(x, 418, 0, MUTED, "PATCH SHARED BY CLIPS");
        txt(x, 466, 1, TEXT, "T%02d  %s", ui.track + 1,
            track_name(&song, ui.track));
        txt(x, 510, 0, LIME, "%d WAV SOURCES", nsamples);
    } else if (ui.page == MIXER || ui.page == PROCESS) {
        int master = ui.page == PROCESS && ui.master_bus;
        if (master) label(x, 169, 0, MUTED, "STEREO BUS");
        else txt(x, 169, 0, MUTED, "CHANNEL  /  %02d", ui.track + 1);
        label_raw(x,202,2,TEXT,master?tr("Master"):track_name(&song,ui.track));
        if (ui.page == PROCESS) {
            if (ui.field > 0 && ui.field <= 6) {
                int slot = (ui.field - 1)/3;
                Insert fx = master ? song.master_ins[slot] : song.track[ui.track].ins[slot];
                txt(x, 277, 0, MUTED, "INSERT %d / 2", 1 + slot);
                label(x, 308, 2, TEXT, fxnames[fx.type]);
                if (fx.type == DRIVE || fx.type == COMP) {
                    rect(x, 371, 263, 135, CELL);
                    for (int j = 0; j < 258; j++) {
                        float v = j / 257.f, a = fx.amount * .01f, y = v;
                        if (fx.type == DRIVE) {
                            float d = v * (1 + 14*a);
                            y = d / (1+d) * (1+.25f*a);
                        } else {
                            float th = .58f - .54f*a;
                            if (v > th) y = .82f*th + .18f*v;
                        }
                        y = v + (y-v)*fx.mix*.01f;
                        rect(x+2+j, 502-(int)(126*fminf(1,y)), 2, 2, LIME);
                    }
                } else {
                    label(x, 378, 0, MUTED, "AMOUNT"); bar(x, 412, 262, fx.amount*.01f, LIME);
                }
                txt(x, 531, 0, MUTED, "WET  %d%%", fx.mix);
                bar(x, 563, 262, fx.mix*.01f, LIME);
            } else {
                label(x, 286, 0, MUTED, "PARAMETRIC EQ  /  4 BANDS");
                eqplot(x, 327, master ? song.master_eq : song.track[ui.track].eq);
                label(x, 495, 0, FAINT, "30 Hz      1k      18k");
                label(x, 554, 0, MUTED, "INSERT 1 > INSERT 2 > EQ");
            }
        } else {
            for (int i = 0; i < TRACKS; i++) {
                int col = i % 6, row = i / 6, bx = x + col * 48, by = 368 + row * 125;
                int h = (int)(fminf(1, m->channels[i].level * 3) * 78);
                rect(bx, by - 78, 30, 78, CELL);
                int mark = track_accent(&song, i, m->active[i] >= 0 ? m->active[i] : ui.scene,
                                        m->running && m->active[i] >= 0 ? m->position[i] : -1);
                rect(bx, by - h, 30, h, i == ui.track ? CORAL : LIME);
                if (mark) rect(bx, by + 1, 30, 3, accent_ink(mark));
                txt(bx, by + 5, 0, i == ui.track ? CORAL : MUTED, "%02d", i + 1);
            }
            label(x, 555, 0, MUTED, "POST-FADER LEVEL");
        }
    } else if (ui.page == SENDS) {
        label(x, 169, 0, MUTED, "A / DELAY");
        label(x, 204, 3, TEXT, delaynames[song.delaytype]);
        for (int i = 0; i < 9; i++) {
            int h = bound(77 - 8 * i, 8, 77);
            rect(x + i * 29, 370 - h, 6, h, i ? MUTED : CORAL);
        }
        if (mic_on()) {
            label(x, 554, 0, CORAL, "LIVE MIC");
            bar(x, 596, 260, mic_peak() * 2, LIME);
        }
        label(x, 416, 0, MUTED, "B / REVERB");
        label(x, 451, 2, TEXT, "Stereo room");
        bar(x, 515, 262, song.room * .01f, LIME);
    } else if (ui.page == CHAIN) {
        int total=0,bar=1,start=visible(ui.order,song.order_length,8);
        for(int i=0;i<song.order_length;i++) total+=song.bars[i];
        txt(x,169,0,MUTED,"%02d / %02d    ·    %d %s",ui.order+1,song.order_length,total,tr("Bars"));
        for(int i=0;i<song.order_length;i++) {
            int scene=song.order[i],end=bar+song.bars[i]-1;
            if(i>=start && i<start+8) {
                int y=213+(i-start)*53;
                if(i==ui.order) rect(x-9,y,280,48,CELL);
                if(m->running && song.arrange && i==m->order_pos) rect(x-8,y,4,48,LIME);
                txt(x,y,1,i==ui.order?CORAL:TEXT,"%02d   S%02d  %s",i+1,scene+1,song.scene_name[scene]);
                txt(x+4,y+27,0,MUTED,"%s  %d–%d",tr("Bars"),bar,end);
            }
            bar=end+1;
        }
    } else {
        label(x, 168, 0, MUTED, "PROJECT STORAGE");
        txt(x, 202, 2, TEXT, "%.15s", song.name);
        label(x, 283, 1, ui.dirty ? CORAL : LIME, ui.dirty ? "Unsaved edits" : "Session ready");
        label(x, 350, 0, MUTED, "INTERNAL MEMORY");
        label(x, 385, 1, TEXT, ui.loadedslot < 0 ? "New project" : "Saved project");
        snprintf(pbuf, sizeof pbuf, "%d voices", m->voices);
        label(x, 470, 1, LIME, pbuf);
        label(x, 515, 0, MUTED, "48 kHz / stereo");
    }
    if (n > 9)
        txt(29, 646, 0, FAINT, "%02d / %02d", ui.field + 1, n);
}
static void overlays(void) {
    if (!ui.modal || ui.modal >= HOME)
        return;
    flush();
    rect(158, 146, 708, 472, 0x101516);
    edge(158, 146, 708, 472, LINE);
    if (ui.modal == CLIPMENU) {
        txt(189, 166, 2, TEXT, "%s   /   Clip %02d", track_name(&song, ui.track), ui.scene + 1);
        int first = ui.clipaction < CLIP_QUICK_COUNT ? 0 : visible(ui.clipaction, CLIP_ACTIONS, 10);
        txt(754, 175, 0, FAINT, "%d/%d", ui.clipaction + 1, CLIP_ACTIONS);
        for (int i = first; i < first + 10; i++) {
            int y = 210 + (i - first) * 39;
            if (first < CLIP_QUICK_COUNT && i >= CLIP_QUICK_COUNT) {
                if (i == CLIP_QUICK_COUNT) rect(180, y + 4, 661, 2, LINE);
                y += 12;
            }
            if (i == ui.clipaction)
                rect(180, y, 661, 38, CELL);
            label(201, y + 4, 1, i == ui.clipaction ? LIME : MUTED, clipactions[i]);
            Track *a = &song.track[ui.track];
            Clip *c = &song.clip[ui.scene][ui.track];
            if (i == PATCH_COLOR || i == TRACK_COLOR) {
                int index = i == TRACK_COLOR ? song.track_color[ui.track] : song.instrument_color[selected_patch()];
                rect(590, y + 13, 21, 11, accent_ink(index));
                label(622, y + 5, 1, TEXT, i == TRACK_COLOR && !index ? "Follow patch" : accents[index].name);
            }
            if (i == CLIP_MUTE || i == CLIP_SOLO) {
                int on=song.clip_state[ui.scene][ui.track]&(i==CLIP_MUTE?1:2);
                label(730,y+5,1,on?LIME:MUTED,on?"On":"Off");
            }
            if (i == CLIP_MODE)
                label(590, y + 5, 1, TEXT, a->free_mode ? "Free" : "Track");
            if (i == CLIP_TRACK_PATCH || i == CLIP_PATCH) {
                int p = i == CLIP_TRACK_PATCH ? a->patch : c->patch;
                txt(590, y + 5, 0, TEXT, "%02d  %s", p + 1, song.patch[p].type == KIT ? kit_names[song.kit[p]] : engines[song.patch[p].type]);
            }
            if (i == CLIP_LENGTH)
                txt(590, y + 5, 1, TEXT, "%d", c->length);
        }
    } else if (ui.modal == PADS) {
        txt(190, 170, 2, TEXT, "Performance pads    /    T%02d", ui.track + 1);
        const char *keys[] = {"LEFT", "DOWN", "UP", "RIGHT", "B", "A", "Y", "X"};
        int drum = pad_kit();
        if(drum) txt(190,219,0,MUTED,"%s  /  BANK %d",kit_names[pad_model()],ui.kit_page+1);
        for (int i = 0; i < 8; i++) {
            int x = 190 + (i % 4) * 163, y = 252 + (i / 4) * 91;
            rect(x, y, 149, 75, i == ui.padlast ? LIME : CELL);
            label(x + 10, y + 5, 0, i == ui.padlast ? INK : MUTED, keys[i]);
            char note[8];
            note_name(pad_note(i), note);
            label(x + 10, y + 28, drum ? 1 : 2, i == ui.padlast ? INK : TEXT, drum ? pad_drum_name(i) : note);
        }
        label(190, 462, 1, ui.padrec ? CORAL : MUTED,
              ui.padrec ? "REC ARMED  /  current step" : "Audition");
        label(190, 525, 0, TEXT, drum ? "SELECT  Arm     L/R  Kit bank     MENU  Close" : "SELECT  Arm     L/R  Octave     MENU  Close");
    } else if (ui.modal == CONFIRM) {
        label(201, 234, 3, TEXT, confirmations[ui.confirm]);
        label(202, 344, 1, MUTED, ui.confirm >= 4 && ui.dirty ? "Current edits are unsaved." : "");
        label(203, 461, 1, CORAL, "A  Confirm");
        label(477, 461, 1, TEXT, "B  Cancel");
    } else {
        label(195, 170, 3, TEXT, "Controls");
        const char *help[] = {
            "D-pad      Move around the current page", "L / R      Previous / next page",
            "A          Launch, enter or edit",        "X / Y      Actions shown along the bottom",
            "START      Start / stop transport",       "SELECT     Show / close this guide",
            "SELECT+Y   Mixer      SELECT+A   Inserts & EQ",
            "F1  Mixer     F2  Track sends     MENU  Project",
            "L2/R2  Track     L3  Engines     R3  Live FX",
            "SELECT+L   Decks      SELECT+R   Master FX",
            "X   Settings       SELECT+START   Exit Relay"};
        for (int i = 0; i < (int)(sizeof help/sizeof *help); i++)
            label(196, 225 + i * 33, 1, i == 0 ? LIME : MUTED, help[i]);
    }
}
static void draw_surface(const Meter *m,int height,int page);
void draw(const Meter *m) {
    if(joined_panels) panel_viewport(0);
    int compact=compact_live_view();
    int focused=primary_editor();
    int adaptive_session=!brick_controls && ui.modal==NONE && (ui.page==SESSION || ui.page==MIXER);
    int height=compact || focused || adaptive_session ? live_height(primary_window):768;
    if(height!=primary_height) {
        SDL_RenderSetLogicalSize(ren,1024,height);
        SDL_SetRenderDrawColor(ren,0,0,0,255);SDL_RenderClear(ren);
        primary_height=height;
    }
    if(compact || focused) {
        draw_surface(m,height,focused?surface_page():SURFACE_LIVE);
        flush();if(!joined_panels) SDL_RenderPresent(ren);return;
    }
    if(companion_active() && ui.modal==ROLL) {
        header(m,"Session");session(m);
        label(27,704,1,MUTED,"Clip editor below     B  Session");
        flush();if(!joined_panels) SDL_RenderPresent(ren);return;
    }
    if(companion_active() && ui.modal==PERFORM && !ui.fx_tab) {
        header(m,"Mix overview");mixer_console(m);
        label(27,704,1,MUTED,"Master FX below     L/R  Decks     B  Session");
        flush();if(!joined_panels) SDL_RenderPresent(ren);return;
    }
    if (ui.modal >= HOME) {
        stage_draw(m);
        flush();
        if(!joined_panels) SDL_RenderPresent(ren);
        return;
    }
    header(m,NULL);
    if (ui.page == SESSION)
        session(m);
    else if(ui.page==MIXER) mixer_console(m);
    else if(ui.page==INSTRUMENT) instrument_console(m);
    else if(ui.page==PROCESS || ui.page==SENDS || ui.page==MASTER) rack_console(m);
    else inspector(m);
    rect(24, primary_height-82, 976, 1, LINE);
    const char *hint = ui.page == SESSION ? "A  Launch     X  Pattern     Y  Track / clip"
                       : ui.page == PROJECT ? "Up/down  Select     Left/right  Adjust     A  Open"
                       : ui.page == CHAIN   ? "X/Y  Chain position     D-pad  Select / adjust"
                       : ui.page == SENDS   ? "Up/down  Parameter     Left/right  Adjust"
                                            : "X/Y  Track     Up/down  Parameter     Left/right  Adjust";
    if(ui.page==INSTRUMENT) {
        if(ui.instrument_open==PICK_ENGINE)
            hint="Up/down  Engine    A  Open instrument    X  Listen    B  Back";
        else if(ui.instrument_open==PICK_BANK) hint="Up/down  Bank    A  Open    X  Play    B  Back";
        else if(ui.instrument_open==PICK_PRESET) hint=engine_order[engine_selection()]==song.patch[selected_patch()].type?
            "Left/right  Bank   X  Listen   A  Load   Y  Save as   B  Back":
            "Left/right  Bank    X  Listen    A  Load    B  Back";
        else if(!ui.panel) hint="Up/down  Section    A  Open    X  Play    Y  Banks    B  Engines";
        else if(!ui.rack) hint="Up/down  Preset     A  Load + play     B  Sections";
        else hint="Up/down  Parameter     Left/right  Adjust     X  Play     B  Sections";
    }
    if(ui.page==MIXER) hint="Left/right  Track    Up/down  Adjust    A  Control    X  Mute    Y  Solo";
    if(ui.page==PROCESS || ui.page==SENDS || ui.page==MASTER) hint=ui.panel?"D-pad  Select / adjust    X/Y  Track    B  Rack":"Up/down  Device    A  Open    B  Back";
    if(ui.page==SENDS && !ui.panel) hint="Up/down  Bus    X/Y  Source track    A  Edit    B  Back";
    if(ui.page==PROCESS && !ui.panel) hint="Up/down  Slot    X/Y  Track    A  Edit    B  Back";
    if(ui.page==MASTER && ui.panel) hint="D-pad  Select / adjust    B  Rack";
    if((ui.page==PROCESS || ui.page==MASTER) && ui.panel==1 && ui.rack<RACK_SLOTS)
        hint="D-pad  Select / adjust    A  Browse    Y  Swap    B  Rack";
    if(ui.page==PROCESS && ui.rack==RACK_SLOTS && ui.panel)
        hint="Up/down  Bus    Left/right  Send level    A  Return effect    B  Rack";
    if(ui.page==SENDS && ui.panel==1) hint="D-pad  Select / adjust    A  Browse    B  Back";
    if((ui.panel==3 || ui.panel==4) && (ui.page==SENDS || ui.page==PROCESS || ui.page==MASTER)) hint="Up/down  Browse     A  Load     B  Cancel";
    if(ui.panel==2 && (ui.page==SENDS || ui.page==PROCESS || ui.page==MASTER)) hint="Up/down  Device     Left/right  Page     A  Load     B  Cancel";
    if(ui.page==SESSION) {
        if(ui.scene_col) hint="A  Launch scene    Right  Select track    X  Edit    Y  Clip";
        else if(m->running && m->active[ui.track]==ui.scene)
            hint="A  Restart    SELECT+Down  Stop clip    X  Edit    Y  Clip";
        else if(!song.clip[ui.scene][ui.track].length)
            hint="A / SELECT+Down  Stop clip    X  Edit    Y  Clip";
        else hint="A  Launch    SELECT+Down  Stop clip    X  Edit    Y  Clip";
    }
    if (ui.modal == CLIPMENU)
        hint = "Up/down  Select     Left/right  Adjust     A  Open     B  Back";
    if (ui.modal == PADS)
        hint = "D-pad / ABXY  Play     START  Transport";
    if (ui.modal == HELP) hint="X  Settings     B  Back";
    if (ui.modal == CONFIRM) hint="B  Back";
    label(26, primary_height-68, 1, TEXT, hint);
    label(26, primary_height-30, 0, FAINT, ui.page==INSTRUMENT && ui.instrument_open==PICK_PRESET && !ui.user_bank?"MENU  Pin / unpin     SELECT  Sound type     L/R  Pages     START  Transport":ui.page==SESSION?"SELECT+Left  Mute   SELECT+Right  Solo   Hold SELECT  Reset M/S":ui.page==MIXER?"Hold SELECT  Reset all M/S":ui.page==PROCESS || ui.page==SENDS?(brick_controls?"F2  Track sends     L2/R2  Track     L/R  Pages":"D-pad  Edit     L/R  Pages     SELECT  Help"):"L/R  Pages      START  Transport      SELECT  Help");
    if ((int32_t)(ui.message_until - SDL_GetTicks()) > 0)
        label(669, primary_height-30, 0, LIME, ui.message);
    overlays();
    flush();
    if(!joined_panels) SDL_RenderPresent(ren);
}

#include "stage_draw.inc"

#include "surface_draw.inc"
