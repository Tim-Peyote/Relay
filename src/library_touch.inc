// The same controls supply labels, hit targets and actions on the lower display.
enum DockAction { DOCK_BANK, DOCK_KEY, DOCK_SETTINGS, DOCK_PROJECT, DOCK_DEMO, DOCK_TEMPLATE, DOCK_FILE,
                  DOCK_PAGE, DOCK_LIBRARY, DOCK_PREF, DOCK_EXIT, DOCK_TRACK, DOCK_RACK, DOCK_LENGTH, DOCK_SECTION, DOCK_CLIP,DOCK_DECKS,DOCK_RACK_PAGE,DOCK_STEP_FIELD,DOCK_CHAIN_POS,DOCK_CHAIN_EDIT };
typedef struct {
    SDL_Rect rect;
    enum DockAction action;
    int index, option, selected;
    const char *name;
    char detail[64],text[96];
} DockControl;
enum { DOCK_CARDS=6, DOCK_CAPACITY=70, CONTEXT_DOCK=100 };
typedef struct { DockControl controls[DOCK_CAPACITY]; int count, first, total; const char *title; } Dock;

static int dock_page(void) {
    if(touch_pattern_dialog()) return ui.modal;
    if(ui.modal==BANK_PROGRAMS) return BANK_PROGRAMS;
    if(ui.modal==HOME && !ui.cue_library) return HOME;
    if(ui.modal==FILES && ui.browser_return==HOME && !ui.cue_library) return FILES;
    if(ui.modal==RENAME && ui.rename_kind==NAME_SAVE_EXIT) return RENAME;
    if(ui.modal==UPDATE_TRANSFER || ui.modal==APP_SETTINGS || ui.modal==DELETE_DRAFT || ui.modal==DELETE_PROJECT || ui.modal==EXIT_APP || ui.modal==UPDATE_PROMPT) return ui.modal;
    return surface_page()==SURFACE_CONTEXT?CONTEXT_DOCK:0;
}
static DockControl *dock_add(Dock *d,SDL_Rect r,enum DockAction action,int index,const char *name) {
    DockControl *c=&d->controls[d->count++];
    *c=(DockControl){.rect=r,.action=action,.index=index,.name=name};
    return c;
}
static void library_dock(Dock *d,int h,int page) {
    int files=page==FILES;
    int category=files?HOME_PROJECTS:ui.homecat;
    int offset=files || category!=HOME_PROJECTS ? 0 : 1;
    int cursor=files?entry_index:ui.homepos-offset;
    int total=files?nentries:category==HOME_PROJECTS?home_settings_index()-1:home_count();
    int first=bound(cursor,0,total?total-1:0)/DOCK_CARDS*DOCK_CARDS;
    d->title=files?(browse_kind==BROWSE_TEMPLATE?"My templates":browse_kind==BROWSE_DRAFT?"Live drafts":"Projects"):
             category==HOME_NEW?"New project":category==HOME_DEMOS?"Demos":"Open project";
    d->first=first;d->total=total;
    if(!files) {
        dock_add(d,(SDL_Rect){750,24,246,74},DOCK_SETTINGS,0,tr("Settings"));
        if(category==HOME_PROJECTS && ui.homepos>0 && ui.homepos<=project_count)
            dock_add(d,(SDL_Rect){510,24,225,74},DOCK_KEY,X,tr("Delete"));
    }
    for(int i=first;i<first+DOCK_CARDS && i<total;i++) {
        int position=i+offset,cell=i-first;
        int height=(h-282)/3;
        SDL_Rect r={28+(cell%2)*490,133+(cell/2)*height,478,height-12};
        const char *name=files?entries[i].name:home_item(position);
        enum DockAction action=files?DOCK_FILE:category==HOME_DEMOS?DOCK_DEMO:category==HOME_NEW?DOCK_TEMPLATE:DOCK_PROJECT;
        int saved=!files && category==HOME_PROJECTS && position<=project_count;
        DockControl *card=dock_add(d,r,action,position,saved||files||category==HOME_DEMOS?name:tr(name));
        card->selected=files?i==entry_index:position==ui.homepos;
        if(!files && category==HOME_DEMOS) {
            DemoInfo demo=library_demo_info(i);
            if(demo.bpm) snprintf(card->detail,sizeof card->detail,"%s / %d BPM",demo.genre,demo.bpm);
            else snprintf(card->detail,sizeof card->detail,"%s",tr(demo.genre));
        }
        else if(saved) snprintf(card->detail,sizeof card->detail,tr("%d BPM  /  Clips: %d"),
                     library_bpm[project_slots[i]],library_patterns[project_slots[i]].clips);
        else if(!files && category==HOME_NEW && !i)
            snprintf(card->detail,sizeof card->detail,"%s",tr("Blank session"));
    }
    SDL_Rect left={28,h-105,250,78},back={290,h-105,218,78};
    if(files) {
        dock_add(d,left,DOCK_KEY,B,tr("Back"));
        if(browse_kind==BROWSE_DRAFT && total) {
            dock_add(d,(SDL_Rect){550,24,217,74},DOCK_KEY,A,tr("Open"));
            dock_add(d,(SDL_Rect){779,24,217,74},DOCK_KEY,X,tr("Delete"));
        }
    }
    else {
        if(category==HOME_PROJECTS) dock_add(d,left,DOCK_LIBRARY,HOME_NEW,tr("New project"));
        if(ui.homecat) dock_add(d,back,DOCK_LIBRARY,0,tr("Projects"));
        else dock_add(d,back,ui.library_only?DOCK_EXIT:DOCK_KEY,B,tr(ui.library_only?"Exit Relay":"Back"));
    }
    if(first>0) dock_add(d,(SDL_Rect){528,h-105,220,78},DOCK_PAGE,first-DOCK_CARDS,tr("Previous"));
    if(first+DOCK_CARDS<total) dock_add(d,(SDL_Rect){760,h-105,236,78},DOCK_PAGE,first+DOCK_CARDS,tr("Next"));
}
static DockControl *grid_button(Dock *d,int i,int columns,int y,int height,enum DockAction action,int index,const char *name) {
    int w=968/columns;
    return dock_add(d,(SDL_Rect){28+i%columns*w,y+i/columns*height,w-8,height-8},action,index,name);
}
static void context_dock(Dock *d,int h) {
    if(ui.modal==HOME) {
        d->title="Load deck B";
        grid_button(d,0,2,h-210,90,DOCK_KEY,UP,tr("Previous"));
        grid_button(d,1,2,h-210,90,DOCK_KEY,DOWN,tr("Next"));
        grid_button(d,2,2,h-210,90,DOCK_KEY,A,tr("Cue deck B"));
        grid_button(d,3,2,h-210,90,DOCK_KEY,B,tr("Back"));return;
    }
    if(ui.page==SESSION) {
        d->title="Scene tracks";
        for(int i=0;i<TRACKS;i++) {
            DockControl *c=grid_button(d,i,3,153,(h-305)/4,DOCK_TRACK,i,track_name(&song,i));
            int n=song.clip[ui.scene][i].length;
            if(n) snprintf(c->detail,sizeof c->detail,tr("%d steps"),n);
        }
        dock_add(d,(SDL_Rect){28,h-122,485,90},DOCK_KEY,A,tr("Launch scene"));
        dock_add(d,(SDL_Rect){526,h-122,470,90},DOCK_DECKS,0,tr("Two decks / transition"));return;
    }
    if(ui.page==INSTRUMENT && ui.instrument_open!=EDIT_ENGINE) {
        d->title=engines[engine_order[engine_selection()]];
        if(ui.instrument_open==PICK_PRESET) {
            grid_button(d,0,3,h-316,80,DOCK_KEY,LEFT,tr("Relay"))->selected=!ui.user_bank;
            grid_button(d,1,3,h-316,80,DOCK_KEY,RIGHT,tr("User"))->selected=ui.user_bank;
            if(has_native_library(engine_order[engine_selection()]))
                grid_button(d,2,3,h-316,80,DOCK_KEY,R,tr("Instrument banks"));
        }
        int y=h-234;
        grid_button(d,0,2,y,100,DOCK_KEY,UP,tr("Previous"));
        grid_button(d,1,2,y,100,DOCK_KEY,DOWN,tr("Next"));
        grid_button(d,2,2,y,100,DOCK_KEY,X,tr("Audition"));
        grid_button(d,3,2,y,100,DOCK_KEY,A,tr(ui.instrument_open==PICK_ENGINE?"Open instrument":ui.instrument_open==PICK_BANK?"Open":"Load"));return;
    }
    if(ui.page==PROCESS || ui.page==MASTER || ui.page==SENDS || ui.page==INSTRUMENT) {
        d->title=pages[ui.page];
        if(!ui.panel) {
            int rows=studio_rows(), selected=studio_selected_row(), top=rows>8?(selected/6)*6:0;
            if(rows>8) {
                grid_button(d,0,2,h-99,76,DOCK_RACK_PAGE,studio_row_slot(bound(top-1,0,rows-1)),tr("Previous"));
                grid_button(d,1,2,h-99,76,DOCK_RACK_PAGE,studio_row_slot(bound(top+6,0,rows-1)),tr("Next"));
            }
            for(int i=top;i<rows && i<top+(rows>8?6:8);i++) {
                DockControl *c=grid_button(d,i-top,2,165,(h-250)/4,DOCK_RACK,studio_row_slot(i),NULL);
                char row[96];snprintf(c->text,sizeof c->text,"%s",tr(studio_row(studio_row_slot(i),row,sizeof row)));
                c->name=c->text;c->selected=i==selected;
            }
        } else {
            grid_button(d,0,2,h-260,100,DOCK_KEY,UP,tr("Previous"));
            grid_button(d,1,2,h-260,100,DOCK_KEY,DOWN,tr("Next"));
            grid_button(d,2,2,h-260,100,DOCK_KEY,A,tr("Choose"));
            grid_button(d,3,2,h-260,100,DOCK_KEY,B,tr("Back"));
        }
        return;
    }
    if(ui.page==CHAIN) {
        d->title="Song chain";
        int start=ui.order/6*6,height=(h-330)/3;
        for(int i=start;i<song.order_length && i<start+6;i++) {
            DockControl *c=grid_button(d,i-start,2,130,height,DOCK_CHAIN_POS,i,NULL);
            int scene=song.order[i];
            snprintf(c->text,sizeof c->text,"%02d   S%02d   %s",i+1,scene+1,song.scene_name[scene]);
            snprintf(c->detail,sizeof c->detail,"%d %s",song.bars[i],tr("Bars"));
            c->name=c->text;c->selected=i==ui.order;
        }
        if(start) dock_add(d,(SDL_Rect){686,25,142,65},DOCK_CHAIN_POS,start-1,tr("Prev"));
        if(start+6<song.order_length) dock_add(d,(SDL_Rect){836,25,155,65},DOCK_CHAIN_POS,start+6,tr("Next"));
        const int fields[]={CHAIN_EARLIER,CHAIN_LATER,CHAIN_INSERT,CHAIN_BARS,CHAIN_BARS,CHAIN_DUPLICATE};
        const char *names[]={"Move earlier","Move later","Insert live scene","−1 bar","+1 bar","Duplicate position"};
        for(int i=0;i<6;i++) grid_button(d,i,3,h-185,82,DOCK_CHAIN_EDIT,fields[i],tr(names[i]))->option=i==3?LEFT:i==4?RIGHT:A;
        return;
    }
    d->title="Project";
    grid_button(d,0,2,h-230,99,DOCK_SECTION,SESSION,tr("Session"));
    grid_button(d,1,2,h-230,99,DOCK_SECTION,MIXER,tr("Mixer"));
    grid_button(d,2,2,h-230,99,DOCK_KEY,START,tr("Transport"));
    grid_button(d,3,2,h-230,99,DOCK_KEY,QUICK_LIVE,tr("Live FX"));
}
static void make_dock(Dock *d,int h,int page) {
    *d=(Dock){0};
    if(page==HOME || page==FILES) {library_dock(d,h,page);return;}
    if(page==CLIPMENU) {
        d->title="Pattern";
        int row_height=(h-220)/(CLIP_ACTIONS/2);
        for(int i=0;i<CLIP_ACTIONS;i++) {
            if(i==CLIP_RESET_MIX) continue;
            int cell=i-(i>CLIP_RESET_MIX);
            int top=124+(i<CLIP_QUICK_COUNT?0:16);
            DockControl *c=grid_button(d,cell,2,top,row_height,DOCK_CLIP,i,tr(clipactions[i]));
            c->selected=i==ui.clipaction;
            if(i==CLIP_MUTE || i==CLIP_SOLO) {
                int on=song.clip_state[ui.scene][ui.track]&(i==CLIP_MUTE?1:2);
                snprintf(c->text,sizeof c->text,"%s   %s",c->name,tr(on?"On":"Off"));
                c->name=c->text;
            }
        }
        dock_add(d,(SDL_Rect){28,h-73,242,58},DOCK_KEY,B,tr("Back"));
        DockControl *reset=dock_add(d,(SDL_Rect){524,h-73,472,58},DOCK_CLIP,CLIP_RESET_MIX,tr(clipactions[CLIP_RESET_MIX]));
        reset->selected=ui.clipaction==CLIP_RESET_MIX;
        return;
    }
    if(page==CONFIRM) {
        d->title=confirmations[ui.confirm];
        grid_button(d,0,2,h-190,100,DOCK_KEY,B,tr("Back"));
        grid_button(d,1,2,h-190,100,DOCK_KEY,A,tr(clipactions[ui.confirm==1?CLIP_PASTE:CLIP_CLEAR]));
        return;
    }
    if(page==BANK_PROGRAMS) {
        d->title=native_model_name(instrument_bank.programs[0].model);
        int start=instrument_bank_row/6*6;
        for(int i=0;i<6 && i+start<instrument_bank.count;i++) {
            BankProgram *v=&instrument_bank.programs[start+i];
            DockControl *c=grid_button(d,i,2,145,(h-270)/3,DOCK_BANK,start+i,v->name);
            snprintf(c->detail,sizeof c->detail,"%03d   %s",v->slot,native_playable(v)?"":"PCM unavailable");
            c->selected=instrument_bank_row==start+i;
        }
        dock_add(d,(SDL_Rect){28,h-105,240,78},DOCK_KEY,B,tr("Back"));
        if(start) dock_add(d,(SDL_Rect){518,h-105,230,78},DOCK_PAGE,start-6,tr("Previous"));
        if(start+6<instrument_bank.count) dock_add(d,(SDL_Rect){760,h-105,236,78},DOCK_PAGE,start+6,tr("Next"));
        return;
    }
    if(page==CONTEXT_DOCK) {context_dock(d,h);return;}
    if(page==STEP_DETAIL) {
        d->title="Step controls";
        int fields=step_field_count(), height=(h-345)/((fields+1)/2);
        for(int i=0;i<fields;i++) {
            DockControl *c=grid_button(d,i,2,130,height,DOCK_STEP_FIELD,i,tr(step_controls[i]));
            step_value(i,c->detail,sizeof c->detail);
            c->selected=i==ui.step_field;
        }
        grid_button(d,0,4,h-205,82,DOCK_KEY,L,tr("Previous"));
        grid_button(d,1,4,h-205,82,DOCK_KEY,R,tr("Next"));
        grid_button(d,2,4,h-205,82,DOCK_KEY,LEFT,"-");
        grid_button(d,3,4,h-205,82,DOCK_KEY,RIGHT,"+");
        grid_button(d,0,2,h-110,84,DOCK_KEY,B,tr("Back"));
        grid_button(d,1,2,h-110,84,DOCK_KEY,MENU,tr("Pattern length"));
        return;
    }
    if(page==PATTERN_LENGTH) {
        d->title="Pattern length / steps";
        int bank=(ui.length_draft-1)/64;
        for(int n=0;n<64;n++) {
            int value=bank*64+n+1;
            DockControl *c=grid_button(d,n,8,134,(h-276)/8,DOCK_LENGTH,value,NULL);
            snprintf(c->text,sizeof c->text,"%d",value);c->name=c->text;c->selected=value==ui.length_draft;
        }
        grid_button(d,0,4,h-110,84,DOCK_LENGTH,1,"1–64");
        grid_button(d,1,4,h-110,84,DOCK_LENGTH,65,"65–128");
        grid_button(d,2,4,h-110,84,DOCK_KEY,B,tr("Cancel"));
        grid_button(d,3,4,h-110,84,DOCK_KEY,A,tr("Apply"));return;
    }
    if(page==UPDATE_TRANSFER) {
        d->title="Updates";dock_add(d,(SDL_Rect){28,h-117,968,84},DOCK_KEY,B,
            tr(transfer.phase>=TRANSFER_READY?"Back":"Continue in background"));return;
    }
    if(page==APP_SETTINGS) {
        int key=ui.preference;
        d->title=key==PREF_THEME?"Theme preview":key==PREF_AUTO?"Automatic checks":preference_names[key];
        dock_add(d,(SDL_Rect){765,24,231,74},DOCK_KEY,B,tr("Back"));
        int n=key==PREF_LANGUAGE?LANGUAGE_COUNT:key==PREF_THEME?3:key==PREF_AUTO?2:1;
        int cols=key==PREF_LANGUAGE?2:n;
        for(int opt=0;opt<n;opt++) {
            DockControl *c=grid_button(d,opt,cols,key==PREF_LANGUAGE?176:h-254,key==PREF_LANGUAGE?(h-320)/4:99,
                DOCK_PREF,key,tr(preference_option(key,opt)));
            c->option=opt;c->selected=key!=PREF_CHECK && opt==preference_current(key);
        }
        if(key) grid_button(d,0,2,h-104,80,DOCK_KEY,UP,tr("Previous"));
        if(key+1<PREF_COUNT) grid_button(d,1,2,h-104,80,DOCK_KEY,DOWN,tr("Next"));
        return;
    }
    if(page==DELETE_DRAFT || page==DELETE_PROJECT) {
        d->title="Delete permanently?";
        dock_add(d,(SDL_Rect){32,h-326,472,119},DOCK_KEY,A,tr("Delete"))->selected=1;
        dock_add(d,(SDL_Rect){520,h-326,472,119},DOCK_KEY,B,tr("Cancel"));
        return;
    }
    d->title=page==UPDATE_PROMPT?"Update Relay?":"Exit Relay?";
    const char *yes=page==UPDATE_PROMPT?"Update":(page==RENAME || ui.dirty)?"Save and exit":"Exit Relay";
    dock_add(d,(SDL_Rect){32,h-326,472,119},DOCK_KEY,page==RENAME?START:A,tr(yes))->selected=1;
    dock_add(d,(SDL_Rect){520,h-326,472,119},DOCK_KEY,B,tr(page==UPDATE_PROMPT?"Later":"Back"));
    if(page==EXIT_APP && ui.dirty)
        dock_add(d,(SDL_Rect){32,h-187,472,119},DOCK_KEY,X,tr("Discard changes"));
}
static void draw_dock(int page,int h) {
    Dock d;make_dock(&d,h,page);
    label(28,32,3,TEXT,d.title);
    rect(28,109,968,2,LINE);
    if(page==APP_SETTINGS) {
        if(ui.preference==PREF_THEME) {
            label(30,145,1,MUTED,"Session");
            for(int t=0;t<6;t++) for(int row=0;row<3;row++) {
                int x=28+t*162,y=203+row*69,lit=(t+row)%3!=0;
                rect(x,y,153,59,lit?CELL:PANEL);
                if(lit) {rect(x,y,4,59,t==2?CORAL:LIME);txt(x+20,y+16,1,TEXT,"%02d",row+1);}
            }
        } else if(ui.preference==PREF_LANGUAGE) label(30,125,1,MUTED,"Choose");
        else {
            label(30,177,1,MUTED,"Installed version");label_raw(30,230,3,TEXT,"Relay " RELAY_BUILD);
            label_raw(32,345,1,LIME,"GitHub   /   Tim-Peyote / Relay");
            label(32,408,1,MUTED,ui.preference==PREF_AUTO?"Auto-check updates":"Projects stay on device");
        }
    }
    if(page==UPDATE_TRANSFER) {
        for(int i=0;i<5;i++) {
            int y=146+i*(h-311)/5;
            Color ink=transfer.phase==TRANSFER_ERROR?FAINT:i<transfer.phase?LIME:i==transfer.phase?CORAL:MUTED;
            rect(38,y+12,14,14,ink);label(80,y,2,ink,transfer_names[i]);
        }
    }
    if(page==CONTEXT_DOCK) {
        if(ui.page==SESSION && ui.modal==NONE) txt(796,54,1,CORAL,"%02d / %02d",ui.scene+1,SCENES);
        else if(ui.modal==HOME) label_fit(30,185,3,TEXT,home_item(ui.homepos),950);
        else if(ui.page==INSTRUMENT && ui.instrument_open==PICK_BANK) {
            int id=selected_patch(),ref=patch_preset(&song,id);
            const char *sound=song.user_sound[id][0]?song.user_sound[id]:ref>=0?preset_name(ref):native_patch_name(&song,id);
            label_fit(30,147,2,TEXT,sound,956);
        } else if(ui.page==INSTRUMENT && ui.instrument_open!=EDIT_ENGINE) {
            int ids[128],count=shown_presets(engine_order[engine_selection()],ids);
            int personal=ui.instrument_open==PICK_PRESET && ui.user_bank;
            int id=count?ids[bank_cursor(ids,count)]:-1;
            const CueTrace *trace=personal?user_trace():factory_trace(id);
            label_fit(30,147,2,TEXT,personal?user_name(ui.user_row):id>=0?preset_name(id):"",956);
            if(trace) for(int i=0;i<CUE_BINS;i++) {
                int amp=2+trace->peak[i]*(h-450)/650;
                rect(31+i*6,(h-20)/2-amp,4,2*amp,LIME);
            }
        } else if(ui.page==PROJECT || ui.panel>=2)
            label_fit(30,182,2,TEXT,song.name,950);
    }
    if(page==HOME || page==FILES) {
        if(d.total>DOCK_CARDS) txt(560,51,1,MUTED,"%d / %d",1+d.first/DOCK_CARDS,(d.total+DOCK_CARDS-1)/DOCK_CARDS);
        if(!d.total) label(30,202,2,MUTED,page==FILES && browse_kind==BROWSE_TEMPLATE?"No saved templates":"No matching files");
    } else if(page==DELETE_PROJECT && ui.homepos>0 && ui.homepos<=project_count) {
        label_raw(30,182,2,TEXT,library_slots[project_slots[ui.homepos-1]]);
    } else if(page==DELETE_DRAFT && nentries) {
        label_fit(30,182,2,TEXT,entries[entry_index].name,950);
    } else if(page==UPDATE_PROMPT || page==RENAME || page==EXIT_APP) {
        const char *detail=page==UPDATE_PROMPT?offered_version():page==RENAME?ui.editname:ui.library_only?"":song.name;
        label_raw(32,178,2,TEXT,detail);
    }
    if(page==CLIPMENU) rect(28,d.controls[CLIP_QUICK_COUNT-1].rect.y-14,968,2,LINE);
    for(int i=0;i<d.count;i++) {
        DockControl *c=&d.controls[i];SDL_Rect r=c->rect;
        box(r,c->selected?CELL:PANEL);
        if(c->selected) rect(r.x,r.y,5,r.h,CORAL);
        int face=r.w<330?1:2;
        int cy=r.y+(r.h-(c->detail[0]?65:37))/2;
        label_fit(r.x+18,cy,face,c->selected?CORAL:TEXT,c->name,r.w-36);
        if(c->detail[0]) label_raw(r.x+18,cy+46,0,MUTED,c->detail);
    }
}
static void activate_dock(const DockControl *c,int page) {
    switch(c->action) {
    case DOCK_DECKS: ui.modal=PERFORM;ui.fx_tab=1;ui.xy=0;break;
    case DOCK_CLIP: ui.clipaction=c->index;input(A);break;
    case DOCK_TRACK: ui.track=c->index;ui.scene_col=0;surface_show_notes(1);break;
    case DOCK_CHAIN_POS: ui.order=c->index;break;
    case DOCK_CHAIN_EDIT: ui.field=c->index;inspector_action(c->option);break;
    case DOCK_STEP_FIELD: ui.step_field=c->index;break;
    case DOCK_LENGTH: ui.length_draft=c->index;break;
    case DOCK_RACK_PAGE: ui.rack=c->index;break;
    case DOCK_RACK: ui.rack=c->index;input(A);break;
    case DOCK_SECTION: studio_shortcut(c->index);break;
    case DOCK_BANK: instrument_bank_row=c->index;input(A);break;
    case DOCK_KEY: input(c->index);break;
    case DOCK_EXIT: request_exit();break;
    case DOCK_SETTINGS: settings_open();break;
    case DOCK_PREF: preference_apply(c->index,c->option);break;
    case DOCK_LIBRARY: home_pick(c->index,0,0);break;
    case DOCK_DEMO: home_pick(HOME_DEMOS,c->index,1);break;
    case DOCK_PROJECT: case DOCK_TEMPLATE: home_pick(c->action==DOCK_TEMPLATE,c->index,1);break;
    case DOCK_FILE: stage_select_file(c->index,browse_kind!=BROWSE_DRAFT);break;
    case DOCK_PAGE:
        if(page==BANK_PROGRAMS) {instrument_bank_row=c->index;break;}
        if(page==FILES) stage_select_file(c->index,0);
        else {
            home_pick(ui.homecat,c->index+(ui.homecat==HOME_PROJECTS),0);
        }
        break;
    }
}
static int dock_touch(const SDL_TouchFingerEvent *f,int x,int y,int h,int page) {
    static SDL_FingerID owner;
    static SDL_TouchID device_id;
    static int held,source,origin_x,origin_y,category,screen,scene,track,pref,panel,deck,bank;
    static DockControl captured;
    Dock d;make_dock(&d,h,page);
    SDL_Point point={x,y};const DockControl *target=NULL;
    for(int i=0;i<d.count;i++) if(SDL_PointInRect(&point,&d.controls[i].rect)) {target=&d.controls[i];break;}
    if(f->type==SDL_FINGERDOWN) {
        if(held && (owner!=f->fingerId || device_id!=f->touchId)) {held=0;return 1;}
        owner=f->fingerId;device_id=f->touchId;source=page;category=ui.homecat;
        screen=ui.page;scene=ui.scene;track=ui.track;pref=ui.preference;panel=ui.panel;deck=deck_id();bank=ui.instrument_open;
        origin_x=x;origin_y=y;held=target!=NULL;
        if(held) captured=*target;
    } else if(held && owner==f->fingerId && device_id==f->touchId) {
        if(source!=page || category!=ui.homecat || screen!=ui.page || scene!=ui.scene || track!=ui.track ||
           pref!=ui.preference || panel!=ui.panel || deck!=deck_id() || bank!=ui.instrument_open || abs(x-origin_x)>36 || abs(y-origin_y)>36) held=0;
        if(f->type==SDL_FINGERUP) {
            int fire=held && target && target->action==captured.action && target->index==captured.index && target->option==captured.option;
            held=0;
            if(fire) activate_dock(target,page);
        }
    }
    return 1;
}
