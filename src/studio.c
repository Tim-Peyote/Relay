#include "library.h"
#include "native_instruments.h"
#include "live_surface.h"
#include "studio.h"
#include "curve_fx.h"
#include "dynamics.h"
#include "user_presets.h"
#include <ctype.h>
#include "factory_cues.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
extern const int drumnotes[];
const int engine_order[ENGINES]={ANALOG,LADDER,CHIP,FM,DX,WAVE,VECTOR,PRISM,ALLOY,PLUCK,SAMPLE,GRANULAR,KIT,KICK,SNARE,HAT,PCM_KEYS,JUNO,PROPHET,OB_SIX,JUNO60,JX8P,JP8000,JUPITER,D50,BASS303,MINID};
static const char *const groups[]={"Banks","Voices","Oscillators","Envelope","Filter","Modulation","Source"};
int engine_selection(void) {
    if (ui.engine_cursor>=0 && ui.engine_cursor<ENGINES) return ui.engine_cursor;
    int type=song.patch[selected_patch()].type;
    for(int i=0;i<ENGINES;i++) if(engine_order[i]==type) return i;
    return 0;
}
static const char *const controls[]={"Level","Pan","Send A","Send B","Send C","Send D","Send E","Send F","Send G","Send H","Send I","Send J","Send K","Send L"};
const char *mix_parameter(int i) { return controls[i]; }
uint8_t *send_amount(int t,int b) { return project_send_amount(&song,t,b); }
static int group_for(Field f) {
    const char *s=f.label;
    if(!strcmp(s,"Key breakpoint") || strstr(s," key depth") || strstr(s," key curve") || !strcmp(s,"Key rate scaling")) return 1;
    if(!strcmp(s,"Amp mod sensitivity")) return 2; /* Follows the selected DX operator. */
    if(!strcmp(s,"Snap loop to zero")) return 6;
    if(!strcmp(s,"Fine tune") && (ladder_model(song.patch[selected_patch()].type) || song.patch[selected_patch()].type==CHIP)) return 2;
    if(!strcmp(s,"Legato") || !strcmp(s,"Glide time")) return 1;
    if(!strcmp(s,"Bend range") || !strncmp(s,"Pressure ",sizeof("Pressure ")-1) || !strncmp(s,"Wheel ",6)) return 5;
    if(!strncmp(s,"Route ",6) || strstr(s," motion") || !strcmp(s,"Cross modulation")) return 5;
    if(strstr(s," bloom") || strstr(s," contour decay")) return 3;
    if(!strcmp(s,"WT envelope") || !strcmp(s,"WT env decay")) return 5;
    if(!strcmp(s,"Assign WAV") || !strcmp(s,"Clear layer") || !strcmp(s,"Velocity layer") ||
       !strcmp(s,"Velocity split") || !strcmp(s,"Choke group")) return song.patch[selected_patch()].type==KIT?2:6;
    if(!strcmp(s,"Sample zone") || !strcmp(s,"Zone root") || !strcmp(s,"Keyboard zones") ||
       !strcmp(s,"Resample audio") || !strcmp(s,"Record from")) return 6;
    if(!strcmp(s,"Voices") || !strcmp(s,"Voice path") || !strncmp(s,"Kit ",4)) return 1;
    if(!strcmp(s,"Attack") || !strcmp(s,"Decay") || !strcmp(s,"Sustain") || !strcmp(s,"Release") ||
       !strncmp(s,"Rate ",5) || !strncmp(s,"Level ",6) || !strncmp(s,"Pitch rate",10) || !strncmp(s,"Pitch level",11)) return 3;
    if(!strncmp(s,"Filter env ",11) || !strcmp(s,"Filter mode") || !strcmp(s,"Cutoff") || !strcmp(s,"Resonance") || !strcmp(s,"Contour amount") || !strcmp(s,"Key tracking")) return 4;
    if(!strcmp(s,"Velocity to cutoff") || strstr(s,"LFO") || strstr(s,"mod ") || !strcmp(s,"Triangle ring mod") || !strcmp(s,"Sync osc 1 to 3")) return 5;
    if(!strcmp(s,"Sample microphone") || !strcmp(s,"Playback") || !strncmp(s,"Slice ",6) || !strcmp(s,"Marker offset") || !strcmp(s,"Detect attacks") || !strcmp(s,"Transpose") || !strcmp(s,"Fine tune") || !strncmp(s,"Loop ",5)) return 6;
    if(strstr(s,"WAV") || strstr(s,"table A") || strstr(s,"table B") || strstr(s,"SysEx") || strstr(s,"Bank voice") ||
       strstr(s,"Sample start") || strstr(s,"Sample end") || !strcmp(s,"Loop") || !strcmp(s,"Reverse") || strstr(s,"Root MIDI")) return 6;
    return 2;
}
static int instrument_groups(int *list) {
    Field f[FIELD_CAPACITY]; int n=fields(f), present[7]={1}, count=0;
    for(int i=0;i<n;i++) present[group_for(f[i])]=1;
    static const int normal[]={0,2,3,4,5,6,1},grain[]={0,6,2,3,4,5,1};
    const int *order=song.patch[selected_patch()].type==GRANULAR?grain:normal;
    for(int j=0;j<7;j++) if(present[order[j]]) list[count++]=order[j];
    return count;
}
int instrument_section(void) {
    int ids[7],count=instrument_groups(ids);
    return ids[bound(ui.rack,0,count-1)];
}
enum { ADD_UNAVAILABLE=RACK_SLOTS+3 };
static int rack_channel(void) {return ui.page==MASTER?TRACKS:ui.track;}
static int rack_device(int slot) {
    return ui.page==SENDS?song.returns[slot].type:song.rack[rack_channel()][slot].device.type;
}
/* Keep physical slots for saved routings and existing gaps. The editor shows
   only the live devices, in signal order, with one add row underneath. */
