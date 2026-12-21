static void box(SDL_Rect r,Color c) { rect(r.x,r.y,r.w,r.h,c); }
static void control_slider(SDL_Rect r,int value,int max,Color ink) {
    box(r,PANEL);
    int line=r.y+r.h/2;
    rect(r.x,line,r.w,4,LINE);
    int x=(r.w-8)*bound(value,0,max)/(max?max:1);
    rect(r.x,line,x+4,4,ink);rect(r.x+x,line-18,8,40,ink);
}
static void draw_touch_roll(const Meter *m,int h) {
    RollGrid g=roll_grid(h);SDL_Rect grid=g.grid;
    int t=ui.track,s=ui.scene;
    box((SDL_Rect){24,13,436,88},PANEL);
    label(32,18,2,TEXT,g.kit?"Drum grid":"Piano roll");
    txt(32,63,1,LIME,"T%02d / Clip %02d   %d steps",t+1,s+1,g.length);
    box(g.zoom,CELL);txt(g.zoom.x+16,31,2,TEXT,"%d per page",g.columns);
    box(g.live,CELL);label(g.live.x+18,31,2,LIME,"Live FX");
    const char *names[]={"< Steps","Steps >",g.kit?"Pads -":"Octave -",g.kit?"Pads +":"Octave +","Delete","Undo"};
    for(int i=0;i<6;i++) {box(g.commands[i],PANEL);label(g.commands[i].x+12,126,1,MUTED,names[i]);}
    for(int j=0;j<g.columns && g.first+j<g.length;j++)
        txt(grid.x+j*grid.w/g.columns+4,174,0,(g.first+j)%4?MUTED:TEXT,"%02d",g.first+j+1);
    for(int lane=0;lane<g.rows;lane++) {
        int note=roll_lane_note(&g,lane),y=grid.y+lane*grid.h/g.rows;
        int bh=grid.y+(lane+1)*grid.h/g.rows-y;char name[12];
        note_name(note,name);
        const char *label_text=g.single?engines[song.patch[selected_patch()].type]:
            g.kit?kit_row_name(g.model,g.base+g.rows-1-lane):name;
        static const int black_keys[12]={0,1,0,1,0,0,1,0,1,0,1,0};
        int black=!g.kit && black_keys[note%12],selected=note==ui.rollnote;
        rect(24,y,black?100:129,bh-2,selected?CORAL:black?TEXT:g.kit?CELL:PANEL);
        txt(32,y+(bh-27)/2,1,selected||black?INK:TEXT,"%.11s",label_text);
        for(int j=0;j<g.columns && j+g.first<g.length;j++) {
            int x=grid.x+j*grid.w/g.columns,bw=grid.x+(j+1)*grid.w/g.columns-x;
            rect(x,y,bw-2,bh-2,(j/4)%2?CELL:PANEL);
        }
        for(int step=0;step<g.length && step<g.first+g.columns;step++) {
            if(!roll_same_lanes(step)) continue;
            int voice=roll_voice(step,note);
            if(voice<0) continue;
            int len=g.kit?1:bound(song.lengths[s][t][step][voice],1,STEPS);
            int begin=step<g.first?g.first:step,end=bound(step+len,0,g.first+g.columns);
            if(end<=begin) continue;
            int x=grid.x+(begin-g.first)*grid.w/g.columns;
            int w=(end-g.first)*grid.w/g.columns-(begin-g.first)*grid.w/g.columns;
            rect(x+2,y+3,w-5,bh-8,step==ui.row && note==ui.rollnote?CORAL:LIME);
            rect(x+5,y+bh-11,(w-12)*roll_note_velocity(step,voice)/127,2,INK);
            if(!g.kit && step+len<=g.first+g.columns) rect(x+w-9,y+7,2,bh-16,INK);
        }
        int row,pitch;int dur=roll_gesture_length(&row,&pitch);
        if(dur && pitch==note && row+dur>g.first && row<g.first+g.columns) {
            int left=bound(row-g.first,0,g.columns),right=bound(row+dur-g.first,0,g.columns);
            edge(grid.x+left*grid.w/g.columns,y,(right-left)*grid.w/g.columns,bh,CORAL);
        }
    }
    int pos=m->position[t]-g.first;
    if(m->running && m->active[t]==s && pos>=0 && pos<g.columns)
        rect(grid.x+pos*grid.w/g.columns,grid.y,3,grid.h,CORAL);
    int voice=roll_voice(ui.row,ui.rollnote);char name[12];note_name(ui.rollnote,name);
    char caption[150];
    if(voice>=0 && ui.row<g.length)
        snprintf(caption,sizeof caption,tr("Step %02d   %s   Length %d   Velocity %d"),ui.row+1,name,
                 bound(song.lengths[s][t][ui.row][voice],1,STEPS),roll_display_velocity(ui.row,voice));
    else snprintf(caption,sizeof caption,"%s",tr(g.kit?"Tap to toggle a hit. Hold to select.":"Tap to toggle. Hold to select. Drag to move or resize."));
    label_fit(28,h-140,0,MUTED,caption,g.details.x-40);
    box(g.details,CELL);label_fit(g.details.x+9,g.details.y+13,1,TEXT,tr("Step controls"),g.details.w-16);
    box(g.tracker,CELL);label_fit(g.tracker.x+9,g.tracker.y+13,1,TEXT,tr(ui.modal==TRACKER?"Back":"Tracker"),g.tracker.w-16);
    label(28,h-77,1,MUTED,"Velocity");
    control_slider(g.velocity,voice>=0?roll_display_velocity(ui.row,voice):0,127,voice>=0?CORAL:LINE);
}
#include "library_touch.inc"
static void surface_line(const SDL_Point *points,int count,Color ink) {
    SDL_Color c=color(ink);SDL_SetRenderDrawColor(ren,c.r,c.g,c.b,255);
    SDL_RenderDrawLines(ren,points,count);
}
static void effect_graph(const SurfaceLayout *l,int page) {
    SurfaceFx fx=surface_fx();
    int drive=page==SURFACE_DRIVE;
    SDL_Rect g=l->graph;
    label(30,18,0,MUTED,ui.page==SENDS?"Return":ui.page==MASTER?"Master":track_name(&song,ui.track));
    label(30,58,3,TEXT,drive?device_label(DRIVE,-1):"Curve shaper");
    box(g,PANEL);
    for(int i=1;i<8;i++) rect(g.x+i*g.w/8,g.y,1,g.h,LINE);
    for(int i=1;i<4;i++) rect(g.x,g.y+i*g.h/4,g.w,1,LINE);
    if(drive) {
        const char *models[]={"Soft clip","Diode pair","Valve preamp"};
        int model=*fx.model,amount=fx.device->amount,bias=*fx.bias,wet=fx.device->mix;
        txt(590,68,1,MUTED,"%s   %d%%",tr(models[model]),amount);
        SDL_Point path[161];
        for(int i=0;i<161;i++) {
            float x=i/80.f-1.f;
            float y=drive_transfer(x,amount,bias,model);
            if(ui.page!=SENDS) y=x+(y-x)*wet*.01f;
            path[i]=(SDL_Point){g.x+i*(g.w-1)/160,g.y+bound((int)((1-y)*.5f*(g.h-1)),0,g.h-1)};
        }
        surface_line(path,161,LIME);
        int x=g.x+amount*(g.w-1)/100,y=g.y+(100-bias)*(g.h-1)/100;
        rect(x-10,y-2,21,5,CORAL);rect(x-2,y-10,5,21,CORAL);
        txt(g.x,115,1,MUTED,"X  %s  %d%%     Y  %s  %d%%",tr("Drive"),amount,tr("Bias"),bias);
        label(l->slider.x,l->slider.y-36,1,TEXT,ui.page==SENDS?"Return level":"Dry / wet");
        control_slider(l->slider,wet,100,CORAL);
    } else {
        const CreativeFx *f=fx.curve;
        SDL_Point pts[9];
        for(int i=0;i<9;i++) {
            int v=f->points[i==8?(f->trigger?7:0):i];
            pts[i]=(SDL_Point){g.x+i*(g.w-1)/8,g.y+(100-v)*(g.h-1)/100};
        }
        surface_line(pts,9,LIME);
        for(int i=0;i<8;i++) rect(pts[i].x-8,pts[i].y-8,17,17,i==ui.curve_point?CORAL:TEXT);
        txt(635,69,1,MUTED,"%s %d / 8",tr("Curve point"),ui.curve_point+1);
        txt(g.x,115,1,MUTED,"%s    %d%%",tr("Point height"),f->points[ui.curve_point]);
        label(l->slider.x,l->slider.y-36,1,TEXT,"Depth");control_slider(l->slider,f->depth,100,CORAL);
    }
}
static void draw_surface(const Meter *m,int h,int page) {
    SurfaceLayout l=surface_layout(h);
    rect(0,0,1024,h,BG);
    if((companion_active() || touch_pattern_dialog()) && dock_page()) {draw_dock(dock_page(),h);return;}
    if(ui.modal==NONE && ui.page==INSTRUMENT && ui.instrument_open==EDIT_ENGINE &&
       (page==SURFACE_PARAMETER || page==SURFACE_ENVELOPE || page==SURFACE_DX_ENV)) {
        box(l.mode,CELL);label(l.mode.x+24,l.mode.y+18,2,LIME,"Banks");
    }
    if(page==SURFACE_CURVE || page==SURFACE_DRIVE) {effect_graph(&l,page);return;}
    if(page==SURFACE_CAPTURE) {
        label(38,80,3,TEXT,"Recording");
        for(int i=0;i<2;i++) {
            SDL_Rect r=l.take[i];box(r,i?PANEL:LIME);
            label_fit(r.x+24,r.y+59,2,i?TEXT:INK,tr(i?"Discard":"Save and load"),r.w-48);
        }
        return;
    }
    if(page==SURFACE_GRAIN) {
        int id=selected_patch();Patch *p=&song.patch[id];
        label_fit(32,16,2,TEXT,sample_title(p->sample),690);
        char src[80];
        txt(32,65,0,MUTED,"%s  /  %d - %d%%    %s  /  %s",p->sample[0]?"WAV":"--",p->sample_start,
            song.sample_opts[id].end,tr("Record from"),tr(resample_label(src,sizeof src,ui.capture_source)));
        box(l.mode,CELL);label(l.mode.x+24,l.mode.y+18,2,LIME,"Banks");
        grain_waveform(m,id,l.grain_wave);
        int v[]={p->tone,song.sound[id].lfo_rate,p->shape};
        const char *names[]={"Grain size","Scan speed","Grain scatter"};
        for(int i=0;i<3;i++) {
            SDL_Rect r=l.grain_sliders[i];
            label_fit(33,r.y+4,1,TEXT,tr(names[i]),246);
            if(!i) txt(33,r.y+35,0,MUTED,"%.1f ms",1000.f*(480+78*v[i])/SR);
            else txt(33,r.y+35,0,MUTED,"%d%%",v[i]*(i==1?2:1));
            control_slider(r,v[i],100,i==1?LIME:CORAL);
        }
        const char *buttons[]={"WAV","Mic","Resample","Freeze","Play"};
        for(int i=0;i<5;i++) {
            int on=i==3 && song.articulation[id].grain_freeze;
            SDL_Rect r=l.grain_buttons[i];box(r,on?CORAL:PANEL);
            label_fit(r.x+16,r.y+27,1,on?INK:TEXT,tr(buttons[i]),r.w-25);
        }
        return;
    }
    if(page==SURFACE_MIXER){
        label_fit(28,28,2,TEXT,track_name(&song,ui.track),415);
        for(int i=0;i<3;i++) {
            SDL_Rect r=l.banks[i];int on=ui.mix_bank==i;
            box(r,on?CELL:PANEL);
            if(on) rect(r.x,r.y+r.h-4,r.w,4,LIME);
            txt(r.x+43,r.y+20,2,on?LIME:MUTED,"%c - %c",'A'+4*i,'D'+4*i);
        }
        for(int i=0;i<6;i++){
            int b=4*ui.mix_bank+i-2;
            SDL_Rect strip=l.strips[i];int v=i==0?song.track[ui.track].level:i==1?song.track[ui.track].pan:*send_amount(ui.track,b);
            int enabled=i<2 || song.returns[b].type;
            if(i<2) label_fit(30,strip.y+8,2,TEXT,tr(mix_parameter(i)),250);
            else {
                txt(30,strip.y+8,1,enabled?LIME:FAINT,"%c",'A'+b);
                label_fit(64,strip.y+8,1,enabled?TEXT:FAINT,tr(device_label(song.returns[b].type,b)),218);
            }
            if(!enabled) {rect(strip.x,strip.y+strip.h/2,strip.w,2,LINE);continue;}
            if(i==1) txt(30,strip.y+43,0,MUTED,"%+d",(v-50)*2);else txt(30,strip.y+43,0,MUTED,"%d%%",v);
            control_slider(strip,v,100,i<2?CORAL:LIME);
        }
        box(l.mute,song.track[ui.track].mute?CORAL:PANEL);box(l.solo,song.track[ui.track].solo?LIME:PANEL);
        label(l.mute.x+20,l.mute.y+20,2,song.track[ui.track].mute?INK:TEXT,"Mute");
        label(l.solo.x+20,l.solo.y+20,2,song.track[ui.track].solo?INK:TEXT,"Solo");
        box(l.reset_mix,PANEL);
        label(l.reset_mix.x+12,l.reset_mix.y+24,1,TEXT,"Reset all M/S");
        box(l.all_sends,PANEL);
        label(l.all_sends.x+20,l.all_sends.y+20,2,TEXT,"Track sends");
        return;
    }
    if(page==SURFACE_ENVELOPE || page==SURFACE_DX_ENV){
        Patch *p=&song.patch[selected_patch()];SDL_Point pts[5];
        uint8_t *eg=page==SURFACE_DX_ENV?surface_dx_envelope():NULL;
        if(eg) dx_points(l.envelope,eg,pts);else envelope_points(l.envelope,p,pts);
        label(28,22,3,TEXT,"Envelope");
        if(eg) txt(28,86,1,MUTED,"%s  /  %s",track_name(&song,ui.track),
            eg==song.sound[selected_patch()].dx+126?tr("Pitch"):tr("Operator"));
        else label_raw(28,86,1,MUTED,track_name(&song,ui.track));
        box(l.prev,PANEL);box(l.next,PANEL);label(l.prev.x+14,l.prev.y+16,1,TEXT,"Prev");label(l.next.x+14,l.next.y+16,1,TEXT,"Next");
        box(l.envelope,PANEL);
        for(int i=1;i<4;i++) rect(l.envelope.x+i*l.envelope.w/4,l.envelope.y,1,l.envelope.h,LINE);
        surface_line(pts,5,LIME);
        for(int i=1;i<5;i++)if(eg || i!=3)rect(pts[i].x-10,pts[i].y-10,20,20,CORAL);
        if(eg) for(int i=0;i<4;i++) txt(45+i*237,h-77,1,TEXT,"R%d %02d   L%d %02d",i+1,eg[i],i+1,eg[4+i]);
        else txt(45,h-77,2,TEXT,"A %d     D %d     S %d     R %d",p->attack,p->decay,p->sustain,p->release);
        return;
    }
    if(page==SURFACE_ROLL) {draw_touch_roll(m,h);return;}
    if(page==SURFACE_IDLE) {
        label(28,32,3,TEXT,"Relay");
        label(28,132,2,MUTED,ui.library_only?"Open a project":"Controls follow the active project");
        return;
    }
    if(page==SURFACE_EQ || page==SURFACE_PARAMETER) {
        char section[80];
        if(page!=SURFACE_EQ)
            txt(30,18,1,MUTED,"%s  /  %s",ui.page==MASTER?"Master":track_name(&song,ui.track),studio_row(ui.rack,section,sizeof section));
        if(page==SURFACE_EQ) {
            SurfaceEq eq=surface_eq();Band *bands=song.rack[eq.channel][eq.slot].eq;Band b=bands[eq.band];
            txt(30,18,1,MUTED,"%s  /  Insert %02d",eq.channel==TRACKS?"Master":track_name(&song,eq.channel),eq.slot+1);
            if(companion_active()) {
                box(l.mode,CELL);label(l.mode.x+24,l.mode.y+18,2,LIME,surface_is_pinned()?"Unpin EQ":"Pin EQ");
            }
            label(30,70,3,TEXT,"Parametric EQ");
            txt(568,85,1,CORAL,"B%d   %.0f Hz   %+d dB   Q %.2f",eq.band+1,30*pow(600,b.freq*.01),b.gain-18,.35+.0565*b.q);
            SDL_Rect g=l.graph;box(g,PANEL);
            for(int i=1;i<6;i++) rect(g.x+i*g.w/6,g.y,1,g.h,LINE);
            rect(g.x,g.y+g.h/2,g.w,2,MUTED);
            const int *trace=eq_trace(bands);
            SDL_Point points[267];
            for(int i=0;i<267;i++)
                points[i]=(SDL_Point){g.x+i*(g.w-1)/266,g.y+(54-bound(trace[i],-54,54))*(g.h-1)/108};
            SDL_Color curve=color(LIME);SDL_SetRenderDrawColor(ren,curve.r,curve.g,curve.b,255);
            SDL_RenderDrawLines(ren,points,267);
            for(int i=0;i<4;i++) {
                int x=g.x+(g.w-1)*bands[i].freq/100,y=g.y+(g.h-1)*(36-bands[i].gain)/36;
                rect(x-12,y-12,24,24,i==eq.band?CORAL:LIME);
                txt(x-5,y-12,0,INK,"%d",i+1);
            }
            label(50,l.slider.y-32,1,MUTED,"Q");control_slider(l.slider,b.q,100,CORAL);
        } else {
            Knob k[64];int n=studio_knobs(k);
            if(!n) {label(30,100,2,TEXT,"Choose a device");return;}
            int i=bound(ui.param,0,n-1);char value[160];knob_text(k[i],value,sizeof value);
            label(30,72,3,TEXT,k[i].label);
            box(l.prev,PANEL);box(l.next,PANEL);
            label(l.prev.x+28,l.prev.y+25,1,TEXT,"Prev");label(l.next.x+28,l.next.y+25,1,TEXT,"Next");
            txt(449,l.prev.y+25,1,MUTED,"%d / %d",i+1,n);
            txt(48,306,3,CORAL,"%.28s",value);
            if(ui.page==INSTRUMENT && instrument_section()==2){
                int id=selected_patch(),engine=song.patch[id].type;
                if(engine==CHIP || ladder_model(engine)) oscillator_strip(&song,id,405,ui.osc);
                else if(engine==DX) dx_panel(song.sound[id].dx[134],405,ui.op);
                else if(modern_engine(engine)) layer_panel(&song,id,405);
            } else if(ui.page==INSTRUMENT && instrument_section()==5 && k[i].value) {
                VoiceMod *mod=&song.modulation[selected_patch()];
                if(k[i].value==&mod->shape || k[i].value==&mod->rate || k[i].value==&mod->cutoff || k[i].value==&mod->amplitude) {
                    SDL_Point path[193];SDL_Rect box_area={48,402,928,130};box(box_area,PANEL);
                    for(int j=0;j<193;j++) {
                        float phase=(j%96)/96.f;
                        float wave=mod->shape==0?sinf(phase*6.283185f):mod->shape==1?1-2*fabsf(2*phase-1):mod->shape==2?2*phase-1:phase<.5f?1.f:-1.f;
                        path[j]=(SDL_Point){48+j*927/192,466-(int)(50*wave)};
                    }
                    surface_line(path,193,LIME);
                    txt(48,543,1,MUTED,"LFO   %.2f Hz",.05f+.001995f*mod->rate*mod->rate);
                }
            }
            int raw,low,high;
            if(k[i].format==K_REMOVE_EFFECT) {
                box(l.slider,CELL);
                label(l.slider.x+24,l.slider.y+16,2,CORAL,"Remove effect");
            } else if(studio_slider(&raw,&low,&high,0,0)) control_slider(l.slider,raw-low,high-low,CORAL);
            else if(surface_parameter_action(k[i])==A) {
                box(l.slider,CELL);label(l.slider.x+24,l.slider.y+16,2,TEXT,"Open");
            } else {
                int w=l.slider.w/2;
                box((SDL_Rect){l.slider.x,l.slider.y,w-4,l.slider.h},CELL);
                box((SDL_Rect){l.slider.x+w+4,l.slider.y,w-4,l.slider.h},CELL);
                label_raw(l.slider.x+w/2,l.slider.y+12,2,TEXT,"−");
                label_raw(l.slider.x+3*w/2,l.slider.y+12,2,TEXT,"+");
            }
        }
        if(!joined_panels && ren!=lower_renderer) {
            Knob fields[64];int n=studio_knobs(fields);
            if(ui.param>=0 && ui.param<n) txt(48,h-46,1,MUTED,"%s   /   D-pad  Adjust     B  Rack",fields[ui.param].label);
        }
        return;
    }
    label(26,18,3,TEXT,"Performance");
    if(companion_active() && (ui.modal==ROLL || ui.modal==TRACKER || (ui.modal==NONE && ui.page==SESSION && !ui.scene_col))) {
        box((SDL_Rect){481,17,217,66},CELL);label(501,31,2,TEXT,"Notes");
    } else txt(389,41,1,MUTED,"%.0f BPM   %s",m->bpm,m->running?"PLAY":"STOP");
    box(l.mode,CELL);label(l.mode.x+24,l.mode.y+18,2,LIME,ui.punch?"Punch":"Toggle");
    static const char *const keys[]={"UP","RIGHT","DOWN","LEFT","X","Y"};
    for(int i=0;i<6;i++) {
        SDL_Rect r=l.pads[i];int active=master_mode==i && (master_x!=50 || master_y);
        box(r,active?CELL:PANEL);rect(r.x,r.y,r.w,4,active?CORAL:LINE);
        label(r.x+14,r.y+10,1,active?CORAL:MUTED,keys[i]);
        label(r.x+14,r.y+47,2,TEXT,master_modes[i]);
        if(r.h>110) {
            char v[32];perf_setting(i,active?master_x:song.pad_x[i],v,sizeof v);
            label(r.x+14,r.y+98,1,active?CORAL:MUTED,v);
        }
    }
    SDL_Rect xy=l.xy;box(xy,PANEL);
    for(int i=1;i<4;i++) {
        rect(xy.x+i*(xy.w-1)/4,xy.y+42,1,xy.h-42,LINE);
        rect(xy.x,xy.y+42+i*(xy.h-42)/4,xy.w,1,LINE);
    }
    int x=xy.x+(xy.w-1)*master_x/100,y=xy.y+(xy.h-1)*(100-master_y)/100;
    rect(x,xy.y,1,xy.h,LINE);rect(xy.x,y,xy.w,1,LINE);
    rect(bound(x-5,xy.x,xy.x+xy.w-10),bound(y-5,xy.y,xy.y+xy.h-10),10,10,CORAL);
    char value[32];perf_setting(master_mode,master_x,value,sizeof value);
    txt(xy.x+14,xy.y+10,1,TEXT,"%s   %s   Depth %d%%",master_modes[master_mode],value,master_y);
    control_slider(l.fader,deck_fader_target(),100,deck_state()?LIME:LINE);
    txt(38,l.fader.y+2,0,MUTED,deck_state()?"DECK A / B   %d%%":"DECK B   Load a project in Transition",deck_percent());
    label(28,h-48,1,MUTED,(joined_panels || ren==lower_renderer)?"Touch pads / X-Y     Drag the fader from its handle":"A  X-Y     SELECT  Punch / Toggle     L/R  Decks");
}
void draw_touch_window(const Meter *m) {
    if(joined_panels) {
        panel_viewport(1);draw_surface(m,768,surface_page());flush();
        panel_viewport(-1);SDL_RenderPresent(ren);return;
    }
    if(!lower_renderer) return;
    SDL_Renderer *main_renderer=ren;SDL_Texture *main_atlas=atlas;
    ren=lower_renderer;atlas=lower_atlas;
    draw_surface(m,live_height(touch_window),surface_page());
    flush();SDL_RenderPresent(ren);
    ren=main_renderer;atlas=main_atlas;
}
int handle_surface_event(const SDL_TouchFingerEvent *f) {
    SDL_Window *w=touch_window?touch_window:primary_window;
    if(!surface_available()) return 0;
    if(f->touchId==SDL_MOUSE_TOUCHID) return 0;
    int sole_lower=touch_window && SDL_GetNumTouchDevices()==1 && f->touchId==SDL_GetTouchDevice(0);
    if(!sole_lower && f->windowID!=(w?SDL_GetWindowID(w):0) && (f->windowID || touch_window)) return 0;
    int h=live_height(w);
    float x=f->x,y=f->y;
    if(joined_panels) {
        float *axis=joined_panels==1?&y:&x;
        if(*axis<.5f && f->type==SDL_FINGERDOWN) return 0;
        *axis=fmaxf(0.f,*axis*2.f-1.f);
    }
    if((companion_active() || touch_pattern_dialog()) && dock_page()) return dock_touch(f,(int)lroundf(x*1023),(int)lroundf(y*(h-1)),h,dock_page());
    SurfaceLayout layout=surface_layout(h);
    if(!companion_active() && ui.modal==PERFORM && (ui.fx_tab || ui.xy)) {
        layout=(SurfaceLayout){0};h=768;
        if(ui.fx_tab) layout.fader=(SDL_Rect){35,463,947,86};
        else layout.xy=(SDL_Rect){68,266,801,301};
    }
    if(surface_page()==SURFACE_ROLL)
        return roll_touch_event(f,(int)lroundf(x*1023),(int)lroundf(y*(h-1)),h);
    return surface_touch(f->type,f->touchId,f->fingerId,(int)lroundf(x*1023),
                         (int)lroundf(y*(h-1)),&layout,surface_page());
}

