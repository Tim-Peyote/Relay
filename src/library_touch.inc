// The same controls supply labels, hit targets and actions on the lower display.
enum DockAction { DOCK_KEY, DOCK_SETTINGS, DOCK_PROJECT, DOCK_TEMPLATE, DOCK_FILE,
                  DOCK_PAGE, DOCK_LIBRARY, DOCK_PREF, DOCK_EXIT };
typedef struct {
    SDL_Rect rect;
    enum DockAction action;
    int index, option, selected;
    const char *name;
    char detail[40];
} DockControl;
enum { DOCK_CARDS=6, DOCK_CAPACITY=12 };
typedef struct { DockControl controls[DOCK_CAPACITY]; int count, first, total; const char *title; } Dock;

static int dock_page(void) {
    if(ui.modal==HOME && !ui.cue_library) return HOME;
    if(ui.modal==FILES && ui.browser_return==HOME && !ui.cue_library) return FILES;
    if(ui.modal==RENAME && ui.rename_kind==NAME_SAVE_EXIT) return RENAME;
    if(ui.modal==APP_SETTINGS || ui.modal==EXIT_APP || ui.modal==UPDATE_PROMPT) return ui.modal;
    return 0;
}
static DockControl *dock_add(Dock *d,SDL_Rect r,enum DockAction action,int index,const char *name) {
    DockControl *c=&d->controls[d->count++];
    *c=(DockControl){.rect=r,.action=action,.index=index,.name=name};
    return c;
}
static void library_dock(Dock *d,int h,int page) {
    int files=page==FILES;
    int setups=!files && (ui.homecat || !(project_count+has_drafts+has_deleted));
    int offset=files || setups ? 0 : 1;
    int cursor=files?entry_index:ui.homepos-offset;
    if(setups && !ui.homecat) cursor=0;
    int total=files?nentries:setups?NTEMPLATES:home_settings_index()-1;
    int first=bound(cursor,0,total?total-1:0)/DOCK_CARDS*DOCK_CARDS;
    d->title=files?(browse_kind==BROWSE_TEMPLATE?"My templates":browse_kind==BROWSE_DRAFT?"Live drafts":"Deleted projects"):
             setups?"New project":"Open project";
    d->first=first;d->total=total;
    if(!files) dock_add(d,(SDL_Rect){750,24,246,74},DOCK_SETTINGS,0,tr("Settings"));
    for(int i=first;i<first+DOCK_CARDS && i<total;i++) {
        int position=i+offset,cell=i-first;
        int height=(h-282)/3;
        SDL_Rect r={28+(cell%2)*490,133+(cell/2)*height,478,height-12};
        const char *name=files?entries[i].name:setups?tr(templates[i].name):
                         position<=project_count?library_slots[project_slots[i]]:tr(home_item(position));
        DockControl *card=dock_add(d,r,files?DOCK_FILE:setups?DOCK_TEMPLATE:DOCK_PROJECT,position,name);
        card->selected=files?i==entry_index:ui.homecat==setups && position==ui.homepos;
        if(!files && setups && i<NTEMPLATES && i!=SETUP_EMPTY)
            snprintf(card->detail,sizeof card->detail,"%d BPM",templates[i].bpm);
        else if(!files && !setups && position<=project_count)
            snprintf(card->detail,sizeof card->detail,tr("%d BPM  /  Clips: %d"),
                     library_bpm[project_slots[i-1]],library_patterns[project_slots[i-1]].clips);
        else if(!files && setups && i==SETUP_EMPTY)
            snprintf(card->detail,sizeof card->detail,"%s",tr("Blank session"));
    }
    SDL_Rect left={28,h-105,250,78},back={290,h-105,218,78};
    if(files) dock_add(d,left,DOCK_KEY,B,tr("Back"));
    else {
        if(setups) dock_add(d,left,DOCK_TEMPLATE,NTEMPLATES,tr("My templates"));
        else dock_add(d,left,DOCK_LIBRARY,1,tr("New project"));
        if(ui.homecat) dock_add(d,back,DOCK_LIBRARY,0,tr("Projects"));
        else dock_add(d,back,ui.library_only?DOCK_EXIT:DOCK_KEY,B,tr(ui.library_only?"Exit Relay":"Back"));
    }
    if(first>0) dock_add(d,(SDL_Rect){528,h-105,220,78},DOCK_PAGE,first-DOCK_CARDS,tr("Previous"));
    if(first+DOCK_CARDS<total) dock_add(d,(SDL_Rect){760,h-105,236,78},DOCK_PAGE,first+DOCK_CARDS,tr("Next"));
}
static void make_dock(Dock *d,int h,int page) {
    *d=(Dock){0};
    if(page==HOME || page==FILES) {library_dock(d,h,page);return;}
    if(page==APP_SETTINGS) {
        d->title="Settings";
        dock_add(d,(SDL_Rect){765,24,231,74},DOCK_KEY,B,tr("Back"));
        for(int key=0;key<PREF_COUNT;key++) {
            int n=key==PREF_THEME?3:key==PREF_CHECK?1:2;
            int y=125+key*(h-137)/4;
            for(int opt=0;opt<n;opt++) {
                int w=968/n;
                DockControl *c=dock_add(d,(SDL_Rect){28+opt*w,y+40,w-10,74},DOCK_PREF,key,tr(preference_option(key,opt)));
                c->option=opt;c->selected=key!=PREF_CHECK && opt==preference_current(key);
            }
        }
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
    if(page==APP_SETTINGS)
        for(int i=0;i<PREF_COUNT;i++) label(30,125+i*(h-137)/4,1,MUTED,preference_names[i]);
    if(page==HOME || page==FILES) {
        if(d.total>DOCK_CARDS) txt(560,51,1,MUTED,"%d / %d",1+d.first/DOCK_CARDS,(d.total+DOCK_CARDS-1)/DOCK_CARDS);
        if(!d.total) label(30,202,2,MUTED,page==FILES && browse_kind==BROWSE_TEMPLATE?"No saved templates":"No matching files");
    } else if(page!=APP_SETTINGS) {
        const char *detail=page==UPDATE_PROMPT?offered_version():page==RENAME?ui.editname:ui.library_only?"":song.name;
        label_raw(32,178,2,TEXT,detail);
    }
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
    case DOCK_KEY: input(c->index);break;
    case DOCK_EXIT: request_exit();break;
    case DOCK_SETTINGS: settings_open();break;
    case DOCK_PREF: preference_apply(c->index,c->option);break;
    case DOCK_LIBRARY: home_pick(c->index,0,0);break;
    case DOCK_PROJECT: case DOCK_TEMPLATE: home_pick(c->action==DOCK_TEMPLATE,c->index,1);break;
    case DOCK_FILE: stage_select_file(c->index,1);break;
    case DOCK_PAGE:
        if(page==FILES) stage_select_file(c->index,0);
        else {
            int templates_view=ui.homecat || !(project_count+has_drafts+has_deleted);
            home_pick(templates_view,c->index+!templates_view,0);
        }
        break;
    }
}
static int dock_touch(const SDL_TouchFingerEvent *f,int x,int y,int h,int page) {
    static SDL_FingerID owner;
    static SDL_TouchID device_id;
    static int held,source,origin_x,origin_y,category;
    static DockControl captured;
    Dock d;make_dock(&d,h,page);
    SDL_Point point={x,y};const DockControl *target=NULL;
    for(int i=0;i<d.count;i++) if(SDL_PointInRect(&point,&d.controls[i].rect)) {target=&d.controls[i];break;}
    if(f->type==SDL_FINGERDOWN) {
        if(held && (owner!=f->fingerId || device_id!=f->touchId)) {held=0;return 1;}
        owner=f->fingerId;device_id=f->touchId;source=page;category=ui.homecat;
        origin_x=x;origin_y=y;held=target!=NULL;
        if(held) captured=*target;
    } else if(held && owner==f->fingerId && device_id==f->touchId) {
        if(source!=page || category!=ui.homecat || abs(x-origin_x)>36 || abs(y-origin_y)>36) held=0;
        if(f->type==SDL_FINGERUP) {
            int fire=held && target && target->action==captured.action && target->index==captured.index && target->option==captured.option;
            held=0;
            if(fire) activate_dock(target,page);
        }
    }
    return 1;
}