static int rack_rows(int rows[ADD_UNAVAILABLE+1]) {
    int count=0,empty=ADD_UNAVAILABLE;
    int capacity=ui.page==SENDS?SEND_COUNT:RACK_SLOTS;
    for(int slot=0;slot<capacity;slot++) {
        if(rack_device(slot)) rows[count++]=slot;
        else if(empty==ADD_UNAVAILABLE) empty=slot;
    }
    if(ui.page!=SENDS && count && rows[count-1]+1<capacity) empty=rows[count-1]+1;
    rows[count++]=empty;
    if(ui.page==MASTER) {
        rows[count++]=RACK_SLOTS;
        rows[count++]=RACK_SLOTS+1;
        rows[count++]=RACK_SLOTS+2;
    } else if(ui.page==PROCESS) rows[count++]=RACK_SLOTS;
    return count;
}
int studio_rows(void) {
    int rows[ADD_UNAVAILABLE+1];
    return ui.page==INSTRUMENT?instrument_groups(rows):rack_rows(rows);
}
int studio_row_slot(int row) {
    if(ui.page==INSTRUMENT) return bound(row,0,studio_rows()-1);
    int rows[ADD_UNAVAILABLE+1],count=rack_rows(rows);
    return rows[bound(row,0,count-1)];
}
int studio_selected_row(void) {
    if(ui.page==INSTRUMENT) return bound(ui.rack,0,studio_rows()-1);
    int rows[ADD_UNAVAILABLE+1],count=rack_rows(rows);
    for(int i=0;i<count;i++) if(rows[i]==ui.rack) return i;
    for(int i=0;i<count;i++) {
        int slot=rows[i];
        if(slot==ADD_UNAVAILABLE || (slot<(ui.page==SENDS?SEND_COUNT:RACK_SLOTS) && !rack_device(slot))) return i;
    }
    return 0;
}
static int send_parameter(int bus) {
    int row=0;
    for(int b=0;b<SEND_COUNT && b<bus;b++) if(song.returns[b].type) row++;
    return row;
}
FxSlot *edit_slot(void) {return &song.rack[ui.page==MASTER?TRACKS:ui.track][ui.rack];}
TimeView current_time_fx(void) {
    int bus=ui.page==SENDS?ui.rack:-1;
    return time_view(&song,ui.page==MASTER?TRACKS:ui.track,bus<0?ui.rack:0,bus);
}
static CreativeFx *rack_curve(void) {
    return ui.page==SENDS?&song.bus_creative[ui.rack]:&song.rack_creative[rack_channel()][ui.rack];
}
FxChoices fx_choices(int models) {
    if(rack_device(ui.rack)==SHAPER_DEVICE)
        return (FxChoices){"Curve shaper",curve_preset_count(),curve_preset_index(rack_curve())};
    TimeView t=current_time_fx();
    if(models) {
        int count=t.family==TIME_SPACE?SPACE_MODELS:t.family==TIME_STEREO?DELAYS:ECHO_MODELS;
        return (FxChoices){"Select model",count,*t.model};
    }
    return (FxChoices){time_model_name(t.family,*t.model),3,time_preset_index(t)};
}
const char *fx_choice_name(int models,int index) {
    if(rack_device(ui.rack)==SHAPER_DEVICE) return curve_preset(index)->name;
    TimeView t=current_time_fx();
    return models?time_model_name(t.family,index):time_preset(t.family,*t.model,index)->name;
}
static void load_fx_choice(int models,int index) {
    if(rack_device(ui.rack)==SHAPER_DEVICE) curve_load(rack_curve(),index);
    else {
        TimeView t=current_time_fx();
        if(models) *t.model=index;
        else time_load(t,index);
    }
    ui.dirty=1;
}
int picker_device(int choice,int bus) {
    if(bus>=2 && choice>=EQ_DEVICE) return choice+1;
    if(bus==1 && choice>=REVERB_DEVICE) return choice+1;
    return choice;
}
static int picker_choice(int type,int bus) {
    return bus>=1 && type>=REVERB_DEVICE?type-1:type;
}
const char *device_label(int type,int bus) {
    if(type==FXCOUNT) return bus<0?"Parametric EQ":bus==0?"Stereo delay":"Reverb";
    return type?fxnames[type]:"Empty slot";
}
const char *studio_row(int r,char *buf,int cap) {
    if(ui.page==INSTRUMENT) {
        int list[7]; instrument_groups(list);
        int g=list[r];
        int engine=song.patch[selected_patch()].type;
        if(g==1 && engine==DX) return "Keys / voices";
        if(g==1 && engine==KIT) return "Kit model";
        if(g==2) {
            static const char *const sections[ENGINES]={
                "Oscillator","FM operators","Wavetable","String","Kick voice","Snare voice","Hi-hat voice",
                "Sample tone","FM operators","Oscillators","Drum voices","Grains","Oscillators","Oscillator mixer","PCM layers","DCO / filter","Oscillator mixer","SEM oscillators","DCO / chorus","DCO / cross mod","Virtual oscillators","VCO / sync","LA partials","Bass circuit","Oscillator mixer","Table oscillators","Layer engines"
            };
            return sections[engine];
        }
        return groups[g];
    }
    if(r==ADD_UNAVAILABLE) return "+ Add effect";
    if(ui.page==SENDS) {
        int type=song.returns[r].type;
        if(!type) return "+ Add effect";
        snprintf(buf,cap,"%c   %s",'A'+r,device_label(type,r));return buf;
    }
    if(r<RACK_SLOTS) {
        int type=song.rack[ui.page==MASTER?TRACKS:ui.track][r].device.type;
        return type?device_label(type,-1):"+ Add effect";
    }
    if(ui.page==PROCESS) return "Track sends";
    return (const char *[]){"Output","Performance FX","Audio / MIDI"}[r-RACK_SLOTS];
}
static const char *primary(int type) {
    static const char *const names[]={"Amount","Drive","Reduction","Cutoff","Cutoff","Depth","Threshold","Time division",
        "Depth","Sweep","Depth","Fold gain","Carrier","Threshold","Diffusion time"};
    return names[type];
}
static int limiter_knobs(Knob *out,PeakSettings *p) {
    out[0]=(Knob){"Limiter input",&p->input,96,K_QUARTER_DB,0};
    out[1]=(Knob){"Ceiling",&p->ceiling,240,K_CEILING,0};
    out[2]=(Knob){"Limiter release",&p->release,100,K_LIMIT_RELEASE,0};
    return 3;
}
int studio_knobs(Knob *out) {
    int n=0,r=ui.rack;
#define K(l,p,m,f) out[n++]=(Knob){l,p,m,f,0}
    if(ui.page==INSTRUMENT) {
        int list[7]; int count=instrument_groups(list); r=bound(r,0,count-1);
        if(!r) return 0;
        Field f[FIELD_CAPACITY]; int total=fields(f);
        if(song.patch[selected_patch()].type==DX && (list[r]==1 || list[r]==3)) {
            for(int j=0;j<total;j++) if(!strcmp(f[j].label,"Operator"))
                out[n++]=(Knob){f[j].label,NULL,5,K_FIELD,j};
        }
        for(int j=0;j<total;j++) if(group_for(f[j])==list[r]) out[n++]=(Knob){f[j].label,f[j].value,f[j].hi,K_FIELD,j};
        if(list[r]==3) K("Output trim",&song.output_trim[selected_patch()],96,K_TRIM);
    } else if(r==ADD_UNAVAILABLE) return 0;
    else if(ui.page==PROCESS && r==RACK_SLOTS) {
        for(int b=0;b<SEND_COUNT;b++) if(song.returns[b].type) {
            out[n++]=(Knob){device_label(song.returns[b].type,b),send_amount(ui.track,b),100,K_SEND,b};
        }
        out[n++]=(Knob){"Manage returns",NULL,0,K_SEND,-1};
    } else if(ui.page==SENDS || r<RACK_SLOTS) {
        int aux=ui.page==SENDS;
        FxSlot *slot=aux?NULL:edit_slot();
        Insert *v=aux?&song.returns[r]:&slot->device;
        Dynamics *dyn=aux?&song.bus_dynamics[r]:&song.rack_dynamics[ui.page==MASTER?TRACKS:ui.track][r];
        CreativeFx *f=aux?&song.bus_creative[r]:&song.rack_creative[ui.page==MASTER?TRACKS:ui.track][r];
        K("Device",&v->type,SHAPER_DEVICE-(aux && r>=1),K_EFFECT);
        if(!v->type) return n;
        if(v->type==EQ_DEVICE && !aux) {
            Band *b=&slot->eq[ui.band];
            K("Band",NULL,3,K_BAND);K("Frequency",&b->freq,100,K_BAND_FREQ);
            K("Gain",&b->gain,36,K_BAND_GAIN);K("Q",&b->q,100,K_Q);
        } else if(v->type==DEESS_DEVICE) {
            K("Frequency",&f->frequency,100,K_ESS_FREQ);K("Threshold",&f->threshold,100,K_KEY_LEVEL);
            K("Max reduction",&f->range,48,K_ESS_RANGE);K("Release",&f->ess_release,100,K_ESS_RELEASE);
            K("Sidechain",&dyn->key,TRACKS,K_SIDECHAIN);K("Listen to band",&f->listen,1,K_BOOL);
            if(!aux) {K("Dry / wet",&v->mix,100,K_PERCENT);}
        } else if(v->type==PITCH_DEVICE) {
            K("Transpose",&f->pitch,48,K_PITCH);K("Fine tune",&f->cents,100,K_CENTS);
            K("Window",&f->window,100,K_WINDOW);
            if(!aux) {K("Dry / wet",&v->mix,100,K_PERCENT);}
        } else if(v->type==SHAPER_DEVICE) {
            K("Preset",NULL,curve_preset_count()-1,K_FX_PRESET);
            K("Target",&f->target,CURVE_TARGETS-1,K_SHAPE_TARGET);K("Trigger",&f->trigger,1,K_TRIGGER);
            K("Cycle",&f->division,6,K_CYCLE);K("Depth",&f->depth,100,K_PERCENT);
            if(f->trigger) {K("Sidechain",&dyn->key,TRACKS,K_SIDECHAIN);K("Trigger threshold",&f->trigger_level,100,K_KEY_LEVEL);}
            K("Curve point",NULL,7,K_POINT);K("Point height",&f->points[ui.curve_point],100,K_PERCENT);
            if(!aux) {K("Dry / wet",&v->mix,100,K_PERCENT);}
        } else if(v->type==UTILITY_DEVICE) {
            Utility *u=aux?&song.bus_utility[r]:&song.rack_utility[ui.page==MASTER?TRACKS:ui.track][r];
            K("Trim",&u->trim,96,K_TRIM);
            int patch=selected_patch();
            int type=song.patch[patch].type;
            int source=((type==SAMPLE || type==GRANULAR) && song.sample_edit[patch].stereo)?sample_file_index(&song.patch[patch]):-1;
            int stereo=aux || ui.page==MASTER || first_stereo_modulation(&song,ui.track)<r ||
                type==JUNO || type==JUNO60 || type==JX8P || type==JP8000 || (source>=0 && samples[source].side) ||
                (table_engine(type) && (song.sound[patch].unison>1 || type==ALLOY) && song.play[patch].width);
            if(type==KIT || (type==SAMPLE && song.play[patch].keymap && song.sample_edit[patch].stereo))
                for(int z=0;!stereo && z<SAMPLE_ZONES;z++) for(int l=0;l<2;l++) {
                    int asset=sample_by_name(song.play[patch].zone[z].wav[l]);
                    if(asset>=0 && samples[asset].side) stereo=1;
                }
            if(stereo) {K("Width",&u->width,200,K_PERCENT);}
            K("Polarity",&u->polarity,stereo?3:1,K_POLARITY);
        } else if(v->type==LIMITER_DEVICE) {
            n+=limiter_knobs(out+n,&dyn->limiter);
        } else if(v->type==ECHO || v->type==REVERB_DEVICE || (aux && v->type==FXCOUNT)) {
            TimeView time=current_time_fx();
            int models=time.family==TIME_SPACE?SPACE_MODELS:time.family==TIME_STEREO?DELAYS:ECHO_MODELS;
            K("Model",time.model,models-1,K_TIME_MODEL);
            K("Preset",NULL,2,K_FX_PRESET);
            if(time.family==TIME_SPACE) {
                int classic=aux && v->type==FXCOUNT && *time.model==ROOM_SPACE;
                K("Decay",time.first,100,classic?K_PERCENT:K_RT60);
                K("Size",time.second,100,K_PERCENT);K("HF damping",time.third,100,K_PERCENT);
                if(!aux) {K("Pre-delay",&song.rack_time[ui.page==MASTER?TRACKS:ui.track][r].predelay,100,K_MS);}
            } else {
                int stereo=time.family==TIME_STEREO;
                if(!stereo) {K("Clock",&time.settings->echo_free,1,K_ECHO_CLOCK);}
                if(!stereo && time.settings->echo_free) {K("Delay time",&time.settings->free_time,100,K_ECHO_MS);}
                else {K("Division",time.first,stereo?6:100,stereo?K_DIV:K_ECHO_DIV);}
                K("Feedback",time.second,stereo?92:100,K_PERCENT);K(stereo?"Damping":"Tone",time.third,100,K_PERCENT);
            }
            if(!aux) {K("Dry / wet",&v->mix,100,K_PERCENT);}
        } else {
            if(v->type==COMP || v->type==DRIVE) {K("Circuit",aux?&song.bus_model[r]:&song.rack_model[ui.page==MASTER?TRACKS:ui.track][r],2,v->type==COMP?K_COMP_MODEL:K_DRIVE_MODEL);}
            K(primary(v->type),&v->amount,100,K_PERCENT);
            const char *character=v->type==COMP?"Ratio":v->type==DRIVE?"Bias":v->type==DIFFUSER?"Density":
                (v->type==ECHO || v->type==CHORUS || v->type==FLANGE)?"Feedback":NULL;
            if(character) {K(character,aux?&song.return_character[r]:&slot->character,100,K_PERCENT);}
            if(v->type==COMP) {K("Attack",&dyn->attack,100,K_COMP_ATTACK);}
            if(v->type==COMP || v->type==GATEFX) {K("Release time",aux?&song.return_release[r]:&slot->release,100,K_PERCENT);}
            if(v->type==CHORUS || v->type==FLANGE || v->type==PHASER || v->type==TREMOLO) {
                out[n++]=(Knob){"LFO rate",aux?&song.return_release[r]:&slot->release,100,K_LFO_RATE,v->type};
            }
            if(v->type==COMP) {K("Makeup gain",&dyn->makeup,96,K_QUARTER_DB);K("Sidechain",&dyn->key,TRACKS,K_SIDECHAIN);
                K("Key high-pass",&f->key_hp,100,K_KEY_HP);K("Listen to key",&f->key_listen,1,K_BOOL);}
            K("Tone",aux?&song.return_tone[r]:&slot->tone,100,K_PERCENT);
            if(!aux) {K("Dry / wet",&v->mix,100,K_PERCENT);}
        }
        if(aux) {
            K("Pre-delay",&song.return_predelay[r],100,K_MS);K("Stereo width",&song.return_width[r],100,K_PERCENT);
            uint8_t *level=v->type==FXCOUNT?(r?&song.return_b:&song.return_a):&v->mix;
            K("Return level",level,100,K_PERCENT);
            K("Send from track",send_amount(ui.track,r),100,K_PERCENT);
        }
        K("Remove effect",NULL,0,K_REMOVE_EFFECT);
    } else if(r==RACK_SLOTS) {
        K("Master level",&song.master,100,K_PERCENT);
        n+=limiter_knobs(out+n,&song.output_limiter);
    }
    else if(r==RACK_SLOTS+2) {
        K("Mic monitor",NULL,1,K_INPUT);K("Mic track",&song.mic_track,TRACKS-1,K_TRACK);K("Mic gain",&song.mic_gain,100,K_PERCENT);
        K("MIDI note out",&song.midi_out,1,K_BOOL);K("MIDI clock in",&song.midi_sync,1,K_BOOL);
    }
#undef K
    return n;
}
/* Touch sliders edit the same stored values and preset identity as the D-pad.
   Device pickers, sample loads and other actions keep their normal confirm path. */
