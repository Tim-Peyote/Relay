#include "library.h"
extern const int drumnotes[];
extern const char *const drumlabels[];
extern const char alphabet[];
int iskit(void);
int single_drum(void);
static void stagefoot(const char *a, const char *b) {
    rect(24, 680, 976, 1, LINE);
    label(26, 695, 1, TEXT, a);
    if ((int32_t)(ui.message_until - SDL_GetTicks()) > 0)
        label(26, 734, 0, CORAL, ui.message);
    else
        label(26, 734, 0, MUTED, b);
}
static void cover(int x, int y, int w, int h, int seed, Color accent) {
    SDL_Rect clip = {x, y, w, h};
    SDL_RenderSetClipRect(ren, &clip);
    rect(x, y, w, h, CELL);
    for (int i = 0; i < 12; i++)
        for (int j = 0; j < 7; j++)
            rect(x + 17 + i * 38, y + 15 + j * 38, 2, 2, LINE);
    int shape = seed % 5;
    // Store a single wireframe per library selection; rendering each meter tick only submits the cached
    // paths.
    static SDL_Point paths[23][144];
    static int last = -1;
    if (seed != last) {
        last = seed;
        for (int k = 0; k < 23; k++)
            for (int j = 0; j < 144; j++) {
                float u = j / 143.f, t = u * 6.2831853f, z = k / 22.f, xx, yy;
                if (shape == 1) {
                    float a = t + .46f * z;
                    xx = .50f + .34f * sinf(2 * a + .75f * z);
                    yy = .49f + .31f * sinf(3 * a + .48f);
                } else if (shape == 2) {
                    xx = .10f + .80f * u;
                    float a = sinf(12.56637f * u + z * .65f);
                    yy = .22f + z * .55f - .13f * tanhf(6 * a) * expf(-1.6f * u);
                } else if (shape == 3) {
                    float a = t + .25f * z, r = .20f + .13f * cosf(3 * a + .7f * z);
                    xx = .50f + 1.02f * r * cosf(a) + .09f * (z - .5f);
                    yy = .49f + 1.03f * r * sinf(a) + .12f * (z - .5f);
                } else {
                    float env = expf(-20 * (u - .53f) * (u - .53f));
                    xx = .045f + .91f * u;
                    yy = .29f + z * .47f - .28f * env * (.65f + .35f * sinf(9 * u + 3 * z));
                }
                paths[k][j] = (SDL_Point){x + (int)(xx * w), y + (int)(yy * h)};
            }
    }
    for (int k = 0; k < 23; k++) {
        SDL_Color c = color(k == 13 ? accent : k % 4 == 0 ? TEXT : FAINT);
        SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, 255);
        SDL_RenderDrawLines(ren, paths[k], 144);
    }
    for (int i = 0; i < 32; i++)
        rect(x + 12 + i * (w - 24) / 32, y + h - (i % 4 ? 7 : 11), 1, i % 4 ? 3 : 7, MUTED);
    SDL_RenderSetClipRect(ren, NULL);

}
static const char *home_item(int index) {
    if(ui.homecat==HOME_DEMOS) return library_demo_info(index).name;
    if(ui.homecat==HOME_NEW) return index==0?"Empty Session":"My templates";
    if (!index) return ui.cue_library ? "Browse project packs" : "New project";
    if(ui.cue_library && index==home_count()-1) return "Demos";
    if (ui.cue_library && index > project_count) return "Previous live set";
    if (has_drafts && index == project_count + 1) return "Live drafts";
    if (!ui.cue_library && index==home_demo_index()) return "Demos";
    if (!ui.cue_library && index==home_settings_index()) return "Settings";
    if (index > project_count) return "Exit Relay";
    return library_slots[project_slots[index-1]];
}
static void home_draw(const Meter *m) {
    int creating=ui.homecat==HOME_NEW,show_demos=ui.homecat==HOME_DEMOS;
    label(29, 76, 3, TEXT, ui.cue_library ? "Load deck B" : creating ? "New project" : show_demos ? "Demos" : "Projects");
    if(!ui.cue_library) {
        rect(718,75,279,55,CELL);
        label(731,91,0,MUTED,"SELECT");
        label_fit(809,86,1,TEXT,tr("Settings"),178);
    }
    if (creating) label(29, 158, 1, MUTED, "Start empty or choose a template");
    int count = home_count();
    int first = visible(ui.homepos, count, 7);
    for (int i = first; i < first + 7 && i < count; i++) {
        int y = 220 + (i - first) * 60;
        int sel = i == ui.homepos;
        if (ui_skin == 1) {
            rect(24, y, 490, 53, sel ? 0x303132 : BG);
            if (!sel)
                rect(24, y + 52, 490, 1, LINE);
            else
                rect(24, y, 5, 53, 0xff784d);
        } else
            rect(24, y, 490, 53, sel ? LIME : PANEL);

        const char *name = home_item(i);
        label_raw(42,y+9,2,sel?INK:TEXT,!ui.homecat && i>0 && i<=project_count?name:tr(name));
        if (sel)
            label(473, y + 11, 1, INK, ">");
    }
    if(show_demos && !count) {
        label_raw(29,220,1,MUTED,"projects/demos/*.rly");
        label(29,700,1,TEXT,"B   Projects");
        return;
    }
    int idx = ui.homepos;
    Color accent = CORAL;
    if(!ui.homecat && idx>0 && idx<=project_count) {
        const LibraryPatternMap *map=&library_patterns[project_slots[idx-1]];
        rect(544,153,455,267,PANEL);
        txt(562,165,1,TEXT,"Clips: %d",map->clips);
        for(int scene=0;scene<SCENES;scene++) for(int track=0;track<TRACKS;track++) {
            int occupied=map->tracks[scene]&(1u<<track);
            rect(562+track*35,214+scene*8,32,6,occupied?CORAL:CELL);
        }
    } else cover(544, 153, 455, 267, idx, accent);
    rect(544, 428, 455, 209, PANEL);
    const char *title = home_item(idx);
    label_raw(561,438,2,TEXT,!ui.homecat && idx>0 && idx<=project_count?title:tr(title));
    if(show_demos) {
        DemoInfo demo=library_demo_info(idx);
        label_raw(561,501,1,MUTED,tr(demo.genre));
        if(demo.bpm) txt(561,550,2,accent,"%d BPM",demo.bpm);
    } else if (creating && !idx) {
        label(561,501,0,MUTED,"Start from scratch");
    } else if (creating) {
        label(561, 501, 0, MUTED, "Your saved instruments and sends");
    } else if(ui.cue_library && idx==home_count()-1) {
        label(561,501,0,MUTED,"Choose a demo for deck B");
    } else if (ui.cue_library && idx > project_count) {
        txt(561, 501, 1, MUTED, "%.20s", deck_previous());
        label(561, 550, 0, CORAL, "Includes live edits");
    } else if (idx==home_demo_index() && !ui.cue_library) {
        txt(561,501,0,MUTED,"%d",local_demo_count);
    } else if (idx==home_settings_index() && !ui.cue_library) {
        label(561,501,0,MUTED,"Theme, language and updates");
        label_raw(561,550,1,accent,"Relay " RELAY_BUILD);
    } else if (idx > project_count) {
        label(561, 501, 0, MUTED, has_drafts && idx == project_count + 1 ? "Recover edits from a live transition" :
              "Return to the device menu");
    } else if (idx) {
        int slot = project_slots[idx - 1];
        txt(561, 501, 1, TEXT, "%d BPM   /   Project %02d", library_bpm[slot], slot + 1);
        label(561, 550, 0, accent, ui.cue_library ? "A  Load into deck B" : ui.library_only ? "A  Open project" : "Y  Cue for transition");
    } else {
        label(561, 501, 0, MUTED, ui.cue_library ? "Internal storage or SD" : "Start with instruments and sends");
        txt(561, 550, 1, accent, "%d saved project%s", project_count, relay_language || project_count==1 ? "" : "s");
    }
    stagefoot(show_demos && ui.cue_library ? "A  Load deck B     B  Projects" : show_demos ? "A  Open     B  Projects" : ui.cue_library ? "A  Load deck B     B  Transition" : creating ? "A  Select     B  Projects"
                       : ui.library_only ? (idx && idx <= project_count ? "A  Open     X  Delete     B  Exit" : "A  Select     B  Exit")
                       : idx && idx <= project_count ? "A  Open     X  Delete     Y  Cue     B  Back"
                       : "A  Select     B  Back     MENU  Project",
              show_demos && !ui.cue_library ? "START  Open and play" : creating ? "New projects start with empty clips"
                       : ui.library_only && !ui.cue_library ? "L/R  Page     SELECT  Settings" : m->running ? "Current set is playing" : "L/R  Page     START  Transport");

}
static void browser_draw(void) {
    label(26, 72, 3, TEXT,
          (const char *[]){"Open project", "Load sample", "Wavetable A", "Wavetable B",
                           "Instrument banks", "My templates", "Live drafts"}[browse_kind]);
    if (browse_kind == BROWSE_TEMPLATE) label(27, 154, 0, MUTED, "Saved instrument setups");
    else if (browse_kind == BROWSE_DRAFT) label(27,154,0,MUTED,"Open a working copy or cue it on deck B");
    else txt(27, 154, 0, LIME, "%s  /  %.72s", browse_sd==5?"TB-303 PANELS":browse_sd==4?"SOUND CHARTS":browse_sd==3?"ROLAND LIBRARY":browse_sd == 2 ? "GRAINBRICK" : browse_sd == 1 ? "SD CARD" : "INTERNAL",
        strlen(browdir) > 72 ? browdir + strlen(browdir) - 72 : browdir);
    int first = visible(entry_index, nentries, 8);
    if (!nentries)
        label(32, 237, 2, MUTED, browse_kind == BROWSE_TEMPLATE ? "No saved templates" : "No matching files");
    for (int i = first; i < first + 8 && i < nentries; i++) {
        int y = 206 + (i - first) * 54, sel = i == entry_index;
        rect(24, y, 976, 47, sel ? CELL : PANEL);
        label(40, y + 10, 0, sel ? LIME : FAINT,
              entries[i].dir                  ? "DIR"
              : browse_kind == BROWSE_TEMPLATE ? "KIT"
              : (browse_kind == BROWSE_PROJECT || browse_kind == BROWSE_DRAFT) ? "SET"
              : browse_kind == BROWSE_DX      ? "BANK"
                                              : "WAV");
        int length = strlen(entries[i].name);
        if (browse_kind == BROWSE_TEMPLATE || browse_kind == BROWSE_DRAFT) length -= 4;
        txt(114, y + 7, 2, sel ? TEXT : MUTED, "%.*s", bound(length, 0, 62), entries[i].name);
    }
    if (browse_kind == BROWSE_TEMPLATE)
        stagefoot("A  Start project     X  Delete template     B  Back", "L/R  Page");
    else if (browse_kind == BROWSE_DRAFT)
        stagefoot(ui.library_only?"A  Open     X  Delete     B  Back":"A  Open     X  Delete     Y  Cue     B  Back","L/R  Page");
    else stagefoot("A  Open     X  Internal / SD     L/R  Page     B  Parent", browse_kind == BROWSE_PROJECT ? "Y  Cue project into deck B" : browse_kind == BROWSE_SAMPLE ? "Y  GrainBrick samples" : "Select a file to load it into the instrument");
}
static void roll_draw(const Meter *m) {
    int t = ui.track, s = ui.scene, kit = iskit(), r = ui.row;
    const Clip *c = &song.clip[s][t];
    int length = c->length ? c->length : 16;
    int first = (r / 16) * 16, rows = kit ? 9 : 15, dh = kit ? 46 : 29;
    int base = bound(ui.rollnote - 7, 1, 106);
    label(26, 65, 3, TEXT, kit ? "Drum grid" : "Piano roll");
    txt(555, 88, 0, MUTED, "T%02d / CLIP %02d   %s   %02d STEPS", t + 1, s + 1,
        song.track[t].free_mode ? "FREE" : "TRACK", length);
    for (int j = 0; j < 16 && first + j < length; j++)
        txt(166 + j * 52, 160, 0, (j % 4) ? FAINT : TEXT, "%02d", first + j + 1);
    if (single_drum()) {
        label(28, 234, 2, TEXT, engines[song.patch[selected_patch()].type]);
        for (int j = 0; j < 16 && first + j < length; j++) {
            int row = first + j, x = 154 + j * 52;
            Step st = c->steps[row];
            rect(x, 223, 48, 73, st.note ? CORAL : CELL);
            if (row == r)
                edge(x, 218, 49, 84, LIME);
            if (m->running && m->active[t] == s && m->position[t] == row)
                rect(x, 310, 48, 5, LIME);
            int h = st.note ? st.vel * 145 / 127 : 0;
            rect(x, 355, 48, 151, PANEL);
            rect(x, 505 - h, 48, h, st.note ? LIME : LINE);
        }
        label(28, 409, 1, MUTED, "Velocity");
        txt(27, 565, 1, TEXT, "Step %02d     Velocity %d     Gate %d%%", r + 1, c->steps[r].vel,
            c->steps[r].gate);
        stagefoot("A  Toggle hit     Up/down  Velocity     X  Tracker",
                  handheld_model==RG_DS_PLUS?"Left/right  Time     SELECT+Up  Step controls":"Left/right  Time     MENU  Step controls     SELECT  Audition");
        return;
    }
    int model=song.kit[selected_patch()];
    int lowest=kit?bound(kit_note_row(model,ui.rollnote)-rows+1,0,kit_rows(model)-rows):0;
    if(kit && kit_rows(model)>rows)
        txt(26,160,0,MUTED,"%d-%d / %d",lowest+1,lowest+rows,kit_rows(model));
    for (int i = 0; i < rows; i++) {
        int lane=lowest+rows-1-i;
        int n = kit ? kit_row_note(model,lane) : base + rows - 1 - i, y = 196 + i * dh,
            black = ((0x54a >> (n % 12)) & 1);
        char note[8];
        note_name(n, note);
        rect(25, y, 125, dh - 2, n == ui.rollnote ? LIME : kit ? PANEL : black ? 0x252d2e : 0x434c48);
        label(36, y + 2, kit ? 1 : 0, n == ui.rollnote ? INK : TEXT,
              kit ? kit_row_name(model,lane) : note);
        for (int j = 0; j < 16 && first + j < length; j++) {
            int row = first + j, x = 154 + j * 52;
            rect(x, y, 50, dh - 2, j % 4 == 0 ? 0x293532 : ((j / 4) & 1) ? 0x222a29 : PANEL);
            if (m->running && m->active[t] == s && m->position[t] == row)
                rect(x, y, 4, dh - 2, FAINT);
        }
        // Draw notes from earlier pages as sustained tails into the current page.
        for (int row = 0; row < first + 16 && row < length; row++) {
            const Step st = c->steps[row];
            if (!st.note)
                continue;
            for (int v = 0; v < 4; v++) {
                int pitch = v ? song.chord[s][t][row][v - 1] : st.note;
                if (pitch != n)
                    continue;
                int dur = song.lengths[s][t][row][v];
                if (dur < 1)
                    dur = 1;
                int start = row > first ? row : first;
                int end = bound(row + dur, 0, first + 16);
                if (end <= start)
                    continue;
                int offset = row >= first ? song.timing[s][t][row] * 48 / 24 : 0;
                int x = 155 + (start - first) * 52 + offset;
                rect(x, y + 4, (end - start) * 52 - 5 - offset, dh - 10, kit ? CORAL : LIME);
                int velocity = v && song.chord_velocity[s][t][row][v-1] ? song.chord_velocity[s][t][row][v-1] : st.vel;
                if(row >= first) rect(x,y+dh-8,1+velocity*38/127,2,TEXT);
                if(ui.rolllength && row==r && n==ui.rollnote)
                    txt(620,122,0,TEXT,ui.rolllength==2 ? "Velocity  %d / 127" : "Length  %d steps",ui.rolllength==2 ? velocity : dur);
                if (!kit && dur > 1)
                    rect(x + 3, y + 8, 4, dh - 18, INK);
            }
        }
        if (n == ui.rollnote)
            edge(154 + (r - first) * 52, y, 51, dh - 1, ui.rolllength ? TEXT : CORAL);
    }
    stagefoot(ui.rolllength==2 ? "Left/right  Velocity     Y  Done" : ui.rolllength==1 ? "Left/right  Note length     Y  Velocity"
                            : "A  Add/remove     X  Tracker     Y  Length     SELECT  Audition",
              handheld_model==RG_DS_PLUS?"D-pad  Time / pitch     SELECT+Up  Step controls     B  Session":"D-pad  Time / pitch     L/R  16 steps     MENU  Step controls     B  Session");
}
static const char *const live_divisions[]={"1/4","1/8 dotted","1/8","1/16 dotted","1/8 triplet","1/16","1/16 triplet","1/32"};
static void perf_setting(int mode,int x,char *value,size_t size) {
    if(mode==1 || mode==3 || mode==4) snprintf(value,size,"%s",live_divisions[x*7/100]);
    else if(mode==0) {
        if(x==50) snprintf(value,size,"Open");
        else snprintf(value,size,"%s %d%%",x<50?"LP":"HP",abs(x-50)*2);
    } else if(mode==2) snprintf(value,size,"%d ms",80+920*x/100);
    else snprintf(value,size,"%.0f ms",(960+x*38)*1000.f/SR);
}
/* One draw call per diagram. The moving accent follows the transport's sixteenths. */
static void perf_diagram(int x,int y,int mode,int macro,int depth,int on,const Meter *m) {
    SDL_Rect strokes[24];
    int spacing=2+(100-macro)*5/100;
    for(int i=0;i<24;i++) {
        int n=0, position=i%spacing;
        switch(mode) {
        case 0: n=bound(24-(macro<50?i:23-i)*2+24-abs(macro-50)/2,2,24);break;
        case 1: n=23-position*18/spacing;break;
        case 2: n=bound(25-(i*i)/(16+macro/6),1,24);break;
        case 3: n=4+position*20/(spacing-1);break;
        case 4: n=(i%spacing==0)?24-i*18/24:2;break;
        case 5: n=3+((i*17+i*i*5)%23);break;
        }
        int h=2+n*depth/100;
        strokes[i]=(SDL_Rect){x+11*i,y+26-h,mode==4?4:7,h};
    }
    SDL_Color c=color(on?CORAL:FAINT);
    SDL_SetRenderDrawColor(ren,c.r,c.g,c.b,255);
    SDL_RenderFillRects(ren,strokes,24);
    if(on && m->running) rect(x+(m->tick%16)*253/15,y+30,8,3,CORAL);
}
static void perform_draw(const Meter *m) {
    label(27, 66, 3, TEXT, ui.fx_tab ? "Transition" : "Master performance");
    label(732, 92, 0, MUTED, "L/R  FX / DECKS");
    if (ui.fx_tab) {
        int p = deck_percent();
        rect(28, 173, 460, 200, PANEL);
        rect(508, 173, 488, 200, PANEL);
        label(53, 196, 0, LIME, "DECK A");
        txt(53, 254, 2, TEXT, "%.22s", song.name);
        label(539, 196, 0, CORAL, "DECK B");
        txt(539, 254, 2, TEXT, "%.24s", deck_warming() ? "Preparing instruments" : cue_loading() ? "Loading WAVs..." : deck_state() ? deck_title() : "Choose a project");
        txt(33, 431, 1, MUTED, "%s",
            deck_cut_pending() ? "Cut on downbeat" : (const char *[]){"Ready", "Cued", "Waiting for downbeat", "Crossfading"}[deck_state()]);
        if (deck_following()) txt(33, 463, 0, CORAL, "NEXT   %.20s", deck_following());
        rect(35, 502, 947, 8, LINE);
        rect(35, 502, p * 947 / 100, 8, LIME);
        rect(35 + p * 931 / 100, 482, 16, 48, CORAL);
        txt(35, 560, 2, TEXT, "%d bars", ui.fadebars);
        txt(800, 560, 1, MUTED, "%3d%%", p);
        stagefoot("Y  Load B     A  Fade     SELECT  Cut     X  Cancel",
                  brick_controls ? "Left/right or L-stick  Fader     Up/down  Bars     R3 + pad  Punch" :
                  "Left/right  Fader     Up/down  Bars     Hold R + pad  Punch FX");
    } else {
        if(!ui.xy) {
            const char *keys[]={"UP","RIGHT","DOWN","LEFT","X","Y"};
            for(int i=0;i<6;i++) {
                int x=28+(i%3)*329,y=179+(i/3)*197, on=master_mode==i&&(master_y||master_x!=50);
                int macro=on?master_x:song.pad_x[i], depth=on?master_y:song.pad_y[i];
                char value[24];perf_setting(i,macro,value,sizeof value);
                rect(x,y,312,179,on?CELL:PANEL);
                rect(x,y,312,4,on?CORAL:LINE);
                label(x+17,y+11,0,on?CORAL:MUTED,keys[i]);
                label(x+16,y+37,2,TEXT,master_modes[i]);
                perf_diagram(x+19,y+84,i,macro,depth,on,m);
                label(x+17,y+133,1,on?CORAL:MUTED,value);
                txt(x+230,y+134,0,MUTED,"%d%%",depth);
            }
            label(29,604,1,LIME,ui.punch?"PUNCH":"TOGGLE");
            stagefoot("D-pad / X / Y  Play     SELECT  Punch / toggle     A  X-Y     B  Back",
                      ui.punch?"Release for dry. Hold a second pad to switch temporarily.":"Press the same pad again for dry.");return;
        }
        int x = 68 + master_x * 8, y = 566 - master_y * 3;
        rect(36, 171, 940, 433, PANEL);
        for (int i = 0; i < 9; i++)
            rect(67 + i * 100, 222, 1, 344, LINE);
        for (int i = 0; i < 7; i++)
            rect(68, 266 + i * 50, 800, 1, LINE);
        rect(68, y, 800, 1, MUTED);
        rect(x, 222, 1, 344, MUTED);
        rect(x - 8, y - 8, 17, 17, CORAL);
        label(60, 183, 2, LIME, master_modes[master_mode]);
        label(786, 182, 0, MUTED, master_hold ? "KEEP ON EXIT" : "DRY ON EXIT");
        char value[24];perf_setting(master_mode,master_x,value,sizeof value);
        const char *axis=(const char *[]){"Filter","Repeat","Stop","Reverse","Echo","Grain"}[master_mode];
        txt(39,627,1,TEXT,"X   %s   %s",axis,value);
        txt(650,627,1,LIME,"Y   Depth  %d%%",master_y);
        stagefoot("X  Pads    Y  Keep on exit    SELECT  Save pad    A  Reset    B  Back",
                  "D-pad  X-Y     SELECT + direction  Fine     SELECT + R  Master FX");
    }
}
static void app_settings_draw(const Meter *m) {
    if(ui.library_only) {
        rect(0,0,1024,768,BG);rect(0,0,1024,50,PANEL);
        label(26,7,2,LIME,"Relay");label(29,68,3,TEXT,"Settings");rect(24,130,976,1,LINE);
    }
    else header(m,"Settings");
    label(30,158,1,MUTED,"Interface");
    label(30,379,1,MUTED,"Updates");
    for(int i=0;i<PREF_COUNT;i++) {
        int y=201+(i%2)*77+(i>=PREF_AUTO?221:0),active=i==ui.preference;
        rect(24,y,976,69,active?CELL:PANEL);
        if(active) rect(24,y,5,69,CORAL);
        label_fit(46,y+19,2,TEXT,tr(preference_names[i]),i==PREF_THEME?340:500);
        if(i==PREF_THEME) {
            for(int t=0;t<3;t++) {
                int x=402+t*194,chosen=t==ui_skin;
                rect(x,y+9,188,51,chosen?LIME:BG);
                label_fit(x+9,y+22,1,chosen?INK:MUTED,tr(preference_option(i,t)),170);
            }
        } else label_fit(574,y+21,1,active?CORAL:MUTED,tr(preference_option(i,preference_current(i))),398);
    }
    label_raw(31,611,1,MUTED,handheld_name());
    label_raw(736,611,1,MUTED,"Relay " RELAY_BUILD);
    stagefoot("Up/down  Select     Left/right  Change     A  Choose     B  Back","");
}
void stage_draw(const Meter *m) {
    if(ui.modal==APP_SETTINGS) {app_settings_draw(m);return;}
    rect(0, 0, 1024, 768, BG);
    rect(0, 0, 1024, 50, PANEL);
    label(26, 7, 2, LIME, "Relay");
    if(!ui.library_only) txt(158, 15, 0, MUTED, "%.25s%s", song.name, ui.dirty ? " *" : "");
    if(ui.modal==UPDATE_TRANSFER) {
        int phase=transfer.phase;
        label(30,81,3,TEXT,"Update");label_raw(32,168,1,MUTED,*offered_version()?offered_version():"GitHub Releases");
        label(32,281,3,phase==TRANSFER_ERROR?CORAL:TEXT,phase==TRANSFER_ERROR?update_status():transfer_names[phase]);
        int known=transfer.total>0;
        int percent=known?(int)(100*transfer.bytes/transfer.total):0;
        if(known) txt(784,279,3,LIME,"%d%%",percent);
        int wave=(SDL_GetTicks()/80)%40;
        for(int i=0;i<40;i++) {
            int lit=known?i*100<percent*40:phase==TRANSFER_CONNECT && (i+40-wave)%40<4;
            rect(32+i*24,374,19,49,lit?LIME:LINE);
        }
        if(known) txt(32,450,1,MUTED,"%.1f / %.1f MiB",transfer.bytes/1048576.,transfer.total/1048576.);
        label(32,553,1,TEXT,phase==TRANSFER_READY?"Install on next launch":"Your projects and sounds stay on device.");
        stagefoot(phase>=TRANSFER_READY?"B  Back":"B  Continue in background","");return;
    }
    if(ui.modal==UPDATE_PROMPT){
        label(28,78,3,TEXT,"Update Relay?");
        label(29,190,1,MUTED,"Available version");
        label_raw(29,242,3,TEXT,offered_version());
        label(29,370,1,MUTED,"Download now. Install on next launch.");
        label(29,425,1,MUTED,"Your projects and sounds stay on device.");
        stagefoot("A  Update     B  Later","GitHub Releases");return;
    }
    if(ui.modal==PERFORM) {
        if(recording() || record_failed()) label(395,15,0,CORAL,record_failed()?"REC ERROR":"REC WAV");
        if(!ui.fx_tab && deck_state()) txt(523,15,0,LIME,deck_state()==3?"FADE %d%%":deck_state()==2?"B WAIT":"B CUED",deck_percent());
        if(ui.fx_tab && quick_punching() && live_held()) label(526,15,0,CORAL,master_modes[master_mode]);
        for(int c=0;c<2;c++) {
            rect(875,39+c*4,108,2,LINE);
            rect(875,39+c*4,bound(m->output[c].level*108,0,108),2,LIME);
        }
    }
    if(ui.library_only) label(843,15,0,MUTED,"BUILD " RELAY_BUILD);
    else {
        txt(716, 12, 1, TEXT, "%.0f BPM", m->bpm);
        label(883, 13, 0, m->running ? LIME : MUTED, m->running ? "PLAY" : "STOP");
    }
    rect(25, 137, 974, 1, LINE);
    if (ui.modal == HOME)
        home_draw(m);
    else if (ui.modal == FILES)
        browser_draw();
    else if(ui.modal==BANK_PROGRAMS && instrument_bank.count) {
        label(27,72,3,TEXT,native_model_name(instrument_bank.programs[0].model));
        txt(27,154,1,MUTED,"%d programs",instrument_bank.count);
        int row=instrument_bank_row,first=visible(row,instrument_bank.count,8);
        for(int i=first;i<first+8 && i<instrument_bank.count;i++) {
            BankProgram *v=&instrument_bank.programs[i];int y=206+(i-first)*54;
            rect(27,y,966,49,i==row?CELL:PANEL);
            txt(43,y+8,1,i==row?CORAL:MUTED,"%03d",v->slot);
            label_raw(126,y+7,2,i==row?TEXT:MUTED,v->name);
            if(!native_playable(v)) label(740,y+12,1,FAINT,(v->model==BANK_M1 || v->model==BANK_D50)?"PCM unavailable":"Catalog only");
            else if(native_uses_modeled_pcm(v)) label(740,y+12,1,FAINT,"Relay waves");
        }
        if(acid_pattern_length(&instrument_bank.programs[row]))
            stagefoot("A  Sound    X  Sound + pattern    L/R  Page    B  Back","Empty clip for pattern");
        else stagefoot("A  Load program     L/R  Page     B  Back","Original program order");
    }
    else if (ui.modal == ROLL)
        roll_draw(m);
    else if (ui.modal == TRACKER) {
        label(27,72,3,TEXT,"Tracker");
        pattern(m);
        stagefoot(ui.editing?"Left/right  Fine     Up/down  Coarse     A  Done":
                   handheld_model==RG_DS_PLUS?"A  Edit / add     X  Clear step     SELECT+Up  Step controls":
                   "A  Edit / add     X  Clear step     Y  Audition     MENU  Step controls",
                   tracker_next_voice()!=tracker_voice(ui.row)?"SELECT  Next chord note     L/R  Step     B  Back":"L/R  Step     B  Back");
    }
    else if(ui.modal==SAMPLE_TAKE || ui.modal==RESAMPLE_TAKE) {
        int resampling=ui.modal==RESAMPLE_TAKE;
        int frames=resampling?resample_frames():mic_take_frames();
        char source[64];
        label(29,74,3,TEXT,resampling?"Resample audio":"Sample microphone");
        if(resampling) label(30,165,2,LIME,resample_label(source,sizeof source,ui.capture_source));
        txt(30,200,3,TEXT,"%.1f s",frames/(float)SR);
        bar(31,322,952,frames/(60.f*SR),CORAL);
        if(resampling) label(31,393,1,MUTED,"START   Play / stop transport");
        else {
            label(31,393,1,MUTED,"Input");peak_readout(219,395,mic_peak());
            bar(31,452,952,meter_extent(mic_peak(),952)/952.f,LIME);
        }
        stagefoot("A  Save WAV and load     B  Discard",resampling?"60 s limit     Stereo / 48 kHz":"60 s limit     Mono / 48 kHz");
    }
    else if (ui.modal == PERFORM)
        perform_draw(m);
    else if (ui.modal == PATTERN_LENGTH) {
        label(28, 73, 3, TEXT, "Pattern length");
        txt(29, 161, 1, MUTED, "%s   /   Clip %02d", track_name(&song, ui.track), ui.scene + 1);
        txt(29, 211, 3, TEXT, "%d steps", ui.length_draft);
        const Clip *clip = &song.clip[ui.scene][ui.track];
        for (int i = 0; i < STEPS; i++) {
            int x = 94 + (i % 16) * 55, y = 295 + (i / 16) * 43;
            if (!(i % 16)) txt(29, y + 10, 0, MUTED, "%02d", i + 1);
            if (i < ui.length_draft) rect(x, y, 48, 33, CELL);
            else edge(x, y, 48, 33, LINE);
            if (clip->steps[i].note) rect(x + 8, y + 18, 32, 4, i < ui.length_draft ? LIME : FAINT);
            if (i + 1 == ui.length_draft) edge(x, y, 48, 33, CORAL);
        }
        stagefoot("A  Apply     X  Step controls     B  Back", "Left/right  One step     L/R  Common lengths");
    } else if (ui.modal == STEP_DETAIL) {
        label(28, 73, 3, TEXT, "Step controls");
        int t = ui.track, sc = ui.scene, r = ui.row;
        char note[64];
        int voice=tracker_voice(r);
        tracker_note_text(pattern_patch(&song,t,sc,r),step_pitch(r,voice),note,sizeof note);
        txt(31, 160, 1, MUTED, "%s   /   Clip %02d   /   Step %02d    %s", track_name(&song,t), sc+1, r+1, note);
        int first=bound(ui.step_field-6,0,step_field_count()-7);
        for(int i=first;i<first+7;i++) {
            int y=215+(i-first)*61;
            char val[32]; step_value(i,val,sizeof val);
            rect(28,y,965,52,i == ui.step_field ? CELL : PANEL);
            label(46,y+8,1,i == ui.step_field ? LIME : MUTED,step_controls[i]);
            label(565,y+8,1,TEXT,val);
        }
        stagefoot(handheld_model==RG_DS_PLUS?"L/R  Step     X  Pattern tools     SELECT+Up  Pattern length":"L/R  Step     X  Pattern tools     MENU  Pattern length", "A  Add / audition     Y  Copy     SELECT  Paste     B  Back");
    } else if (ui.modal == PATTERN_TOOLS) {
        label(28,73,3,TEXT,"Pattern tools");
        const Clip *clip = &song.clip[ui.scene][ui.track];
        txt(31,164,1,MUTED,"%s   /   Clip %02d   /   %d steps",track_name(&song,ui.track),ui.scene+1,clip->length);
        const char *names[] = {"Rotate steps", "Transpose notes", "Double pattern"};
        for (int i=0; i<3; i++) {
            int y = 246+i*94;
            rect(28,y,965,76,ui.tool_field == i ? CELL : PANEL);
            label(48,y+16,2,ui.tool_field == i ? LIME : MUTED,names[i]);
            if (i == ui.tool_field && i<2) txt(582,y+18,1,TEXT,"%+d %s",ui.tool_amount,i ? "semitones" : "steps");
            if (i==2) txt(582,y+18,1,TEXT,"%d steps",clip->length*2);
        }
        stagefoot("A  Apply     X  Pattern length     B  Back", "Up/down  Tool     Left/right  Amount     SELECT+X  Undo");
    } else if (ui.modal == DELETE_DRAFT || ui.modal == DELETE_PROJECT) {
        label(29,73,3,TEXT,"Delete permanently?");
        if(ui.modal==DELETE_DRAFT && nentries) {
            txt(31,211,2,TEXT,"%.*s",bound((int)strlen(entries[entry_index].name)-4,0,52),entries[entry_index].name);
            label(32,292,1,MUTED,"This file will be erased.");
        } else if(ui.modal==DELETE_PROJECT && ui.homepos>0 && ui.homepos<=project_count) {
            int slot=project_slots[ui.homepos-1];
            label_raw(31,209,2,TEXT,library_slots[slot]);
            txt(32,278,1,MUTED,"%d BPM   /   Project %02d",library_bpm[slot],slot+1);
            if(ui.loadedslot==slot && ui.dirty) label(32,348,1,MUTED,"This session has unsaved edits.");
        }
        stagefoot("A  Delete permanently     B  Cancel","");
    } else if (ui.modal == EXIT_APP) {
        label(29, 73, 3, TEXT, "Exit Relay?");
        if(!ui.library_only) txt(31, 209, 2, TEXT, "%s", song.name);
        label(32, 279, 1, MUTED, ui.dirty ? "This session has unsaved edits." : "Return to the device menu.");
        if (recording()) label(32, 347, 1, CORAL, "The master recording will be finalized.");
        stagefoot(ui.dirty ? "A  Save and exit     X  Discard and exit     B  Stay" : "A  Exit     B  Stay", "");
    } else if(ui.modal==REPLACE_SOUND || ui.modal==REMOVE_SOUND) {
        label(30,73,3,TEXT,ui.modal==REPLACE_SOUND?"Replace preset?":"Delete preset?");
        label(32,201,2,CORAL,ui.editname);
        label(32,267,1,MUTED,engines[engine_order[engine_selection()]]);
        stagefoot(ui.modal==REPLACE_SOUND?"A  Replace sound     B  Edit name":"A  Delete from User bank     B  Cancel","");
    } else if (ui.modal == DELETE_TEMPLATE) {
        label(30, 73, 3, TEXT, "Delete template?");
        txt(32, 210, 2, TEXT, "%.52s", entries[entry_index].name);
        stagefoot("A  Delete template     B  Cancel", "");
    } else {
        label(30, 73, 3, TEXT, ui.rename_kind == NAME_SOUND ? "Save preset as" : ui.rename_kind == NAME_TRACK ? "Track name" : ui.rename_kind == NAME_TEMPLATE ? "Template name" : "Project name");
        label(71, 196, 3, LIME, ui.editname);
        for (int i = 0; alphabet[i]; i++) {
            int x = 62 + i % 10 * 88, y = 286 + i / 10 * 67;
            rect(x, y, 78, 51, i == ui.namechar ? LIME : CELL);
            txt(x + 20, y + 7, 2, i == ui.namechar ? INK : TEXT, "%c", alphabet[i]);
        }
        stagefoot("A  Append     X  Erase     START  Save     B  Back",
                  "D-pad  Choose a character     Y  Clear name");
    }
}