static int capture_layout(SDL_Surface *surface,const char *name) {
    const char *dir=getenv("RELAY_CAPTURE_LAYOUTS");
    if(!dir || !*dir) return 1;
    char path[512];
    return snprintf(path,sizeof path,"%s/%s.bmp",dir,name)<(int)sizeof path && SDL_SaveBMP(surface,path)==0;
}
/* Exercise the normal two renderer paths in memory on firmware without SDL's dummy video driver. */
static int layout_mismatch(int line){fprintf(stderr,"Layout mismatch at surface_draw.inc:%d\n",line);return 0;}
/* Use the actual lower-panel geometry and finger dispatch for the clipboard.
   The divider is intentionally outside every action's hit target. */
static int tap_clip_control(int page,enum DockAction action,int index) {
    Dock d;make_dock(&d,768,page);
    for(int i=0;i<d.count;i++) {
        DockControl *c=&d.controls[i];
        if(c->action!=action || c->index!=index) continue;
        SDL_TouchFingerEvent e={.type=SDL_FINGERDOWN,.touchId=7,.fingerId=28,
            .x=(c->rect.x+c->rect.w*.5f)/1023.f,.y=.5f+.5f*(c->rect.y+c->rect.h*.5f)/767.f};
        if(!handle_surface_event(&e)) return 0;
        e.type=SDL_FINGERUP;
        return handle_surface_event(&e);
    }
    return 0;
}
static int clip_touch_check(const Meter *meter,SDL_Surface *top) {
    studio_shortcut(SESSION);ui.modal=NONE;ui.library_only=0;ui.track=0;ui.scene=0;ui.scene_col=0;
    Clip *src=&song.clip[0][0],*dst=&song.clip[1][0];
    src->length=19;src->steps[3]=(Step){67,98,80,100,1,0};dst->length=0;
    input(Y);
    draw(meter);draw_touch_window(meter);
    if(ui.modal!=CLIPMENU || !capture_layout(top,"dual-pattern-actions")) return 0;
    if(!tap_clip_control(CLIPMENU,DOCK_CLIP,CLIP_COPY) || ui.modal!=NONE) return 0;
    ui.scene=1;input(Y);
    if(!tap_clip_control(CLIPMENU,DOCK_CLIP,CLIP_PASTE) || memcmp(src,dst,sizeof *src)) return 0;
    input(Y);
    if(!tap_clip_control(CLIPMENU,DOCK_CLIP,CLIP_CLEAR) || ui.modal!=CONFIRM || dst->length!=19) return 0;
    if(!tap_clip_control(CONFIRM,DOCK_KEY,B) || dst->length!=19) return 0;
    input(Y);
    if(!tap_clip_control(CLIPMENU,DOCK_CLIP,CLIP_CLEAR) || !tap_clip_control(CONFIRM,DOCK_KEY,A)) return 0;
    return ui.modal==NONE && !dst->length && src->length==19;
}
static int companion_effect_check(const Meter *meter,SDL_Surface *top,const SurfaceLayout *l) {
    const int pages[]={PROCESS,SENDS,MASTER};
    for(int i=0;i<3;i++) {
        studio_shortcut(pages[i]);ui.rack=ui.panel=0;
        SurfaceFx fx=surface_fx();
        fx.device->type=DRIVE;
        if(surface_page()!=SURFACE_DRIVE || dock_page()) return 0;
        if(!surface_touch(SDL_FINGERDOWN,7,40,l->graph.x+l->graph.w/2,l->graph.y+1,l,surface_page()) ||
           fx.device->amount!=50 || *fx.bias!=100) return 0;
        if(!surface_touch(SDL_FINGERUP,7,40,0,0,l,surface_page())) return 0;
        if(!surface_touch(SDL_FINGERDOWN,7,41,l->slider.x+l->slider.w-1,l->slider.y+12,l,surface_page()) || fx.device->mix!=100) return 0;
        surface_cancel();
        if(i==0) {draw(meter);draw_touch_window(meter);if(!capture_layout(top,"dual-drive")) return 0;}
        fx.device->type=SHAPER_DEVICE;
        if(surface_page()!=SURFACE_CURVE || dock_page()) return 0;
        int x=l->graph.x+l->graph.w*5/8;
        if(!surface_touch(SDL_FINGERDOWN,7,42,x,l->graph.y,l,surface_page()) || ui.curve_point!=5 ||
           !surface_touch(SDL_FINGERMOTION,7,42,x,l->graph.y+l->graph.h-1,l,surface_page()) || fx.curve->points[5]!=0) return 0;
        ui.rack=1;surface_validate();
        if(surface_touch(SDL_FINGERMOTION,7,42,x,l->graph.y,l,surface_page())) return 0;
    }
    studio_shortcut(CHAIN);ui.order=0;ui.scene=2;
    int length=song.order_length;
    if(!tap_clip_control(CONTEXT_DOCK,DOCK_CHAIN_EDIT,CHAIN_INSERT) || song.order_length!=length+1 || song.order[1]!=2) return 0;
    if(!tap_clip_control(CONTEXT_DOCK,DOCK_CHAIN_EDIT,CHAIN_EARLIER) || ui.order || song.order[0]!=2) return 0;
    return 1;
}
int surface_render_check(int width,int height,int dual) {
    SDL_Surface *top=SDL_CreateRGBSurfaceWithFormat(0,dual==3?width*2:width,dual==2?height*2:height,32,SDL_PIXELFORMAT_ARGB8888);
    SDL_Surface *bottom=dual==1?SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888):NULL;
    int ok=0;
    if(!top || (dual==1 && !bottom)) goto done;
    ren=SDL_CreateSoftwareRenderer(top);
    if(!ren || !load_atlas()) goto done;
    if(dual>=2) { joined_panels=dual-1;SDL_RenderSetLogicalSize(ren,dual==3?2048:1024,dual==2?1536:768); }
    if(dual==1) {
        SDL_Renderer *main_renderer=ren;SDL_Texture *main_atlas=atlas;
        ren=SDL_CreateSoftwareRenderer(bottom);atlas=NULL;
        int loaded=ren && load_atlas();
        lower_renderer=ren; lower_atlas=atlas;ren=main_renderer;atlas=main_atlas;
        if(!loaded) goto done;
    }
    Meter meter={.bpm=128};
    ui.modal=PERFORM;ui.fx_tab=ui.xy=0;
    draw(&meter);draw_touch_window(&meter);
    int h=width==height?1024:768;
    SurfaceLayout l=surface_layout(h);
    SDL_TouchFingerEvent finger={.type=SDL_FINGERDOWN,.touchId=7,.fingerId=9,
        .x=(l.pads[3].x+30)/1023.f,.y=(l.pads[3].y+30)/(h-1.f)};
    if(dual>=2) {
        if(handle_surface_event(&finger)) goto done;
        if(dual==2) finger.y=.5f+.5f*finger.y;else finger.x=.5f+.5f*finger.x;
    }
    if(!handle_surface_event(&finger) || master_mode!=3 || !live_held()) goto done;
    if(width==height) {
        draw(&meter);
        if(!capture_layout(top,"square-performance")) goto done;
    }
    finger.windowID=123;
    if(handle_surface_event(&finger)) goto done;
    finger.windowID=0;finger.type=SDL_FINGERUP;
    if(!handle_surface_event(&finger) || live_held()) goto done;
    studio_shortcut(SESSION);ui.track=TRACKS-1;ui.scene=SCENES-1;draw(&meter);draw_touch_window(&meter);
    int logical_w,logical_h;SDL_RenderGetLogicalSize(ren,&logical_w,&logical_h);
    ok=logical_w==(dual==3?2048:1024) && logical_h==(dual==2?1536:h);
    if(dual==2 && !memcmp(top->pixels,(char*)top->pixels+(size_t)top->pitch*height,(size_t)top->pitch*height)) ok=layout_mismatch(__LINE__);
    if(dual==1 && !memcmp(top->pixels,bottom->pixels,(size_t)top->pitch*top->h)) ok=layout_mismatch(__LINE__);
    if(dual==2) {
        studio_shortcut(MIXER);ui.track=3;draw(&meter);draw_touch_window(&meter);
        if(surface_page()!=SURFACE_MIXER || !capture_layout(top,"dual-mixer"))ok=layout_mismatch(__LINE__);
        Track *channel=&song.track[3];SDL_Rect pan=l.strips[1];
        int x=pan.x+(pan.w-1)*channel->pan/100;
        if(!surface_touch(SDL_FINGERDOWN,7,22,x,pan.y+7,&l,surface_page()) ||
           !surface_touch(SDL_FINGERMOTION,7,22,pan.x+pan.w-1,pan.y+7,&l,surface_page()) || channel->pan!=100)ok=layout_mismatch(__LINE__);
        ui.track=4;surface_validate();
        if(surface_touch(SDL_FINGERMOTION,7,22,pan.x,pan.y+7,&l,surface_page()))ok=layout_mismatch(__LINE__);
        int was=song.track[4].solo;
        if(!surface_touch(SDL_FINGERDOWN,7,23,l.solo.x+20,l.solo.y+10,&l,surface_page()) || song.track[4].solo==was)ok=layout_mismatch(__LINE__);
        song.clip_state[SCENES-1][2]=1;
        if(!surface_touch(SDL_FINGERDOWN,7,28,l.reset_mix.x+20,l.reset_mix.y+10,&l,surface_page()) ||
           song.track[4].solo || song.clip_state[SCENES-1][2])ok=layout_mismatch(__LINE__);
        /* A grip from the previous bank must not move the new send. */
        int old_type=song.returns[11].type,old_l=*send_amount(4,11),old_d=*send_amount(4,3);
        song.returns[11].type=CHORUS;*send_amount(4,11)=0;
        SDL_Rect last=l.strips[5];
        if(!surface_touch(SDL_FINGERDOWN,7,40,l.banks[2].x+20,40,&l,surface_page()) || ui.mix_bank!=2 ||
           !surface_touch(SDL_FINGERDOWN,7,41,last.x,last.y+7,&l,surface_page()) ||
           !surface_touch(SDL_FINGERMOTION,7,41,last.x+last.w-1,last.y+7,&l,surface_page()) ||
           *send_amount(4,11)!=100 || *send_amount(4,3)!=old_d ||
           !surface_touch(SDL_FINGERDOWN,7,42,l.banks[1].x+20,40,&l,surface_page()) ||
           surface_touch(SDL_FINGERMOTION,7,41,last.x,last.y+7,&l,surface_page())) ok=layout_mismatch(__LINE__);
        ui.mix_bank=0;song.returns[11].type=old_type;*send_amount(4,11)=old_l;
        studio_shortcut(INSTRUMENT);ui.instrument_open=EDIT_ENGINE;ui.rack=1;ui.panel=1;ui.param=0;
        int g=selected_patch();song.patch[g].type=GRANULAR;song.sample_opts[g].reverse=0;
        SDL_Rect wave=l.grain_wave,freeze=l.grain_buttons[3],size=l.grain_sliders[0];
        int frozen=song.articulation[g].grain_freeze;
        if(surface_page()!=SURFACE_GRAIN ||
           !surface_touch(SDL_FINGERDOWN,7,48,wave.x+1,wave.y+12,&l,surface_page()) ||
           song.articulation[g].grain_position>1 ||
           !surface_touch(SDL_FINGERMOTION,7,48,wave.x+wave.w-1,wave.y+12,&l,surface_page()) ||
           song.articulation[g].grain_position<99 ||
           !surface_touch(SDL_FINGERDOWN,7,49,freeze.x+14,freeze.y+10,&l,surface_page()) ||
           frozen==song.articulation[g].grain_freeze ||
           !surface_touch(SDL_FINGERDOWN,7,50,size.x+size.w/2,size.y+20,&l,surface_page()) ||
           abs(song.patch[g].tone-50)>1) ok=layout_mismatch(__LINE__);
        surface_cancel();
        studio_shortcut(INSTRUMENT);ui.instrument_open=EDIT_ENGINE;ui.rack=3;ui.panel=0;ui.param=0;
        int id=selected_patch();song.patch[id].type=ANALOG;
        char group[80];for(ui.rack=1;ui.rack<studio_rows();ui.rack++)if(!strcmp(studio_row(ui.rack,group,sizeof group),"Envelope"))break;
        if(surface_page()!=SURFACE_ENVELOPE)ok=layout_mismatch(__LINE__);
        SDL_Point pt[5];envelope_points(l.envelope,&song.patch[id],pt);
        if(!surface_touch(SDL_FINGERDOWN,7,24,pt[2].x,pt[2].y,&l,surface_page()) ||
           !surface_touch(SDL_FINGERMOTION,7,24,pt[2].x,l.envelope.y+16,&l,surface_page()) || song.patch[id].sustain<88)ok=layout_mismatch(__LINE__);
        surface_cancel();
        if(!surface_touch(SDL_FINGERDOWN,7,38,l.mode.x+20,l.mode.y+20,&l,surface_page()) || ui.instrument_open!=PICK_BANK) ok=layout_mismatch(__LINE__);
        input(B);if(ui.instrument_open!=EDIT_ENGINE || surface_page()!=SURFACE_ENVELOPE) ok=layout_mismatch(__LINE__);
        song.patch[id].type=DX;
        for(ui.rack=1;ui.rack<studio_rows();ui.rack++) if(instrument_section()==3) break;
        if(surface_page()!=SURFACE_DX_ENV) ok=layout_mismatch(__LINE__);
        else {
            uint8_t *eg=surface_dx_envelope();dx_points(l.envelope,eg,pt);
            if(!surface_touch(SDL_FINGERDOWN,7,39,pt[2].x,pt[2].y,&l,surface_page()) ||
               !surface_touch(SDL_FINGERMOTION,7,39,pt[2].x,l.envelope.y,&l,surface_page()) || eg[5]!=99) ok=layout_mismatch(__LINE__);
            surface_cancel();
        }
        if(!companion_effect_check(&meter,top,&l)) ok=layout_mismatch(__LINE__);
        ui.modal=HOME;home_pick(HOME_PROJECTS,home_demo_index(),0);ui.library_only=1;ui.message_until=0;
        Ui before_clip_test=ui;
        if(!clip_touch_check(&meter,top)) ok=layout_mismatch(__LINE__);
        ui=before_clip_test;
        Dock library;make_dock(&library,768,HOME);
        const DockControl *demos_button=NULL;
        for(int i=0;i<library.count;i++) if(library.controls[i].action==DOCK_PROJECT &&
            library.controls[i].index==home_demo_index()) demos_button=&library.controls[i];
        if(!demos_button) goto done;
        SDL_Rect target=demos_button->rect;
        SDL_TouchFingerEvent tap={.type=SDL_FINGERDOWN,.touchId=7,.fingerId=27,
            .x=(target.x+target.w*.5f)/1024.f,.y=.5f+.5f*(target.y+target.h*.5f)/768.f};
        handle_surface_event(&tap);tap.type=SDL_FINGERUP;handle_surface_event(&tap);
        if(ui.homecat!=HOME_DEMOS || home_count()!=local_demo_count)ok=layout_mismatch(__LINE__);
        draw(&meter);draw_touch_window(&meter);
        if(!capture_layout(top,"dual-project-library"))ok=layout_mismatch(__LINE__);
        tap.x=.84f;tap.y=.5f+.5f*61/767.f;tap.type=SDL_FINGERDOWN;handle_surface_event(&tap);
        tap.x=.64f;tap.type=SDL_FINGERMOTION;handle_surface_event(&tap);
        tap.x=.84f;tap.type=SDL_FINGERUP;handle_surface_event(&tap);
        if(ui.modal!=HOME)ok=layout_mismatch(__LINE__);
        tap.type=SDL_FINGERDOWN;handle_surface_event(&tap);tap.type=SDL_FINGERUP;handle_surface_event(&tap);
        if(ui.modal!=APP_SETTINGS)ok=layout_mismatch(__LINE__);
        ui.preference=PREF_LANGUAGE;
        char pref_dir[]="/tmp/relay-lang-ui-XXXXXX";
        int old_cwd=open(".",O_RDONLY);
        if(old_cwd<0 || !mkdtemp(pref_dir) || chdir(pref_dir)) {if(old_cwd>=0)close(old_cwd);goto done;}
        int previous_skin=ui_skin;
        for(int theme=0;theme<3;theme++) {
            ui.preference=PREF_THEME;
            Dock d;make_dock(&d,768,APP_SETTINGS);DockControl *choice=NULL;
            for(int i=0;i<d.count;i++)
                if(d.controls[i].action==DOCK_PREF && d.controls[i].option==theme) choice=&d.controls[i];
            if(!choice) {ok=layout_mismatch(__LINE__);break;}
            SDL_TouchFingerEvent pick=tap;pick.x=(choice->rect.x+20)/1023.f;
            pick.y=.5f+.5f*(choice->rect.y+20)/767.f;
            pick.type=SDL_FINGERDOWN;handle_surface_event(&pick);pick.type=SDL_FINGERUP;handle_surface_event(&pick);
            draw(&meter);draw_touch_window(&meter);
            SDL_Color expected=color(BG);
            Uint32 pixel=*(Uint32*)((Uint8*)top->pixels+148*top->pitch+5*4);
            Uint8 r,g,b;SDL_GetRGB(pixel,top->format,&r,&g,&b);
            if(ui_skin!=theme || r!=expected.r || g!=expected.g || b!=expected.b)ok=layout_mismatch(__LINE__);
        }
        unlink("theme.pref");ui_skin=previous_skin;ui.preference=PREF_LANGUAGE;
        for(int lang=0;lang<LANGUAGE_COUNT;lang++) {
            Dock d;make_dock(&d,768,APP_SETTINGS);DockControl *choice=NULL;
            for(int i=0;i<d.count;i++) if(d.controls[i].action==DOCK_PREF && d.controls[i].option==lang) choice=&d.controls[i];
            if(!choice) {ok=layout_mismatch(__LINE__);break;}
            SDL_TouchFingerEvent pick=tap;pick.x=(choice->rect.x+20)/1023.f;
            pick.y=.5f+.5f*(choice->rect.y+20)/767.f;
            pick.type=SDL_FINGERDOWN;handle_surface_event(&pick);pick.type=SDL_FINGERUP;handle_surface_event(&pick);
            if(relay_language!=lang)ok=layout_mismatch(__LINE__);
            draw(&meter);draw_touch_window(&meter);

        }
        unlink("settings.pref");fchdir(old_cwd);close(old_cwd);rmdir(pref_dir);
        relay_language=4;draw(&meter);draw_touch_window(&meter);
        if(!capture_layout(top,"dual-languages"))ok=layout_mismatch(__LINE__);
        relay_language=6;ui.preference=PREF_THEME;draw(&meter);draw_touch_window(&meter);
        if(!capture_layout(top,"dual-theme"))ok=layout_mismatch(__LINE__);
        ui.modal=UPDATE_TRANSFER;Transfer saved_transfer=transfer;
        transfer=(Transfer){TRANSFER_DOWNLOAD,9175040,16777216};draw(&meter);draw_touch_window(&meter);
        if(!capture_layout(top,"dual-update"))ok=layout_mismatch(__LINE__);
        transfer=saved_transfer;ui.modal=APP_SETTINGS;
        ui.preference=PREF_CHECK;relay_language=1;draw(&meter);draw_touch_window(&meter);
        if(!capture_layout(top,"russian-settings"))ok=layout_mismatch(__LINE__);
        tap.type=SDL_FINGERDOWN;handle_surface_event(&tap);tap.type=SDL_FINGERUP;handle_surface_event(&tap);
        if(ui.modal!=HOME || ui.homecat!=HOME_DEMOS || ui.homepos!=0)ok=layout_mismatch(__LINE__);
        relay_language=0;ui.library_only=0;ui.modal=NONE;
        studio_shortcut(PROCESS);ui.track=3;ui.panel=0;ui.band=1;
        FxSlot *slot=edit_slot();slot->device.type=EQ_DEVICE;
        for(int i=0;i<4;i++) slot->eq[i]=(Band){15+i*24,i==1?14:18,40};
        draw(&meter);draw_touch_window(&meter);
        if(!capture_layout(top,"dual-track-eq")) ok=layout_mismatch(__LINE__);
        if(!surface_touch(SDL_FINGERDOWN,7,30,l.mode.x+20,l.mode.y+20,&l,surface_page()) || !surface_is_pinned()) ok=layout_mismatch(__LINE__);
        studio_shortcut(SESSION);ui.track=8;
        if(surface_page()!=SURFACE_EQ || surface_eq().channel!=3) ok=layout_mismatch(__LINE__);
        if(!surface_touch(SDL_FINGERDOWN,7,31,l.slider.x+l.slider.w-1,l.slider.y+15,&l,surface_page()) || slot->eq[1].q!=100) ok=layout_mismatch(__LINE__);
        surface_replace_slot(slot);
        if(surface_is_pinned() || surface_touch(SDL_FINGERMOTION,7,31,0,0,&l,surface_page())) ok=layout_mismatch(__LINE__);
        studio_shortcut(SESSION);ui.scene_col=1;
        if(dock_page()!=CONTEXT_DOCK)ok=layout_mismatch(__LINE__);
        Dock context;make_dock(&context,768,CONTEXT_DOCK);
        if(context.count!=TRACKS+2)ok=layout_mismatch(__LINE__);
        activate_dock(&context.controls[TRACKS+1],CONTEXT_DOCK);
        if(ui.modal!=PERFORM || !ui.fx_tab)ok=layout_mismatch(__LINE__);
        ui.modal=NONE;
        activate_dock(&context.controls[2],CONTEXT_DOCK);
        if(ui.track!=2 || ui.scene_col || surface_page()!=SURFACE_ROLL)ok=layout_mismatch(__LINE__);
        ui.track=2;ui.scene=0;ui.row=0;ui.scene_col=0;ui.rollnote=60;
        song.track[ui.track].free_mode=0;song.patch[song.track[ui.track].patch].type=ANALOG;
        snprintf(song.lane_name[ui.track],sizeof song.lane_name[ui.track],"Chords");
        roll_set_note(0,60,3,0);roll_set_note(0,63,3,0);roll_set_note(0,67,3,0);
        roll_set_note(4,62,2,0);roll_set_note(4,65,2,0);roll_set_note(4,68,2,0);
        roll_set_note(7,67,1,0);ui.row=0;ui.rollnote=63;surface_show_notes(1);
        for(int i=0;i<TRACKS;i++) {meter.queued[i]=-2;meter.active[i]=-1;}
        meter.active[ui.track]=0;meter.running=1;meter.position[ui.track]=2;meter.tick=3;
        draw(&meter);draw_touch_window(&meter);
        if(surface_page()!=SURFACE_ROLL || !capture_layout(top,"dual-touch-roll")) ok=layout_mismatch(__LINE__);
        RollGrid grid=roll_grid(768);
        finger=(SDL_TouchFingerEvent){.type=SDL_FINGERDOWN,.touchId=7,.fingerId=11,
            .x=(grid.grid.x+3.5f*grid.grid.w/grid.columns)/1023.f,
            .y=.5f+.5f*(grid.grid.y+grid.grid.h*.5f/grid.rows)/767.f};
        if(!handle_surface_event(&finger)) ok=layout_mismatch(__LINE__);
        finger.type=SDL_FINGERUP;
        if(!handle_surface_event(&finger) || !song.clip[0][ui.track].steps[3].note) ok=layout_mismatch(__LINE__);
        finger.x=.15f;finger.y=.53f;finger.type=SDL_FINGERDOWN;handle_surface_event(&finger);
        if(ui.modal!=PATTERN_LENGTH)ok=layout_mismatch(__LINE__);
        Dock length;make_dock(&length,768,PATTERN_LENGTH);
        if(length.count!=68)ok=layout_mismatch(__LINE__);
        activate_dock(&length.controls[65],PATTERN_LENGTH);make_dock(&length,768,PATTERN_LENGTH);
        activate_dock(&length.controls[32],PATTERN_LENGTH);activate_dock(&length.controls[67],PATTERN_LENGTH);
        if(song.clip[0][ui.track].length!=97)ok=layout_mismatch(__LINE__);
        ui.row=0;ui.rollnote=63;ui.modal=ROLL;
        RollGrid actions=roll_grid(768);
        finger.x=(actions.details.x+50)/1023.f;finger.y=.5f+.5f*(actions.details.y+20)/767.f;
        finger.type=SDL_FINGERDOWN;handle_surface_event(&finger);
        finger.type=SDL_FINGERUP;handle_surface_event(&finger);
        int root_velocity=song.clip[ui.scene][ui.track].steps[0].vel;
        int previous_velocity=roll_note_velocity(0,tracker_voice(0));
        if(ui.modal!=STEP_DETAIL || !tap_clip_control(STEP_DETAIL,DOCK_KEY,RIGHT) ||
           roll_note_velocity(0,tracker_voice(0))!=previous_velocity+1 ||
           song.clip[ui.scene][ui.track].steps[0].vel!=root_velocity ||
           !tap_clip_control(STEP_DETAIL,DOCK_KEY,B) || ui.modal!=ROLL) ok=layout_mismatch(__LINE__);
        finger.x=(actions.tracker.x+50)/1023.f;finger.y=.5f+.5f*(actions.tracker.y+20)/767.f;
        finger.type=SDL_FINGERDOWN;handle_surface_event(&finger);
        finger.type=SDL_FINGERUP;handle_surface_event(&finger);
        if(ui.modal!=TRACKER) ok=layout_mismatch(__LINE__);
        draw(&meter);draw_touch_window(&meter);
        if(tracker_voice(0)!=1 || !capture_layout(top,"dual-adaptive-step")) ok=layout_mismatch(__LINE__);
    }
done:
    surface_cancel();release_graphics();
    SDL_FreeSurface(top);SDL_FreeSurface(bottom);
    return ok;
}