int studio_slider(int *value,int *low,int *high,int set,int next) {
    Knob knobs[64];
    int count=studio_knobs(knobs);
    if(ui.param<0 || ui.param>=count) return 0;
    Knob k=knobs[ui.param];
    if(k.format==K_FX_PRESET) {
        FxChoices menu=fx_choices(0);
        *low=0;*high=menu.count-1;*value=bound(menu.selected,0,*high);
        if(set && menu.selected!=bound(next,0,*high)) {
            *value=bound(next,0,*high);load_fx_choice(0,*value);
        }
        return 1;
    }
    if(!k.value || !k.max || k.format==K_EFFECT ||
       k.format==K_TIME_MODEL || k.format==K_ECHO_DIV || k.format==K_SEND) return 0;
    *low=0; *high=k.max;
    if(k.format==K_FIELD) {
        Field f[FIELD_CAPACITY];fields(f);
        uintptr_t address=(uintptr_t)k.value, start=(uintptr_t)&song;
        if(address<start || address-start>=sizeof song) return 0;
        *low=f[k.index].lo;
    }
    *value=*k.value;
    if(set && bound(next,*low,*high)!=*value) {
        *k.value=bound(next,*low,*high);
        if(ui.page==INSTRUMENT) mark_preset_edit(&song,selected_patch());
        ui.dirty=1;
    }
    return *high>*low;
}
void knob_text(Knob k,char *buf,int cap) {
    int v=k.value?*k.value:0;
    switch(k.format) {
    case K_FIELD: {Field fs[FIELD_CAPACITY];fields(fs);value_text(buf,cap,fs[k.index]);return;}
    case K_REMOVE_EFFECT: snprintf(buf,cap,"A");return;
    case K_EFFECT: snprintf(buf,cap,"%s",device_label(v,ui.page==SENDS?ui.rack:-1));return;
    case K_BAND: snprintf(buf,cap,"%d / 4",ui.band+1);return;
    case K_LFO_RATE: snprintf(buf,cap,"%.2f Hz",modulation_hz(k.index,v));return;
    case K_MS: snprintf(buf,cap,"%d ms",v);return;
    case K_BAND_FREQ: snprintf(buf,cap,"%.0f Hz",30*pow(600,v*.01));return;
    case K_BAND_GAIN: snprintf(buf,cap,"%+d dB",v-18);return;
    case K_Q: snprintf(buf,cap,"%.2f",.35+v*.0565);return;
    case K_TIME_MODEL: snprintf(buf,cap,"%s",time_model_name(current_time_fx().family,v));return;
    case K_FX_PRESET: {
        int i=fx_choices(0).selected;
        snprintf(buf,cap,"%s",i<0?"Custom":fx_choice_name(0,i));return;
    }
    case K_ECHO_CLOCK: snprintf(buf,cap,"%s",v?"Free":"Sync");return;
    case K_ECHO_MS: snprintf(buf,cap,"%.0f ms",echo_ms(v));return;
    case K_RT60: snprintf(buf,cap,"%.2f s",.18+.00076*v*v);return;
    case K_ECHO_DIV: snprintf(buf,cap,"%s",divisions[v*6/100]);return;
    case K_DIV: snprintf(buf,cap,"%s",divisions[v]);return;
    case K_TRACK: snprintf(buf,cap,"%02d",v+1);return;
    case K_TRIM: snprintf(buf,cap,"%+.1f dB",(v-48)*.5);return;
    case K_POLARITY:
        snprintf(buf,cap,"%s",k.max==1?(v&1?"Invert":"Normal"):(const char *[]){"Normal","Invert L","Invert R","Invert L+R"}[v]);
        return;
    case K_ESS_FREQ: snprintf(buf,cap,"%.2f kHz",2.5*exp2(v*.02));return;
    case K_KEY_LEVEL: snprintf(buf,cap,"%.1f dBFS",-48+v*.48);return;
    case K_ESS_RANGE: snprintf(buf,cap,"%.1f dB",v*.5);return;
    case K_ESS_RELEASE: snprintf(buf,cap,"%.0f ms",8+.02*v*v);return;
    case K_PITCH: snprintf(buf,cap,"%+d st",v-24);return;
    case K_CENTS: snprintf(buf,cap,"%+d ct",v-50);return;
    case K_WINDOW: snprintf(buf,cap,"%.1f ms",20+.8*v);return;
    case K_SHAPE_TARGET: snprintf(buf,cap,"%s",curve_target_name(v));return;
    case K_TRIGGER: snprintf(buf,cap,"%s",v?"Audio onset":"Song tempo");return;
    case K_CYCLE: snprintf(buf,cap,"%s",curve_cycle_name(v));return;
    case K_COMP_MODEL: snprintf(buf,cap,"%s",(const char *[]){"Clean VCA","Fast FET","Optical"}[v]);return;
    case K_DRIVE_MODEL: snprintf(buf,cap,"%s",(const char *[]){"Soft clip","Diode pair","Valve preamp"}[v]);return;
    case K_POINT: snprintf(buf,cap,"%d / 8",ui.curve_point+1);return;
    case K_KEY_HP: if(v) snprintf(buf,cap,"%.0f Hz",24*exp2(v*.07));else snprintf(buf,cap,"Off");return;
    case K_QUARTER_DB: snprintf(buf,cap,"%+.2f dB",v*.25);return;
    case K_CEILING: snprintf(buf,cap,"%.2f dBFS",(v-240)*.05);return;
    case K_LIMIT_RELEASE: snprintf(buf,cap,"%.1f ms",peak_release_ms(v));return;
    case K_COMP_ATTACK: snprintf(buf,cap,"%.2f ms",comp_attack_ms(v));return;
    case K_SIDECHAIN:
        if(v) snprintf(buf,cap,"T%02d  %s",v,track_name(&song,v-1));
        else snprintf(buf,cap,"Self");
        return;
    case K_INPUT: v=mic_on(); /* fall through */
    case K_BOOL: snprintf(buf,cap,"%s",v?"On":"Off");return;
    default:
        if(!strcmp(k.label,"Time division")) snprintf(buf,cap,"%s",divisions[v*6/100]);
        else if(!strcmp(k.label,"LFO rate")) {
            int type=ui.page==SENDS?song.returns[ui.rack].type:edit_slot()->device.type;
            int shift=type==CHORUS?7:type==TREMOLO?4:6;
            snprintf(buf,cap,"%.2f Hz",(SR/(1024.f*(1<<shift)))*exp2f((v-35)/20.f));
        }
        else if(!strcmp(k.label,"Carrier")) snprintf(buf,cap,"%.0f Hz",(990000.f+82000000.f*v*v*.0001f)*SR/4294967296.f);
        else if(!strcmp(k.label,"Ratio")) snprintf(buf,cap,"%.1f:1",1+v*.1f);
        else if(!strcmp(k.label,"Release time")) snprintf(buf,cap,"%.0f ms",(ui.page==SENDS?song.returns[ui.rack].type:edit_slot()->device.type)==GATEFX?1+.0157*v*v:6+.037*v*v);
        else if(!strcmp(k.label,"Threshold") && (ui.page==PROCESS || ui.page==MASTER || ui.page==SENDS)) {
            int type=ui.page==SENDS?song.returns[ui.rack].type:edit_slot()->device.type;
            snprintf(buf,cap,"%.1f dB",20*log10(type==COMP?.58-.0054*v:.006+.0029*v));
        } else snprintf(buf,cap,"%d%%",v);
    }
}
void studio_shortcut(int page) {
    ui.sends_from_track=0; ui.instrument_open=0; ui.engine_cursor=ui.preset=-1; ui.page=page; ui.field=ui.rack=ui.param=ui.panel=ui.editing=0; ui.modal=NONE; ui.patch_focus=0;
    if(page==PROCESS || page==MASTER || page==SENDS) ui.rack=studio_row_slot(0);
}
static void clear_solos(void) {
    for(int t=0;t<TRACKS;t++) {
        song.track[t].solo=0;
        for(int s=0;s<SCENES;s++) song.clip_state[s][t]&=~2;
    }
}
void reset_mix_switches(void) {
    for(int t=0;t<TRACKS;t++) {
        if(song.track[t].solo || song.track[t].mute) ui.dirty=1;
        song.track[t].mute=song.track[t].solo=0;
        for(int s=0;s<SCENES;s++) {
            if(song.clip_state[s][t]&3) ui.dirty=1;
            song.clip_state[s][t]&=~3;
        }
    }
    notice("Full mix restored");
}
void set_track_mute(int track,int enabled) {
    if(enabled) {
        song.track[track].solo=0;
        for(int s=0;s<SCENES;s++) song.clip_state[s][track]&=~2;
    }
    song.track[track].mute=enabled;
    ui.dirty=1;
}
void set_track_solo(int track,int enabled) {
    if(enabled) clear_solos();
    song.track[track].solo=enabled;
    ui.dirty=1;
}
void session_clip_switch(int mask) {
    if(!song.clip[ui.scene][ui.track].length) {notice("Choose a recorded clip");return;}
    if(mask==2 && !(song.clip_state[ui.scene][ui.track]&2)) clear_solos();
    uint8_t *state=&song.clip_state[ui.scene][ui.track];
    if(mask==1 && (*state&2)) *state=(*state&~2)|1;
    else *state^=mask;
    ui.dirty=1;
    notice(mask==1?(song.clip_state[ui.scene][ui.track]&1?"Clip muted":"Clip unmuted"):
                   (song.clip_state[ui.scene][ui.track]&2?"Clip solo on":"Clip solo off"));
}
void session_stop_clip(void) {
    if (ui.scene_col) {
        notice("Right: select a track");
        return;
    }
    char msg[40];
    if(project_solo_clip(&song,ui.track)>=0) ui.dirty=1;
    int queued = stop_track_clip(ui.track);
    snprintf(msg, sizeof msg, queued ? "Track %02d: stop queued" : "Track %02d stopped", ui.track + 1);
    notice(msg);
}
int shown_presets(int engine,int *ids) {
    int n=browser_presets(engine,ids);
    if(ui.instrument_open!=PICK_PRESET || ui.user_bank || !ui.role) return n;
    int kept=0;
    for(int i=0;i<n;i++) if(ui.role==ROLE_CLASSICS ? preset_is_classic(ids[i]) : preset_role(ids[i])==ui.role) ids[kept++]=ids[i];
    if(!kept) {ui.role=0;return n;}
    return kept;
}
/* A negative cursor follows the assigned sound until the user browses. */
int bank_cursor(const int *ids,int count) {
    if(ui.preset>=0) return bound(ui.preset,0,count-1);
    int assigned=patch_preset(&song,selected_patch());
    for(int i=0;i<count;i++) if(ids[i]==assigned) return i;
    return 0;
}
void instrument_editor_open(void) {
    ui.instrument_open=EDIT_ENGINE;ui.osc=ui.op=ui.drum=ui.param=ui.panel=0;ui.rack=1;
}
/* Only UI events read the library. The audio callback keeps its current patch
   while a snapshot is being named, rendered and committed on disk. */
static void select_user(int engine,int row) {
    ui.user_row=bound(row,0,user_count()?user_count()-1:0);
    if(user_count() && !user_select(engine,ui.user_row)) notice("Unreadable preset");
}
void sound_bank_switch(int user) {
    stop_factory_cue();ui.cue_started=0;ui.user_bank=user;ui.role=ROLE_ALL;
    if(!user) return;
    int engine=engine_order[engine_selection()];
    SDL_UnlockAudioDevice(device);
    user_index(engine);
    int row=user_find(song.user_sound[selected_patch()]);
    select_user(engine,row>=0?row:0);
    SDL_LockAudioDevice(device);
}
static Project save_source;
static int save_patch,save_deck;
static void start_save(int id) {
    save_source=song;save_patch=id;save_deck=deck_id();
    const char *name=song.user_sound[id];
    int ref=patch_preset(&song,id);
    if(!*name) name=ref>=0?preset_name(ref):"My sound";
    snprintf(ui.editname,sizeof ui.editname,"%s",name);
    ui.namechar=1;ui.rename_kind=NAME_SOUND;ui.modal=RENAME;
}
void sound_store(int replace) {
    int id=save_patch,engine=save_source.patch[id].type;
    char *name=ui.editname;
    while(*name==' ') name++;
    memmove(ui.editname,name,strlen(name)+1);
    int len=strlen(ui.editname);
    while(len && ui.editname[len-1]==' ') ui.editname[--len]=0;
    if(!len) {notice("Enter a preset name");return;}
    SDL_UnlockAudioDevice(device);
    user_index(engine);
    int found=user_find(ui.editname);
    if(found>=0 && !replace) {
        if(ui.user_bank) select_user(engine,ui.user_row);
        SDL_LockAudioDevice(device);ui.modal=REPLACE_SOUND;return;
    }
    if(found>=0) snprintf(ui.editname,sizeof ui.editname,"%s",user_name(found));
    int ok=user_store(&save_source,id,ui.editname,replace);
    if(!ok && ui.user_bank) select_user(engine,ui.user_row);
    SDL_LockAudioDevice(device);
    if(!ok) {ui.modal=RENAME;notice("Preset save failed");return;}
    deck_sync();
    if(save_deck!=deck_id() || selected_patch()!=id || song.patch[id].type!=engine) {
        ui.modal=NONE;studio_shortcut(INSTRUMENT);notice("Preset saved from previous patch");return;
    }
    snprintf(song.user_sound[id],sizeof song.user_sound[id],"%s",ui.editname);
    song.factory_id_high[id]=song.factory_id[id]=song.preset_ref[id]=0;
    ui.dirty=1;ui.modal=NONE;ui.instrument_open=PICK_PRESET;ui.engine_cursor=-1;
    sound_bank_switch(1);notice("Saved to User");
}
void sound_delete(void) {
    int engine=engine_order[engine_selection()],row=ui.user_row;
    SDL_UnlockAudioDevice(device);
    int ok=user_remove(engine,ui.editname);
    user_index(engine);select_user(engine,row);
    SDL_LockAudioDevice(device);
    ui.modal=NONE;notice(ok?"Removed from User":"Could not remove preset");
}
int has_native_library(int engine) {
    return engine==DX || engine==MINID || engine==BASS303 || (engine>=PCM_KEYS && engine<=D50);
}
static char last_program_file[1024];
static int last_program_slot,last_program_engine=-1;
static char last_program_name[24];
void remember_bank_program(void) {
    if(!browser_path(last_program_file,sizeof last_program_file)) last_program_file[0]=0;
    last_program_slot=instrument_bank_row;last_program_engine=native_browser_engine;
    snprintf(last_program_name,sizeof last_program_name,"%s",instrument_bank.programs[instrument_bank_row].name);
}
static int open_instrument_library(int engine,int automatic,int restore) {
    native_browser_engine=engine;
    ui.browser_return=ui.modal;ui.single_bank=0;
    SDL_UnlockAudioDevice(device);
    int bundled=(automatic || !ui.user_bank) &&
        (engine==JP8000 || engine==MINID || engine==BASS303);
    int source=engine==JP8000?3:engine==MINID?4:5;
    int found=0;
    if(bundled && automatic) {
        int personal=restore && last_program_engine==engine && !strncmp(last_program_file,"banks/",6);
        if(personal || (!restore && engine==BASS303))
            found=browser_instrument(engine) && nentries && strcmp(browdir,"banks")!=0;
    }
    if(!found) found=bundled?browser_start(BROWSE_DX,source):browser_instrument(engine);
    int modal=FILES;
    if(automatic && (!nentries || !strcmp(browdir,"banks"))) found=0;
    if(found) {
        char file[1024];
        int single=nentries==1 && !entries[0].dir;
        for(int i=0;i<nentries && (single || restore);i++) {
            entry_index=i;
            if(entries[i].dir || !browser_path(file,sizeof file)) continue;
            int match=restore && !strcmp(file,last_program_file);
            if(!single && !match) continue;
            if(native_bank_read(&instrument_bank,file)) {
                instrument_bank_row=match?bound(last_program_slot,0,instrument_bank.count-1):0;
                ui.single_bank=single;modal=BANK_PROGRAMS;
            }
            break;
        }
        if(modal==FILES) entry_index=0;
    }
    SDL_LockAudioDevice(device);
    if(found) ui.modal=modal;
    return found;
}
static void browse_instrument(int k) {
    int pos=engine_selection(),engine=engine_order[pos],id=selected_patch();
    int ids[128],count=shown_presets(engine,ids),row=bank_cursor(ids,count);
    int dx=(k==RIGHT)-(k==LEFT),dy=(k==DOWN)-(k==UP);
    if(ui.instrument_open==PICK_BANK) {
        if(dy || dx) ui.bank_source=bound(ui.bank_source+dy+dx,has_native_library(engine)?BANK_HARDWARE:BANK_RELAY,BANK_USER);
        if(k==B) ui.instrument_open=EDIT_ENGINE;
        if(k==X) audition_patch(ui.track,id,instrument_key(engine));
        if(k==A) {
            if(ui.bank_source==BANK_HARDWARE) {
                int restore=engine==last_program_engine && !strcmp(native_patch_name(&song,id),last_program_name);
                if(!open_instrument_library(engine,1,restore) && !open_instrument_library(engine,0,0)) notice("Library unavailable");
            } else {
                ui.instrument_open=PICK_PRESET;ui.preset=-1;sound_bank_switch(ui.bank_source==BANK_USER);
            }
        }
        return;
    }
    if(ui.instrument_open==PICK_PRESET) {
        if(k==R && has_native_library(engine)) {
            if(!open_instrument_library(engine,0,engine==last_program_engine && !strcmp(native_patch_name(&song,id),last_program_name))) notice("Library unavailable");
            return;
        }
        if(k==SELECT && !ui.user_bank) {
            int available[ROLE_COUNT]={[ROLE_ALL]=1};
            int total=engine_presets(engine,ids);
            for(int i=0;i<total;i++) {available[preset_role(ids[i])]=1;if(preset_is_classic(ids[i])) available[ROLE_CLASSICS]=1;}
            do {ui.role=(ui.role+1)%ROLE_COUNT;} while(!available[ui.role]);
            stop_factory_cue();ui.cue_started=0;ui.preset=0;return;
        }
        if(k==MENU && !ui.user_bank) {
            int selected=ids[row];
            SDL_UnlockAudioDevice(device);int ok=toggle_pin(selected);SDL_LockAudioDevice(device);
            if(ok) {
                shown_presets(engine,ids);
                for(int j=0;j<count;j++) if(ids[j]==selected) ui.preset=j;
            }
            notice(!ok?"Could not save favorite":preset_pinned(selected)?"Pinned to top":"Unpinned");return;
        }
        if(dx) {sound_bank_switch(dx>0);return;}
        if(k==Y && engine==song.patch[id].type) {start_save(id);return;}
        if(ui.user_bank) {
            if(dy && user_count()) {
                stop_factory_cue();ui.cue_started=0;
                SDL_UnlockAudioDevice(device);select_user(engine,ui.user_row+dy);SDL_LockAudioDevice(device);
            }
            if(k==MENU && user_count()) {
                snprintf(ui.editname,sizeof ui.editname,"%s",user_name(ui.user_row));ui.modal=REMOVE_SOUND;
            }
            if(k==X && user_audio()) {play_user_cue(user_audio());ui.cue_started=SDL_GetTicks();}
            if(k==A && user_model()) {
                char error[104];
                SDL_UnlockAudioDevice(device);
                int ready=prepare_project_samples(user_model(),error,sizeof error);
                SDL_LockAudioDevice(device);
                if(!ready) {notice(error);return;}
                stop_factory_cue();ui.cue_started=0;user_apply(&song,id);
                if(table_engine(engine)) vector_prepare(deck_id(),id,&song.sound[id]);
                patch_samples();ui.dirty=1;instrument_editor_open();audition_patch(ui.track,id,instrument_key(engine));
            }
            if(k!=B) return;
        }
    }
    if(k==X) {
        if(play_factory_cue(ids[row])) ui.cue_started=SDL_GetTicks();
        else notice("Factory audition unavailable");
        return;
    }
    if(ui.instrument_open==PICK_ENGINE) {
        if(dy) {
            int next=bound(pos+dy,0,ENGINES-1);
            if(next!=pos) {ui.cue_started=0;stop_factory_cue();ui.engine_cursor=next;ui.preset=-1;}
        }
        if(k==B) {ui.cue_started=0;stop_factory_cue();inspector_action(B);}
        if(k==A) {
            ui.cue_started=0;stop_factory_cue();
            if(engine!=song.patch[id].type) {
                load_preset(&song,id,ids[row]);
                if(table_engine(engine)) vector_prepare(deck_id(),id,&song.sound[id]);
                patch_samples();ui.dirty=1;
            }
            ui.engine_cursor=-1;ui.preset=-1;instrument_editor_open();
        }
        return;
    }
    if(dy) {ui.cue_started=0;stop_factory_cue();ui.preset=bound(row+dy,0,count-1);}
    if(k==B) {
        ui.cue_started=0;stop_factory_cue();
        ui.instrument_open=PICK_BANK;ui.bank_source=ui.user_bank?BANK_USER:BANK_RELAY;ui.role=ROLE_ALL;
    }
    if(k==A) {
        ui.cue_started=0;stop_factory_cue();
        load_preset(&song,id,ids[row]);
        if(table_engine(engine)) vector_prepare(deck_id(),id,&song.sound[id]);
        patch_samples();ui.dirty=1;instrument_editor_open();
        audition_patch(ui.track,id,instrument_key(engine));
        notice(preset_name(ids[row]));
    }
}
static void swap_fx_slots(int channel,int slot,int next) {
    FxSlot *rack=song.rack[channel];
    uint8_t *models_row=song.rack_model[channel];
    uint8_t mode=models_row[next];models_row[next]=models_row[slot];models_row[slot]=mode;
    surface_replace_slot(&rack[slot]);surface_replace_slot(&rack[next]);
    FxSlot tmp=rack[slot];rack[slot]=rack[next];rack[next]=tmp;
    TimeModel *models=song.rack_time[channel];
    TimeModel saved=models[slot];models[slot]=models[next];models[next]=saved;
    Dynamics *dynamics=song.rack_dynamics[channel];
    Dynamics moved=dynamics[slot];dynamics[slot]=dynamics[next];dynamics[next]=moved;
    Utility *utilities=song.rack_utility[channel];
    Utility util=utilities[slot];utilities[slot]=utilities[next];utilities[next]=util;
    CreativeFx *fx=song.rack_creative[channel];
    CreativeFx tmp_fx=fx[slot];fx[slot]=fx[next];fx[next]=tmp_fx;
}
/* Older racks can have holes. Reclaim them only when appending has reached
   the end of storage, and keep the remaining devices in signal order. */
static int append_fx_slot(int channel,int empty) {
    FxSlot *rack=song.rack[channel];
    for(int i=empty+1;i<RACK_SLOTS;i++) if(rack[i].device.type) {
        swap_fx_slots(channel,empty,i);
        empty++;
        while(empty<RACK_SLOTS && rack[empty].device.type) empty++;
    }
    return empty;
}
static void remove_effect(void) {
    if(ui.page==SENDS) {
        song.returns[ui.rack].type=BYPASS;
        for(int track=0;track<TRACKS;track++) *send_amount(track,ui.rack)=0;
    } else {
        FxSlot *slot=edit_slot();
        surface_replace_slot(slot);
        slot->device.type=BYPASS;
    }
    ui.rack=studio_row_slot(studio_selected_row());
    ui.panel=ui.param=0;ui.dirty=1;
}
void studio_input(int k) {
    Track *track=&song.track[ui.track];
    int dx=(k==RIGHT)-(k==LEFT),dy=(k==DOWN)-(k==UP);
    if(ui.page==MIXER) {
        if(dx) ui.track=bound(ui.track+dx,0,TRACKS-1);
        if(ui.mix_lane>=2 && !song.returns[ui.mix_lane-2].type) ui.mix_lane=0;
        if(k==A) {
            do {ui.mix_lane=(ui.mix_lane+1)%(SEND_COUNT+2);}
            while(ui.mix_lane>=2 && !song.returns[ui.mix_lane-2].type);
            if(ui.mix_lane>=2) {
                surface_cancel();
                ui.mix_bank=(ui.mix_lane-2)/4;
            }
        }
        if(dy) {
            uint8_t *v=ui.mix_lane==0?&track->level:ui.mix_lane==1?&track->pan:send_amount(ui.track,ui.mix_lane-2);
            *v=bound(*v-dy,0,100); ui.dirty=1;
        }
        if(k==X || k==Y) {if(k==X) set_track_mute(ui.track,!track->mute || track->solo || project_solo_clip(&song,ui.track)>=0); else set_track_solo(ui.track,!track->solo); ui.dirty=1;}
        if(k==B) studio_shortcut(SESSION);
        return;
    }
    int instrument=ui.page==INSTRUMENT;
    if(instrument && ui.instrument_open!=EDIT_ENGINE) {browse_instrument(k);return;}
    if(instrument && k==MENU) {start_save(selected_patch());return;}
    if(instrument && k==Y) {
        int id=selected_patch();
        ui.instrument_open=PICK_BANK;ui.engine_cursor=-1;ui.preset=-1;
        ui.bank_source=song.user_sound[id][0]?BANK_USER:has_native_library(song.patch[id].type)?BANK_HARDWARE:BANK_RELAY;
        return;
    }
    int rows=studio_rows();
    if(ui.panel==3 || ui.panel==4) {
        int models=ui.panel==4;
        FxChoices menu=fx_choices(models);
        if(dy || dx) ui.device_choice=bound(ui.device_choice+dy+dx*6,0,menu.count-1);
        if(k==A) {load_fx_choice(models,ui.device_choice);ui.panel=1;}
        if(k==B) ui.panel=1;
        return;
    }
    if(ui.panel==2) {
        Knob params[64];
        int count=studio_knobs(params);
        if(!count || !params[0].value) {ui.panel=0;return;}
        int adding=!*params[0].value;
        if(dy || dx) ui.device_choice=bound(ui.device_choice+dy+dx*6,adding,params[0].max);
        if(k==A) {
            int bus=ui.page==SENDS?ui.rack:-1;
            int type=picker_device(ui.device_choice,bus);
            if(!type) {remove_effect();return;}
            if(bus<0 && ui.rack<RACK_SLOTS) {
                if(adding && type) {
                    ui.rack=append_fx_slot(rack_channel(),ui.rack);
                    params[0].value=&edit_slot()->device.type;
                }
                surface_replace_slot(edit_slot());
            }
            *params[0].value=type;ui.dirty=1;ui.panel=1;ui.param=type==SHAPER_DEVICE?1:0;
        }
        if(k==B) ui.panel=adding?0:1;
        return;
    }
    if(k==B) {
        if(ui.page==SENDS && ui.sends_from_track && ui.panel<=1) {
            int bus=ui.rack;
            studio_shortcut(PROCESS);ui.rack=RACK_SLOTS;ui.panel=1;ui.param=send_parameter(bus);
            return;
        }
        if(ui.panel) ui.panel=0;
        else if(instrument) {
            ui.instrument_open=PICK_ENGINE;ui.engine_cursor=-1;ui.preset=-1;
        }
        else studio_shortcut(SESSION);
        return;
    }
    if(k==X && instrument) {
        int id=selected_patch();
        ui.pad_flash_until=SDL_GetTicks()+150;
        int note=song.patch[id].type==KIT?drumnotes[ui.drum]:instrument_key(song.patch[id].type);
        if(song.patch[id].type==SAMPLE || song.patch[id].type==GRANULAR) {
            const SampleEdit *e=&song.sample_edit[id];note=song.sample_opts[id].root;
            if(song.patch[id].type==SAMPLE && e->mode==SAMPLE_SLICES && ui.panel) {
                Knob params[64];int count=studio_knobs(params);
                if(count && (!strcmp(params[bound(ui.param,0,count-1)].label,"Slice marker") ||
                             !strcmp(params[bound(ui.param,0,count-1)].label,"Marker offset")))
                    note+=1+bound(ui.slice_marker,0,(2<<e->slices)-2);
            }
        }
        int kit=song.patch[id].type==KIT,mapped=song.patch[id].type==SAMPLE && song.play[id].keymap;
        if(kit || mapped) {
            const SampleZone *zone=&song.play[id].zone[kit?ui.drum:ui.zone];
            if(mapped) note=zone->root;
            audition_velocity(ui.track,id,bound(note,1,120),ui.layer?bound(zone->split+12,1,127):bound(zone->split-12,1,127));
        } else audition_patch(ui.track,id,bound(note,1,120)); return;
    }
    if(k==Y && ui.panel && (ui.page==PROCESS || ui.page==MASTER) && ui.rack<RACK_SLOTS) {
        FxSlot *rack=song.rack[ui.page==MASTER?TRACKS:ui.track];
        int next=(ui.rack+1)%RACK_SLOTS;
        while(next!=ui.rack && !rack[next].device.type) next=(next+1)%RACK_SLOTS;
        if(next==ui.rack) return;
        swap_fx_slots(rack_channel(),ui.rack,next);
        ui.rack=next;ui.dirty=1;notice("Moved to next slot");return;
    }
    if((k==X || k==Y) && (ui.page==SENDS || ui.page==PROCESS)) {
        ui.track=bound(ui.track+(k==X?-1:1),0,TRACKS-1);
        ui.rack=studio_row_slot(studio_selected_row());
        return;
    }
    if(!ui.panel) {
        if(dy) {ui.rack=studio_row_slot(bound(studio_selected_row()+dy,0,rows-1));ui.param=0;}
        if(k==A || k==RIGHT) {
            if(ui.page==MASTER && ui.rack==RACK_SLOTS+1) {ui.modal=PERFORM;ui.fx_tab=ui.xy=0;return;}
            if(!instrument && ui.rack==ADD_UNAVAILABLE) {notice(ui.page==SENDS?"Return capacity reached":"Insert capacity reached");return;}
            int capacity=ui.page==SENDS?SEND_COUNT:RACK_SLOTS;
            if(!instrument && ui.rack<capacity && !rack_device(ui.rack)) {
                ui.panel=2;ui.param=0;ui.device_choice=1;return;
            }
            ui.panel=1;ui.param=0;
            if(instrument && !ui.rack) {
                ui.panel=0;studio_input(Y);
            }
        }
        return;
    }
    Knob knobs[64]; int n=studio_knobs(knobs);
    if(!n) return;
    ui.param=bound(ui.param+dy,0,n-1);
    Knob knob=knobs[ui.param];
    if(!dx && k!=A) return;
    if(instrument && knob.format==K_FIELD) {
        ui.field=knob.index;
        inspector_action(k);
        return;
    }
    if(knob.format==K_REMOVE_EFFECT) {
        if(k==A) remove_effect();
        return;
    }
    if(knob.format==K_SEND) {
        int b=knob.index;
        if(k==A) {
            studio_shortcut(SENDS);ui.sends_from_track=1;
            if(b>=0) {ui.rack=b;ui.panel=1;}
            return;
        }
        if(b<0) return;
    }
    if(knob.format==K_POINT) {ui.curve_point=bound(ui.curve_point+dx,0,7);return;}
    if(knob.format==K_BAND) {ui.band=bound(ui.band+dx,0,3);return;}
    if(knob.format==K_EFFECT && dx) return;
    if(k==A && knob.format==K_EFFECT) {ui.panel=2;ui.device_choice=picker_choice(*knob.value,ui.page==SENDS?ui.rack:-1);return;}
    if(knob.format==K_FX_PRESET) {
        FxChoices menu=fx_choices(0);
        if(k==A) {ui.panel=3;ui.device_choice=menu.selected<0?0:menu.selected;return;}
        int next=menu.selected<0?(dx>0?0:menu.count-1):(menu.selected+dx+menu.count)%menu.count;
        load_fx_choice(0,next);return;
    }
    if(knob.format==K_TIME_MODEL && k==A) {ui.panel=4;ui.device_choice=*knob.value;return;}
    if(knob.format==K_ECHO_DIV && dx) {
        int div=bound(*knob.value*6/100+dx,0,6);
        *knob.value=(div*100+5)/6;ui.dirty=1;return;
    }
    if(knob.format==K_INPUT) {
        SDL_UnlockAudioDevice(device);
        if(mic_on()) mic_close(); else if(!mic_open()) notice("Microphone unavailable");
        SDL_LockAudioDevice(device);return;
    }
    if(k==A && (knob.format==K_BOOL || knob.format==K_ECHO_CLOCK)) *knob.value^=1;
    else if(dx) {
        *knob.value=bound(*knob.value+dx,0,knob.max);
        if(instrument) mark_preset_edit(&song,selected_patch());
    }
    else return;
    ui.dirty=1;
}
