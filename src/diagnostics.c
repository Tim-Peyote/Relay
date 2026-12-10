#include "studio.h"
#include "curve_fx.h"
#include "live_surface.h"
#include "native_instruments.h"
#include "user_presets.h"
#include "library.h"
#include <math.h>
#include <alsa/asoundlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define PROVE(test)                                                                                     \
    do {                                                                                                \
        if (!(test)) {                                                                                  \
            fprintf(stderr, "Integration failed at %d: %s\n", __LINE__, #test);                         \
            return 0;                                                                                   \
        }                                                                                               \
    } while (0)
static Project a, b;
static int editor_checks(void) {
    new_empty_project(&a);
    new_session(&a, -1);
    for (int t = 0; t < TRACKS; t++)
        PROVE(!song.lane_name[t][0] && !strncmp(track_name(&song, t), "Track ", 6));
    input(Y);
    ui.clipaction = TRACK_NAME;
    input(A); input(A); input(RIGHT); input(A); input(START);
    PROVE(!strcmp(track_name(&song, 0), "AB") && ui.modal == CLIPMENU);
    ui.clipaction = CLIP_TRACK_PATCH;
    input(RIGHT);
    ui.clipaction = PATCH_COLOR;
    input(RIGHT);
    PROVE(song.track[0].patch == 1 && track_accent(&song, 0, 0, -1) == 1);
    ui.clipaction = TRACK_COLOR;
    input(RIGHT); input(RIGHT);
    PROVE(track_accent(&song, 0, 0, -1) == 2);
    ui.clipaction = CLIP_LENGTH;
    input(A); input(L); input(B);
    PROVE(!song.clip[0][0].length);
    input(A);
    PROVE(ui.length_draft == 16);
    input(R); input(R); input(R); input(A);
    Clip *clip = &song.clip[0][0];
    PROVE(clip->length == 64);
    clip->steps[63] = (Step){64, 98, 80, 100, 1, 0};
    input(B); input(X); input(MENU);input(MENU);
    for (int i = 0; i < 7; i++) input(L);
    input(A);
    PROVE(ui.modal == ROLL && clip->length == 1);
    input(MENU);input(MENU); input(R); input(R); input(R); input(A);
    PROVE(clip->length == 16);
    input(MENU);input(MENU); input(RIGHT); input(A);
    PROVE(clip->length == 17);
    input(MENU);input(MENU); input(R); input(R); input(R); input(A);
    PROVE(clip->length == 64 && clip->steps[63].note == 64);
    input(MENU);input(MENU);input(R);input(R);input(RIGHT);input(A);
    PROVE(clip->length==97);
    clip->steps[96]=(Step){67,102,90,100,1,0};
    song.chord[0][0][96][0]=71;song.lengths[0][0][96][1]=96;
    PROVE(save_slot(0,&song) && read_slot(0,&b) && b.clip[0][0].length==97 &&
          b.clip[0][0].steps[96].note==67 && b.chord[0][0][96][0]==71 && b.lengths[0][0][96][1]==96);
    set_pattern_length(64);
    input(B);
    song.rack[TRACKS][0].device = (Insert){COMP,46,68};
    song.rack[TRACKS][2].device.type=EQ_DEVICE; song.rack[TRACKS][2].eq[2] = (Band){72,21,36};
    song.kit[15] = 4; song.mono[3] = 1;
    PROVE(save_slot(0, &song) && read_slot(0, &b));
    PROVE(b.rack[TRACKS][0].device.type == COMP && b.rack[TRACKS][2].eq[2].gain == 21 && b.mono[3] && b.kit[15] == 4);
    PROVE(!strcmp(track_name(&b, 0), "AB") && b.instrument_color[1] == 1 &&
          b.track_color[0] == 2 && b.clip[0][0].length == 64 && b.track[0].patch == 1);
    unlink("projects/session-01.rly");
    song.track_color[0] = 0;
    song.track[0].free_mode = 1;
    clip->patch = 2;
    song.instrument_color[2] = 3;
    clip->steps[63].patch = 2;
    PROVE(track_accent(&song, 0, 0, -1) == 3 && track_accent(&song, 0, 0, 63) == 1);
    clip->steps[0].patch = 4;
    ui.modal = CLIPMENU; ui.clipaction = CLIP_PATCH;
    input(A);
    PROVE(ui.page == INSTRUMENT && selected_patch() == 2);
    input(B);
    ui.modal = CLIPMENU; ui.clipaction = CLIP_TRACK_PATCH;
    input(A);
    PROVE(ui.page == INSTRUMENT && selected_patch() == 1);
    input(B);
    clip->steps[0].patch = 0;
    Step note = {60, 99, 80, 100, 1, 0};
    for (int i = 0; i < 4; i++, note.note++)
        PROVE(overdub_note(&song, 0, 0, 0, note));
    PROVE(!overdub_note(&song, 0, 0, 0, note));
    note.note = 127;
    PROVE(!overdub_note(&song, 0, 0, 1, note) && valid(&song));
    clip->length = 17;
    song.clip[0][1].length = 5;
    song.bpm = 240;
    reset_transport(); scene_launch(0);
    float audio[1024];
    Meter m;
    for (int block = 0; block < 420; block++) {
        render(audio, 512); meters(&m);
        PROVE(m.position[0] == (int)((m.tick - 1) % 17) && m.position[1] == (int)((m.tick - 1) % 5));
    }
    clip->length=127;song.clip[0][1].length=128;
    reset_transport();scene_launch(0);
    for(int block=0;block<810;block++) {
        render(audio,512);meters(&m);
        PROVE(m.position[0]==(int)((m.tick-1)%127) && m.position[1]==(int)((m.tick-1)%128));
    }
    PROVE(m.tick>128);
    new_empty_project(&a);
    new_session(&a,-1);
    int prog=selected_patch();
    song.patch[prog].type=KIT;
    song.kit[prog]=2;
    song.clip[0][0].length=16;
    open_roll();
    for(int i=0;i<14;i++) input(UP);
    PROVE(ui.rollnote==56);
    input(A);
    PROVE(song.clip[0][0].steps[0].note==56);
    open_roll();
    PROVE(ui.rollnote==56);
    ui.modal=PADS;
    ui.kit_page=0;
    input(R); input(R);
    PROVE(pad_note(0)==35 && !strcmp(pad_drum_name(0),"Kick 2") && pad_note(5)==56);
    song.kit[prog]=4;
    PROVE(pad_note(1)==51 && !strcmp(pad_drum_name(1),"Ride"));
    input(L);
    PROVE(pad_note(3)==49);
    printf("PASS kit grid edit and recall of 707 cowbell, performance banks for 707 and 909.\n");
    printf("PASS track edits, file round trip, Free colors, pad chords and independent 17/5-step loops.\n");
    return 1;
}
static void run_frames(int frames) {
    float pcm[1024];
    while (frames > 0) {
        int n = frames < 512 ? frames : 512;
        render(pcm,n);
        frames -= n;
    }
}

/* With two dry tracks hard-panned, the master output exposes leakage even
   when a meter or the selected cell looks correct. */
static int isolated_output(int channel) {
    float stereo[1024];
    double energy[2]={0};
    for(int block=0;block<16;block++) {
        render(stereo,512);
        for(int i=0;i<1024;i++) energy[i&1]+=stereo[i]*stereo[i];
    }
    return energy[channel]>.01 && energy[1-channel]<energy[channel]*1e-6;
}

static int clip_stop_checks(void) {
    Meter m;
    blank(&a);
    a.bpm=120;
    a.swing=0;
    for(int s=0;s<SCENES;s++) {
        a.clip[s][0].length=7;
        a.clip[s][1].length=5;
        for(int t=0;t<2;t++)
            a.clip[s][t].steps[0]=(Step){48+t,110,95,100,2,0};
    }
    for(int q=0;q<3;q++) {
        a.quant=q;
        PROVE(new_session(&a,-1));
        ui.dirty=0;
        int steps=(int[]){1,4,16}[q],frames=6000*steps;
        scene_launch(0);run_frames(1);
        session_stop_clip();meters(&m);
        PROVE(ui.scene_col && m.queued[0]==-2);
        input(RIGHT);input(DOWN);input(DOWN);
        input(A);meters(&m);
        PROVE(ui.scene==2 && m.active[0]==0 && m.queued[0]==2);
        input(Y);input(DOWN);
        PROVE(ui.modal==CLIPMENU && ui.clipaction==CLIP_STOP);
        input(A);session_stop_clip();
        run_frames(frames-1);meters(&m);
        PROVE(ui.modal==NONE && m.active[0]==0 && m.queued[0]==-1 && m.active[1]==0);
        run_frames(1);meters(&m);
        PROVE(m.running && m.active[0]==-1 && m.queued[0]==-2 && m.position[0]==-1);
        PROVE(m.active[1]==0 && m.position[1]==steps%5);
        input(A);session_stop_clip();run_frames(frames);meters(&m);
        PROVE(m.active[0]==-1 && m.active[1]==0);
        input(A);input(A);meters(&m);PROVE(m.queued[0]==2);
        run_frames(frames);meters(&m);
        PROVE(m.active[0]==2 && m.position[0]==0 && !ui.dirty && !memcmp(&a,&song,sizeof a));
        run_frames(6000);meters(&m);PROVE(m.position[0]==1);
        input(A);input(A);meters(&m);PROVE(m.queued[0]==2);
        run_frames(6000*(steps>1?steps-1:1));meters(&m);
        PROVE(m.active[0]==2 && m.position[0]==0 && m.queued[0]==-2);
        clock_transport(0,0);session_stop_clip();meters(&m);
        PROVE(!m.running && m.active[0]==-1 && m.active[1]==0);
        clock_transport(1,0);meters(&m);
        PROVE(m.running && m.active[0]==-1);
        transport();
        ui.track=2;input(A);meters(&m);
        PROVE(!m.running && m.queued[2]==-2);
    }
    a.arrange=1;a.quant=2;a.order_length=2;
    PROVE(new_session(&a,-1));
    scene_launch(0);run_frames(1);input(RIGHT);session_stop_clip();
    run_frames(96000);meters(&m);
    PROVE(m.active[0]==-1 && m.active[1]==1);
    run_frames(96000);meters(&m);
    PROVE(m.active[0]==0 && m.active[1]==0);
    puts("PASS clip stop from a filled track: three launch grids, queued replacement, restart at step one, MIDI pause, and scene chain.");
    return 1;
}
static int legacy_fixture(Project *p,size_t end,const char *tag) {
    extern size_t legacy_layout(Project *,unsigned char *,size_t,int);
    unsigned char *data=malloc(end);if(!data) return 0;
    size_t n=legacy_layout(p,data,end,1);
    uint32_t hash=2166136261u;
    for(size_t i=0;i<n;i++) hash=(hash^data[i])*16777619u;
    FILE *f=fopen("legacy-check.rly","wb");
    int ok=f && fwrite(tag,1,8,f)==8 && fwrite(&hash,4,1,f)==1 && fwrite(data,1,n,f)==n;
    if(f && fclose(f)) ok=0;
    free(data);return ok;
}
static void open_effect_picker(void) {
    input(A);
    if(ui.panel==1) input(A);
}
static int studio_checks(void) {
    new_empty_project(&a);new_session(&a,-1);ui.track=3;
    /* 008 stored a fixed EQ after both inserts. Preserve that order on upgrade. */
    size_t legacy_size=offsetof(Project,preset_ref);
    a.track[3].ins[1]=(Insert){ECHO,32,45};a.track[3].eq[2].gain=24;
    PROVE(legacy_fixture(&a,legacy_size,"RELAY008"));
    PROVE(read_file("legacy-check.rly",&b));unlink("legacy-check.rly");
    PROVE(b.rack[3][1].device.type==ECHO && b.rack[3][2].device.type==EQ_DEVICE &&
          b.rack[3][2].eq[2].gain==24 && b.rack[0][2].device.type==BYPASS);
    /* 009 already contains the configurable rack; upgrading it must not re-run the 008 conversion. */
    a.rack[3][1].device=(Insert){FOLD,67,80};
    legacy_size=offsetof(Project,timbre);
    PROVE(legacy_fixture(&a,legacy_size,"RELAY009"));
    PROVE(read_file("legacy-check.rly",&b));unlink("legacy-check.rly");
    PROVE(b.rack[3][1].device.type==FOLD && !b.timbre[3].sub);
    load_preset(&a,3,14);mark_preset_edit(&a,3);
    a.timbre[3].fine=72;legacy_size=offsetof(Project,modulation);
    PROVE(legacy_fixture(&a,legacy_size,"RELAY010"));
    PROVE(read_file("legacy-check.rly",&b));unlink("legacy-check.rly");
    PROVE(b.timbre[3].fine==72 && patch_preset(&b,3)==14 && (b.preset_ref[3]&128) && !b.modulation[3].cutoff);
    legacy_size=offsetof(Project,rack_time);
    PROVE(legacy_fixture(&a,legacy_size,"RELAY011"));
    PROVE(read_file("legacy-check.rly",&b));unlink("legacy-check.rly");
    PROVE(!memcmp(&a,&b,legacy_size) && b.rack_time[3][0].echo==CLEAN_ECHO && b.bus_time[1].space==ROOM_SPACE);
    legacy_size=offsetof(Project,rack_dynamics);
    PROVE(legacy_fixture(&a,legacy_size,"RELAY012"));
    PROVE(read_file("legacy-check.rly",&b));unlink("legacy-check.rly");
    PROVE(!memcmp(&a,&b,legacy_size) && b.output_limiter.ceiling==231 && b.output_limiter.release==30 &&
          !b.output_limiter.input && !b.rack_dynamics[3][0].key && !b.bus_dynamics[2].attack);
    legacy_size=offsetof(Project,sample_edit);
    PROVE(legacy_fixture(&a,legacy_size,"RELAY013"));
    PROVE(read_file("legacy-check.rly",&b) && !memcmp(&a,&b,legacy_size) && !b.sample_edit[0].stereo &&
          b.sample_edit[0].tune==24 && b.sample_edit[0].loop_out==100);
    unlink("legacy-check.rly");
    studio_shortcut(MIXER); input(X);input(Y);input(A);input(UP);
    PROVE(song.track[3].mute && song.track[3].solo && song.track[3].pan==51);
    input(X);input(Y);studio_shortcut(SENDS);input(DOWN);input(DOWN);open_effect_picker();
    PROVE(ui.panel==2);
    ui.device_choice=CHORUS;
    input(A);PROVE(song.returns[2].type==CHORUS && ui.panel==1);
    Knob knobs[64];int n=studio_knobs(knobs);ui.param=n-2;input(RIGHT);
    PROVE(song.send_cd[3][0]==1);
    studio_shortcut(PROCESS);open_effect_picker();ui.device_choice=DRIVE;input(A);
    PROVE(song.rack[3][0].device.type==DRIVE);
    PROVE(studio_rows()==3 && studio_row_slot(1)==1);
    input(B);input(DOWN);open_effect_picker();ui.device_choice=LOWPASS;input(A);
    PROVE(song.rack[3][1].device.type==LOWPASS && studio_row_slot(2)==2);
    input(Y);PROVE(song.rack[3][1].device.type==DRIVE && ui.rack==0);
    studio_shortcut(MASTER);ui.rack=RACK_SLOTS+1;input(A);
    PROVE(ui.modal==PERFORM && !ui.fx_tab);
    const int keys[]={UP,RIGHT,DOWN,LEFT,X,Y};
    for(int i=0;i<6;i++) {input(keys[i]);PROVE(master_mode==i && master_y>0);input(keys[i]);PROVE(master_y==0);}
    input(SELECT);PROVE(ui.punch && ui.modal==PERFORM);
    live_axis(1,17);PROVE(master_x==50 && master_y==0);
    input(UP);live_axis(3,33);live_axis(4,7);input(X);PROVE(master_mode==4 && master_y>0);
    live_release(X);PROVE(master_mode==0 && master_x==33 && master_y==93);
    live_release(UP);PROVE(master_y==0 && master_x==50);
    input(SELECT);input(Y);input(A);master_x=73;master_y=48;input(SELECT);
    PROVE(song.pad_x[5]==73 && song.pad_y[5]==48);input(X);input(Y);input(Y);
    PROVE(master_y==48 && master_x==73);input(Y);
    puts("PASS six direct performance pads, momentary overlap/release, stick gate, previous live X/Y, toggle, project pad macros.");
    input(B);
    studio_shortcut(PROCESS);ui.rack=2;open_effect_picker();ui.device_choice=EQ_DEVICE;input(A);
    ui.param=1;input(RIGHT);ui.param=3;input(RIGHT);
    PROVE(song.rack[3][2].eq[1].gain==19 && song.rack[3][2].device.type==EQ_DEVICE);
    input(QUICK_SEND);ui.param=2;input(RIGHT);PROVE(song.send_cd[3][0]==2);
    input(A);PROVE(ui.page==SENDS && ui.rack==2);input(B);PROVE(ui.page==PROCESS && ui.rack==RACK_SLOTS && ui.param==2);
    studio_shortcut(PROCESS);open_effect_picker();ui.device_choice=ECHO;input(A);
    input(DOWN);input(A);PROVE(ui.panel==4);input(DOWN);input(A);
    PROVE(*current_time_fx().model==BUCKET_ECHO);
    int blend=edit_slot()->device.mix;
    input(DOWN);input(A);PROVE(ui.panel==3);input(A);
    PROVE(time_preset_index(current_time_fx())==0 && edit_slot()->device.mix==blend);
    PROVE(song.rack_time[3][0].echo_free);
    input(Y);PROVE(ui.rack==1 && time_preset_index(current_time_fx())==0 && *current_time_fx().model==BUCKET_ECHO);
    for(int bus=0;bus<4;bus++) {
        studio_shortcut(SENDS);ui.rack=bus;open_effect_picker();
        ui.device_choice=bus==0?REVERB_DEVICE:FXCOUNT;input(A);
        PROVE(current_time_fx().family==TIME_SPACE);
        input(DOWN);input(A);ui.device_choice=PLATE_SPACE;input(A);
        input(DOWN);input(A);input(DOWN);input(A);
        PROVE(*current_time_fx().model==PLATE_SPACE && time_preset_index(current_time_fx())==1);
    }
    for(int page=0;page<3;page++) {
        studio_shortcut((int[]){PROCESS,SENDS,MASTER}[page]);ui.rack=0;
        open_effect_picker();ui.device_choice=SHAPER_DEVICE;input(A);
        CreativeFx *fx=page==1?&song.bus_creative[0]:&song.rack_creative[page==2?TRACKS:ui.track][0];
        PROVE(ui.panel==1 && ui.param==1);
        for(int preset=0;preset<curve_preset_count();preset++) {
            input(A);PROVE(ui.panel==3);
            ui.device_choice=preset;input(A);
            PROVE(ui.panel==1 && curve_preset_index(fx)==preset);
        }
        fx->points[0]=17;PROVE(fx_choices(0).selected==-1);
        input(A);input(B);PROVE(fx->points[0]==17);
        input(RIGHT);PROVE(curve_preset_index(fx)==0);
        int val,lo,hi;PROVE(studio_slider(&val,&lo,&hi,1,6) && curve_preset_index(fx)==6);
    }
    puts("PASS shaper preset browser, custom curve, cancel, touch and all three rack types.");
    PROVE(write_file("time-check.rly",&song) && read_file("time-check.rly",&b) && !memcmp(&song,&b,sizeof b));
    unlink("time-check.rly");
    puts("PASS 011 migration, time effect menus, preset load, free echo time, slot reorder and project recall.");
    for(int pos=0;pos<ENGINES;pos++) {
        studio_shortcut(INSTRUMENT);ui.engine_cursor=pos;
        int id=selected_patch(), engine=engine_order[pos], ids[128], count=engine_presets(engine,ids);
        a=song;ui.dirty=0;input(X);
        PROVE(ui.instrument_open==PICK_ENGINE && !ui.dirty && !memcmp(&a,&song,sizeof a));
        input(A);PROVE(ui.instrument_open==EDIT_ENGINE && ui.rack>0 && song.patch[id].type==engine);
        a=song;ui.dirty=0;input(B);input(A);
        PROVE(ui.instrument_open==EDIT_ENGINE && !ui.dirty && !memcmp(&a,&song,sizeof a));
        input(Y);PROVE(ui.instrument_open==PICK_BANK);
        if(has_native_library(engine)) input(DOWN);
        input(A);input(DOWN);input(X);input(B);input(B);
        PROVE(ui.instrument_open==EDIT_ENGINE && !ui.dirty && !memcmp(&a,&song,sizeof a));
        input(Y);if(has_native_library(engine)) input(DOWN);input(A);
        PROVE(ui.instrument_open==PICK_PRESET && count>=(engine>=PCM_KEYS?2:18));
        int total_types=0,total_sounds=0,expected_types=0;int filtered[128],roles[ROLE_COUNT]={0};
        for(int i=0;i<count;i++) roles[preset_role(ids[i])]=1;
        for(int r=1;r<ROLE_COUNT;r++) expected_types+=roles[r];
        do {
            input(SELECT);
            if(ui.role) {
                int amount=shown_presets(engine,filtered);PROVE(amount>0 && amount<=count);
                for(int j=0;j<amount;j++) {
                    PROVE(preset_patch(filtered[j]).type==engine);
                    PROVE(ui.role==ROLE_CLASSICS ? preset_is_classic(filtered[j]) : preset_role(filtered[j])==ui.role);
                }
                if(ui.role==ROLE_CLASSICS) {PROVE(amount==4);}
                else {total_types++;total_sounds+=amount;}
            }
            PROVE(total_types<ROLE_COUNT);
        } while(ui.role);
        PROVE(total_types==expected_types && total_sounds==count);
        for(int i=0;i<count;i++) {
            ui.preset=i;input(A);
            PROVE(ui.instrument_open==EDIT_ENGINE && song.patch[id].type==engine && patch_preset(&song,id)==ids[i]);
            input(Y);if(has_native_library(engine)) input(DOWN);input(A);PROVE(ui.instrument_open==PICK_PRESET);
        }
        input(B);PROVE(ui.instrument_open==PICK_BANK);input(B);PROVE(ui.instrument_open==EDIT_ENGINE);input(B);
        PROVE(ui.instrument_open==PICK_ENGINE);
    }
    /* Walk from an unrelated sound into the bundled Roland library, then
       through cancellation, real file selection and a project round-trip. */
    studio_shortcut(INSTRUMENT);
    for(int pos=0;pos<ENGINES;pos++) if(engine_order[pos]==JP8000) ui.engine_cursor=pos;
    input(A);input(Y);input(A);PROVE(ui.modal==FILES && browse_sd==3 && nentries==3);
    input(A);PROVE(ui.modal==BANK_PROGRAMS && instrument_bank.count==128);
    input(B);input(B);PROVE(ui.modal==NONE && ui.instrument_open==PICK_BANK);
    input(A);input(A);input(DOWN);input(A);
    int native_id=selected_patch();
    PROVE(ui.modal==NONE && song.patch[native_id].type==JP8000 && !strcmp(song.sound[native_id].osc[0].native.name,native_patch_name(&song,native_id)));
    PROVE(write_file("native-check.rly",&song) && read_file("native-check.rly",&a));
    PROVE(!memcmp(&a.sound[native_id],&song.sound[native_id],sizeof(Sound)));unlink("native-check.rly");
    input(Y);input(A);PROVE(ui.modal==BANK_PROGRAMS && instrument_bank_row==1);
    input(B);PROVE(ui.modal==FILES);input(B);PROVE(ui.modal==NONE && ui.instrument_open==PICK_BANK);
    input(B);PROVE(ui.instrument_open==EDIT_ENGINE);input(B);PROVE(ui.instrument_open==PICK_ENGINE);
    for(int pos=0;pos<ENGINES;pos++) if(engine_order[pos]==BASS303) ui.engine_cursor=pos;
    input(A);input(Y);input(A);PROVE(ui.modal==FILES && nentries==3);
    int panel_count=0;
    for(int bank=0;bank<nentries;bank++) {
        entry_index=bank;input(A);PROVE(ui.modal==BANK_PROGRAMS);
        for(int i=0;i<instrument_bank.count;i++) {
            BankProgram *v=&instrument_bank.programs[i];
            PROVE(v->model==BANK_TB303 && native_apply(&a,native_id,v) && valid(&a));
            PROVE(a.articulation[native_id].acid_wave==v->bytes[1] && a.patch[native_id].cutoff==v->bytes[2] &&
                  a.patch[native_id].resonance==v->bytes[3] && a.bank[native_id].contour==v->bytes[4] &&
                  a.patch[native_id].decay==v->bytes[5] && a.articulation[native_id].acid_accent==v->bytes[6]);
        }
        panel_count+=instrument_bank.count;
        input(B);PROVE(ui.modal==FILES && entry_index==bank);
    }
    PROVE(panel_count==28);input(B);input(B);input(B);PROVE(ui.modal==NONE && ui.instrument_open==PICK_ENGINE);
    if(access("banks/M1/M1 Factory Preload.syx",R_OK)==0) {
        for(int pos=0;pos<ENGINES;pos++) if(engine_order[pos]==PCM_KEYS) ui.engine_cursor=pos;
        input(A);input(Y);input(A);
        if(ui.modal==BANK_PROGRAMS) {
            PROVE(ui.single_bank && instrument_bank.count>0);
            input(B);PROVE(ui.modal==NONE && ui.instrument_open==PICK_BANK);
        } else {PROVE(ui.modal==FILES && nentries>1);input(B);}
    }
    puts("PASS instrument bank navigation and all 28 TB-303 panel settings.");
    studio_shortcut(INSTRUMENT);ui.engine_cursor=6;input(A);input(Y);input(A);ui.preset=17;input(A);
    int sound_id=selected_patch();
    song.sound[sound_id].osc[0].frames=1;
    song.sound[sound_id].osc[0].pcm[0][12][1]=46;
    song.modulation[sound_id]=(VoiceMod){53,2,72,34,48};
    input(MENU);PROVE(ui.modal==RENAME);
    strcpy(ui.editname,"QA wave");input(START);
    PROVE(ui.modal==NONE && ui.user_bank && user_count()==1 && user_model() &&
          !strcmp(song.user_sound[sound_id],"QA wave"));
    input(Y);input(START);PROVE(ui.modal==REPLACE_SOUND);input(B);input(B);
    song.sound[sound_id].osc[0].frames=0;song.modulation[sound_id].amplitude=0;
    input(X);PROVE(!song.sound[sound_id].osc[0].frames && !song.modulation[sound_id].amplitude);
    input(A);PROVE(song.sound[sound_id].osc[0].frames==1 && song.sound[sound_id].osc[0].pcm[0][12][1]==46 &&
        song.modulation[sound_id].amplitude==34);
    song.modulation[sound_id].cutoff=37;input(Y);input(A);input(Y);input(START);input(A);
    PROVE(ui.modal==NONE && user_count()==1 && user_model()->modulation[0].cutoff==37);
    input(MENU);input(B);PROVE(user_count()==1);input(MENU);input(A);PROVE(!user_count());
    PROVE(song.sound[sound_id].osc[0].frames==1);
    rmdir("presets/09");
    uint8_t legacy_pins[256]={[0]=1};
    FILE *old_pins=fopen("presets/favorites.bin","wb");
    PROVE(old_pins && fwrite(legacy_pins,1,sizeof legacy_pins,old_pins)==sizeof legacy_pins);
    PROVE(!fclose(old_pins));read_pins();PROVE(preset_pinned(0));
    input(LEFT);int order[128];int bank_size=engine_presets(VECTOR,order);ui.preset=bank_size-1;
    int favorite=order[bank_size-1];PROVE(favorite>255);input(MENU);read_pins();browser_presets(VECTOR,order);
    PROVE(order[0]==favorite && preset_pinned(favorite) && preset_pinned(0) && ui.preset==0);
    input(MENU);PROVE(!preset_pinned(favorite));unlink("presets/favorites.bin");read_pins();rmdir("presets");
    load_preset(&song,0,254);load_preset(&song,1,255);load_preset(&song,2,favorite);
    mark_preset_edit(&song,2);
    PROVE(write_file("factory-id.rly",&song) && read_file("factory-id.rly",&b) &&
          patch_preset(&b,0)==254 && patch_preset(&b,1)==255 && patch_preset(&b,2)==favorite &&
          (b.preset_ref[2]&128));
    unlink("factory-id.rly");
    puts("PASS user preset save, indexed load, audible preview path, overwrite, cancel, delete and embedded wavetable.");
    studio_shortcut(INSTRUMENT);ui.engine_cursor=1;input(A);
    PROVE(song.patch[selected_patch()].type==LADDER && song.mono[selected_patch()]);
    PROVE(save_slot(0,&song) && read_slot(0,&b) && !memcmp(&b,&song,sizeof b));
    unlink("projects/session-01.rly");
    blank(&a);a.bpm=120;
    for(int t=0;t<2;t++) {
        a.track[t].level=100;a.track[t].pan=50; a.track[t].patch=0;
        a.clip[0][t].length=1; a.clip[0][t].steps[0]=(Step){60+7*t,110,100,100,1,0};
    }
    a.patch[0].type=ANALOG;new_session(&a,-1);ui.track=0;ui.scene=0;
    scene_launch(0);run_frames(9000);Meter m;meters(&m);PROVE(m.channels[0].level>.01 && m.channels[1].level>.01);
    session_clip_switch(2);run_frames(48000);meters(&m);PROVE(m.channels[0].level>.01 && m.channels[1].level<.005 && m.running);
    session_clip_switch(2);session_clip_switch(1);run_frames(48000);meters(&m);
    PROVE(m.channels[1].level>.01 && m.channels[0].level<.005 && m.active[0]==0);
    studio_shortcut(INSTRUMENT);ui.engine_cursor=4;ui.dirty=0;
    input(DOWN);input(X);run_frames(512);input(B);meters(&m);
    PROVE(!ui.dirty && m.running && m.active[0]==0 && song.patch[0].type==ANALOG);
    blank(&a);a.bpm=120;a.arrange=1;a.order_length=2;
    for(int t=0;t<2;t++) {
        a.track[t].patch=0;a.track[t].level=90;a.track[t].pan=t*100;
        for(int sc=0;sc<3;sc++) {
            Clip *c=&a.clip[sc][t];c->length=2;
            c->steps[0]=c->steps[1]=(Step){48+12*t+sc,105,85,100,1,0};
        }
    }
    a.patch[0].type=ANALOG;
    new_session(&a,-1);transport();run_frames(13000);
    ui.track=0;ui.scene=2;ui.modal=CLIPMENU;ui.clipaction=CLIP_SOLO;input(A);
    run_frames(12000);meters(&m);
    PROVE(m.active[0]==2 && isolated_output(0));
    run_frames(96000);meters(&m);
    PROVE(m.order_pos==1 && m.active[0]==2 && isolated_output(0));
    session_clip_switch(2);run_frames(12000);meters(&m);
    PROVE(m.active[0]==1);
    studio_shortcut(MIXER);input(Y);run_frames(12000);PROVE(isolated_output(0));
    input(RIGHT);input(Y);run_frames(12000);
    PROVE(!song.track[0].solo && song.track[1].solo && isolated_output(1));
    input(Y);run_frames(12000);
    PROVE(!song.track[1].solo && !isolated_output(0) && !isolated_output(1));
    input(Y);input(X);run_frames(48000);
    PROVE(song.track[1].mute && !song.track[1].solo && isolated_output(0));
    ui.track=0;ui.scene=2;session_clip_switch(2);session_clip_switch(1);
    PROVE(song.clip_state[2][0]==1);
    song.clip_state[SCENES-1][TRACKS-1]=3;
    song.track[TRACKS-1].mute=1;
    int pan=song.track[1].pan,volume=song.track[0].level;
    input(RESET_MIX_SWITCHES);run_frames(12000);meters(&m);
    PROVE(m.running && !isolated_output(0) && !isolated_output(1));
    PROVE(song.track[1].pan==pan && song.track[0].level==volume);
    for(int t=0;t<TRACKS;t++) {
        PROVE(!song.track[t].mute && !song.track[t].solo);
        for(int s=0;s<SCENES;s++) PROVE(!song.clip_state[s][t]);
    }
    puts("PASS mute during solo and full mix reset without transport interruption.");
    puts("PASS inactive clip solo, chain isolation and resume, exclusive mixer solo on stereo output.");
    puts("PASS engine browsing during transport, every factory preset in its instrument bank, and 009 rack migration.");
    puts("PASS 008 migration, optional EQ, track send navigation, engine-only selection and per-engine preset banks.");
    puts("PASS mixer controls, insert device picker and reorder, return routing, six direct pads, presets, file round trip and clip mute/solo during playback.");
    return 1;
}
static int tracker_checks(void) {
    new_empty_project(&a);
    a.patch[0].type=ANALOG;
    a.patch[1].type=KIT;a.kit[1]=3;
    a.patch[2].type=SAMPLE;a.sample_edit[2].mode=SAMPLE_SLICES;
    a.sample_edit[2].slices=2;a.sample_opts[2].root=72;
    a.clip[0][0].length=16;
    a.clip[0][0].steps[0]=(Step){60,96,53,78,2,0};
    a.chord[0][0][0][0]=64;a.chord[0][0][0][2]=67;
    a.chord_velocity[0][0][0][0]=71;a.lengths[0][0][0][1]=5;
    new_session(&a,-1);
    input(R);PROVE(ui.page==INSTRUMENT);
    input(L);PROVE(ui.page==SESSION);
    input(X);ui.rollnote=64;input(MENU);
    PROVE(ui.modal==STEP_DETAIL && ui.length_return==ROLL);
    input(RIGHT);PROVE(song.chord_velocity[0][0][0][0]==72 && song.clip[0][0].steps[0].vel==96);
    input(LEFT);input(B);PROVE(ui.modal==ROLL && ui.row==0 && ui.rollnote==64);
    input(X);
    PROVE(ui.page==SESSION && ui.modal==TRACKER && tracker_voice(0)==1);
    input(RIGHT);input(A);input(RIGHT);input(A);
    PROVE(song.chord_velocity[0][0][0][0]==72 && song.clip[0][0].steps[0].vel==96);
    input(RIGHT);input(A);input(RIGHT);input(A);
    PROVE(song.lengths[0][0][0][1]==6 && !song.lengths[0][0][0][0]);
    input(SELECT);PROVE(tracker_voice(0)==3);
    input(LEFT);input(A);input(RIGHT);input(A);
    PROVE(song.chord_velocity[0][0][0][2]==97);
    input(SELECT);input(A);input(LEFT);input(A);
    PROVE(song.clip[0][0].steps[0].vel==95 && song.chord_velocity[0][0][0][2]==97);
    input(MENU);PROVE(ui.modal==STEP_DETAIL);
    PROVE(song.clip[0][0].steps[0].gate==53 && song.clip[0][0].steps[0].chance==78);
    input(B);input(B);PROVE(ui.modal==ROLL && ui.rollnote==60);
    song.track[0].free_mode=1;song.clip[0][0].patch=1;
    song.clip[0][0].steps[1]=(Step){56,103,63,100,1,0};
    song.clip[0][0].steps[2]=(Step){75,90,90,100,1,3};
    ui.row=1;ui.rollnote=56;input(X);char label[64];
    int patch=selected_patch();
    tracker_note_text(patch,56,label,sizeof label);
    PROVE(patch==1 && !strcmp(label,"Cowbell") && tracker_uses_repeat(patch));
    input(A);input(RIGHT);input(A);
    PROVE(song.clip[0][0].steps[1].note==62);
    input(DOWN);patch=selected_patch();
    tracker_note_text(patch,75,label,sizeof label);
    PROVE(patch==2 && !strcmp(label,"Slice 04") && tracker_uses_repeat(patch));
    input(A);input(UP);input(RIGHT);input(A);
    PROVE(song.clip[0][0].steps[2].note==79);
    input(RIGHT);input(RIGHT);input(A);input(RIGHT);input(A);
    PROVE(song.clip[0][0].steps[2].repeat==2);
    input(DOWN);input(A);input(A);
    PROVE(song.clip[0][0].steps[3].note==36);
    song.track[0].free_mode=0;song.track[0].patch=2;
    input(DOWN);input(A);input(A);
    PROVE(song.clip[0][0].steps[4].note==72);
    song.sample_opts[2].root=119;
    PROVE(tracker_note(2,119,1,1)==120);
    puts("PASS adaptive STEP: piano-roll note focus, per-note length/velocity, drum voices, slices and Free overrides.");
    return 1;
}
static int micro_checks(void) {
    new_empty_project(&a);
    a.bpm = 120; a.swing = 0;
    a.patch[0].type = ANALOG;
    new_session(&a,-1); ui.dirty = 0;
    input(X); input(RIGHT); input(B);
    PROVE(!ui.dirty && !song.clip[0][0].length);
    input(X); input(MENU);
    PROVE(ui.modal == STEP_DETAIL);
    input(A); input(RIGHT);
    int row = ui.row;
    Clip *clip = &song.clip[0][0];
    PROVE(clip->length == 16 && clip->steps[row].vel == 97);
    song.chord[0][0][row][0] = 67;
    song.chord_velocity[0][0][row][0]=25;
    song.lengths[0][0][row][1] = 5;
    ui.step_field = 4;
    for (int i=0;i<12;i++) input(RIGHT);
    input(Y); input(R); input(SELECT);
    PROVE(song.timing[0][0][row+1] == 12 && song.lengths[0][0][row+1][1] == 5);
    ui.step_field = 6; input(RIGHT);
    PROVE(clip->steps[row+2].note && !clip->steps[row+1].note && song.chord[0][0][row+2][0] == 67);
    input(X); input(A);
    PROVE(!clip->steps[row+2].note && song.timing[0][0][row+3] == 12);
    input(DOWN); input(A); PROVE(song.chord[0][0][row+3][0] == 68);
    input(DOWN); input(A); PROVE(clip->length == 32 && song.chord[0][0][row+19][0]==68);
    undo_edit(); undo_edit(); undo_edit();
    PROVE(clip->length == 16 && song.chord[0][0][row+2][0] == 67 && song.timing[0][0][row+2]==12 && song.chord_velocity[0][0][row+2][0]==25);
    song.filter_mode[0]=2;
    PROVE(save_slot(0,&song) && read_slot(0,&b) && !memcmp(&b,&song,sizeof b));
    clear_performance(&b); PROVE(!b.timing[0][0][row+2] && b.filter_mode[0]==2);
    unlink("projects/session-01.rly");
    ui.modal = NONE; ui.page = CHAIN; ui.field=4; ui.order=0;
    song.order_length=2; song.order[0]=3; song.order[1]=7; song.bars[0]=4;
    input(A);
    PROVE(song.order_length==3 && ui.order==1 && song.order[1]==3 && song.bars[1]==4 && song.order[2]==7);
    ui.field=5; input(A); PROVE(song.order_length==2 && song.order[1]==7);
    song.arrange=1; song.order[0]=0; song.order[1]=1; song.bars[0]=1;
    reset_transport(); transport(); run_frames(96001);
    Meter chain; meters(&chain); PROVE(chain.order_pos==1);
    ui.order=0; ui.field=4; input(A); meters(&chain); PROVE(chain.order_pos==2);
    ui.order=0; ui.field=5; input(A); meters(&chain); PROVE(chain.order_pos==1);
    int keep_bars=song.bars[1];ui.order=1;ui.field=CHAIN_EARLIER;input(A);meters(&chain);
    PROVE(chain.order_pos==0 && ui.order==0 && song.order[0]==1 && song.bars[0]==keep_bars);
    ui.field=CHAIN_LATER;input(A);meters(&chain);PROVE(chain.order_pos==1 && song.order[1]==1);
    ui.scene=5;ui.field=CHAIN_INSERT;input(A);meters(&chain);
    PROVE(chain.order_pos==1 && ui.order==2 && song.order[2]==5 && song.bars[2]==1);
    ui.field=CHAIN_BARS;input(RIGHT);PROVE(song.bars[2]==2);
    ui.field=CHAIN_LATER;ui.dirty=0;input(A);PROVE(!ui.dirty && ui.order==2);
    PROVE(write_file("sequence-check.rly",&song) && read_file("sequence-check.rly",&b) &&
        !memcmp(b.order,song.order,sizeof b.order) && !memcmp(b.bars,song.bars,sizeof b.bars));
    unlink("sequence-check.rly");
    ui.field=CHAIN_LENGTH;input(LEFT);input(LEFT);meters(&chain);
    PROVE(song.order_length==1 && ui.order==0 && chain.order_pos==0);
    run_frames(96000);meters(&chain);PROVE(chain.order_pos==0);
    puts("PASS sequence positions, scene insertion, bar counts, live reordering and project recall.");
    new_session(&a,-1);
    clip = &song.clip[0][0]; clip->length = 8;
    clip->steps[0] = (Step){60,96,80,100,2,0}; song.chord[0][0][0][0]=67;
    song.timing[0][0][0]=12;
    reset_transport(); scene_launch(0); run_frames(3000);
    Meter m; meters(&m); PROVE(m.voices==0);
    run_frames(1); meters(&m); PROVE(m.voices==2);
    run_frames(1500); meters(&m); PROVE(m.voices==4);

    new_session(&a,-1);
    song.patch[0].attack=song.patch[0].release=0;
    song.patch[0].sustain=100;
    clip=&song.clip[0][0];clip->length=8;
    clip->steps[0]=(Step){60,96,100,100,1,0};
    song.timing[0][0][0]=22;
    reset_transport();scene_launch(0);run_frames(5500);
    meters(&m);PROVE(!m.voices);
    run_frames(4500);meters(&m);PROVE(m.voices==1);
    run_frames(5000);meters(&m);PROVE(!m.voices);
    memset(clip->steps,0,sizeof clip->steps);
    memset(song.chord[0][0],0,sizeof song.chord[0][0]);
    reset_transport(); scene_launch(0); run_frames(1500);
    PROVE(record_midi_event(0,0,60,110) && record_midi_event(0,0,67,95));
    run_frames(12000); PROVE(record_midi_event(0,-1,67,0));
    run_frames(6000); PROVE(record_midi_event(0,-1,60,0));
    PROVE(song.clip[0][0].steps[0].vel==110 && song.chord_velocity[0][0][0][0]==95);
    PROVE(song.timing[0][0][0]==6 && song.lengths[0][0][0][0]==3 && song.lengths[0][0][0][1]==2);
    PROVE(!record_midi_event(0,0,127,98));
    puts("PASS microtiming at sample 3000, chord ratchet at 4500, MIDI chord lengths 3/2, step edits, transforms, undo, chain, project round trip.");
    return 1;
}
static int library_navigation_checks(void) {
    new_empty_project(&a);
    strcpy(a.name, "Duplicate");
    a.bpm = 112;
    PROVE(save_slot(0, &a));
    b = a;
    b.bpm = 134;
    b.clip[SCENES-1][TRACKS-1].length=16;
    PROVE(save_slot(1, &b));
    new_session(&b, 1);
    scene_launch(0);
    float pcm[1024];
    render(pcm,512);
    PROVE(deck_cue(&b, 1));
    stage_home();
    PROVE(library_patterns[0].clips==0 && library_patterns[1].clips==1 &&
          library_patterns[1].tracks[SCENES-1]==(1u<<(TRACKS-1)));
    PROVE(ui.homepos == 2 && library_bpm[0] == 112 && library_bpm[1] == 134);
    input(X); input(B);
    PROVE(ui.modal == HOME && slot_exists(1));
    input(X); input(A);
    PROVE(ui.modal==HOME && !slot_exists(1) && slot_exists(0) && ui.library_only && !ui.dirty);
    PROVE(project_count==1 && ui.loadedslot==-1 && !deck_state() && !deck_previous());
    render(pcm,512);for(int i=0;i<1024;i++) PROVE(pcm[i]==0);
    Meter m;meters(&m);PROVE(!m.running);
    input(START);input(MENU);input(QUICK_MIX);input(Y);PROVE(ui.modal==HOME && !deck_state());
    input(B);PROVE(ui.modal==EXIT_APP);input(B);PROVE(ui.modal==HOME);
    PROVE(home_demo_index()==1+project_count+has_drafts);
    PROVE(mkdir("projects/deleted",0755)==0);
    PROVE(write_file("projects/deleted/Legacy.rly",&b));
    PROVE(save_slot(1,&b));
    stage_home();ui.homepos=2;
    input(A);PROVE(ui.modal==NONE && !ui.library_only && ui.loadedslot==1);
    stage_home();input(UP);input(X);input(A);input(B);
    PROVE(!slot_exists(0) && ui.modal==NONE && ui.loadedslot==1 && song.bpm==134);
    ui.dirty=1;song.bpm=143;
    stage_home();input(X);input(A);
    PROVE(!project_count && !has_drafts && ui.library_only && !ui.dirty && !slot_exists(1));
    b.bpm=143;start_live_draft(&b,-1);PROVE(finish_live_draft());stage_home();
    PROVE(has_drafts);
    PROVE(available_slot()==0);
    input(B);input(A);PROVE(ui.quit && !slot_exists(0));ui.quit=0;ui.modal=HOME;
    input(A);PROVE(ui.homecat==1 && ui.homepos==0);input(B);
    input(DOWN);input(A);PROVE(ui.modal==FILES && browse_kind==BROWSE_DRAFT);
    int saved=-1;
    for(int i=0;i<nentries;i++) if(strstr(entries[i].name,"Duplicate")) saved=i;
    PROVE(saved>=0);entry_index=saved;
    input(X);PROVE(ui.modal==DELETE_DRAFT);input(B);PROVE(ui.modal==FILES && entry_index==saved);
    input(A);PROVE(!ui.library_only && ui.dirty && song.bpm==143);
    request_exit();input(A);PROVE(ui.modal==RENAME && ui.rename_kind==NAME_SAVE_EXIT);
    input(B);input(B);PROVE(!ui.quit && ui.modal==NONE);
    request_exit();input(A);input(START);
    PROVE(ui.quit && !ui.dirty && ui.loadedslot==0 && read_slot(0,&a) && a.bpm==143);
    ui.quit=0;
    stage_home();open_files(BROWSE_DRAFT);
    PROVE(nentries==1 && has_drafts);
    char draft_path[512];PROVE(browser_path(draft_path,sizeof draft_path));
    input(X);input(A);PROVE(ui.modal==HOME && !has_drafts && access(draft_path,F_OK));
    PROVE(read_slot(0,&a) && a.bpm==143 && read_file("projects/deleted/Legacy.rly",&b));
    unlink("projects/deleted/Legacy.rly");
    rmdir("projects/drafts");
    ui.quit = 0; ui.dirty = 1; song.bpm = 144;
    request_exit(); input(A);
    PROVE(ui.quit && read_slot(0, &a) && a.bpm == 144);
    ui.quit = 0; ui.dirty = 1; song.bpm = 128;
    request_exit(); input(X);
    PROVE(ui.quit && read_slot(0, &a) && a.bpm == 144);
    ui.quit = 0; ui.dirty = 0; ui.modal = NONE;
    request_exit(); input(B);
    PROVE(!ui.quit && ui.modal == NONE);
    unlink("projects/session-01.rly"); unlink("projects/session-02.rly");
    unlink("projects/last-slot"); rmdir("projects/deleted");
    printf("PASS active/inactive and last project deletion, silent closed deck, B exits, direct draft deletion, legacy trash preservation and save/exit.\n");
    return 1;
}
static int midi_transport_checks(void) {
    new_empty_project(&a);
    a.clip[0][0].length = 17; a.midi_sync = 1;
    new_session(&a,-1);
    float pcm[1024];
    Meter before, after;
    midi_clock(SND_SEQ_EVENT_START);
    for (int i=0; i<35; i++) render(pcm,512);
    meters(&before);
    PROVE(before.tick > 2);
    midi_clock(SND_SEQ_EVENT_STOP);
    for (int i=0; i<60; i++) render(pcm,512);
    meters(&after);
    PROVE(!after.running && after.tick == before.tick && after.position[0] == before.position[0]);
    midi_clock(SND_SEQ_EVENT_CONTINUE);
    render(pcm,1); meters(&after);
    PROVE(after.running && after.tick == before.tick && after.position[0] == before.position[0]);
    for (int i=0; i<25; i++) render(pcm,512);
    meters(&after); PROVE(after.tick > before.tick);
    midi_clock(SND_SEQ_EVENT_START);
    render(pcm,1); meters(&after);
    PROVE(after.running && after.tick == 1 && after.position[0] == 0);
    PROVE(deck_cue(&a, -1)); deck_go(1);
    for (int i=0;i<900 && deck_percent()<20;i++) { render(pcm,512); deck_sync(); }
    int percent = deck_percent();
    PROVE(deck_state()==3 && percent>=20);
    midi_clock(SND_SEQ_EVENT_STOP);
    for (int i=0;i<42;i++) render(pcm,512);
    PROVE(deck_percent()==percent);
    midi_clock(SND_SEQ_EVENT_CONTINUE);
    for (int i=0;i<42;i++) render(pcm,512);
    PROVE(deck_percent()>percent);
    reset_transport();
    PROVE(deck_cue(&a,-1));deck_go(1);render(pcm,512);
    meters(&before);PROVE(before.running && before.tick==0 && deck_state()==3);
    midi_clock(SND_SEQ_EVENT_STOP);render(pcm,512);meters(&after);PROVE(!after.running);
    midi_clock(SND_SEQ_EVENT_CONTINUE);render(pcm,512);meters(&after);
    PROVE(after.running && after.tick==0);
    transport();render(pcm,512);meters(&after);PROVE(!after.running && !deck_state());
    printf("PASS MIDI Start, Stop, Continue, restart at step one and pause during crossfade.\n");
    return 1;
}
static int midi_live_checks(void) {
    new_empty_project(&a);
    a.bpm=120;a.quant=0;a.track[0].free_mode=1;
    for(int scene=0;scene<2;scene++) {
        a.clip[scene][0].length=16;a.clip[scene][0].patch=3+scene;
        Patch *p=&a.patch[3+scene];p->type=ANALOG;
        p->attack=p->release=0;p->sustain=100;
    }
    new_session(&a,-1);scene_launch(0);run_frames(1);
    midi_note(0,60,100);PROVE(record_midi_event(0,0,60,100));
    midi_cc(0,64,127);
    run_frames(6000);
    midi_note(0,60,0);PROVE(!record_midi_event(0,-1,60,0));
    launch(0,1);run_frames(12000);
    Meter m;meters(&m);
    PROVE(m.active[0]==1 && m.voices==1 && midi_patch(0)==4);
    midi_cc(0,74,127);PROVE(song.patch[4].cutoff==100 && song.patch[0].cutoff==a.patch[0].cutoff);
    PROVE(save_live_session(14,"Pedal test")==SAVE_CLEAN && read_slot(14,&b));
    PROVE(b.lengths[0][0][0][0]==3 && !strcmp(b.name,"Pedal test"));
    midi_cc(1,64,0);run_frames(6000);meters(&m);PROVE(m.voices==1);
    midi_cc(0,64,0);run_frames(8000);meters(&m);
    PROVE(!m.voices && song.lengths[0][0][0][0]==4 && ui.dirty);
    /* A physical key held without a pedal also survives the next clip launch. */
    song.clip[2][0].length=16;song.clip[2][0].patch=3;
    midi_note(0,64,110);launch(0,2);run_frames(10000);meters(&m);PROVE(m.voices==1);
    midi_cc(0,64,127);midi_cc(0,123,0);run_frames(6000);meters(&m);PROVE(m.voices==1);
    midi_cc(0,121,0);run_frames(8000);meters(&m);PROVE(!m.voices);
    midi_note(0,67,105);run_frames(256);midi_cc(0,120,0);run_frames(1);meters(&m);PROVE(!m.voices);
    PROVE(record_midi_event(0,2,67,96));
    run_frames(12000);PROVE(save_live_session(14,NULL)==SAVE_CLEAN);
    run_frames(12000);clock_transport(0,0);deck_sync();PROVE(ui.dirty);
    PROVE(save_live_session(14,NULL)==SAVE_CLEAN && read_slot(14,&b));
    meters(&m);PROVE(!m.running);
    unlink("projects/session-15.rly");unlink("projects/last-slot");
    puts("PASS MIDI key and pedal across scene launches, channel-specific CC64/74/120/121/123, held take saved at step 3 and released at step 4.");
    return 1;
}

static int emit_test_notes(void *channel) {
    int track=*(const int *)channel;
    for(int i=0;i<80;i++) midi_emit(track,36+i,96);
    return 0;
}

typedef struct {snd_seq_t *peer; SDL_atomic_t done; int ok; double worst,interval;} OutputTiming;
static int timed_notes(void *arg) {
    OutputTiming *test=arg;
    Uint64 hz=SDL_GetPerformanceFrequency(),prev_tx=0,prev_rx=0;
    int count=0;
    for(int i=0;i<64;i++) {
        Uint64 start=SDL_GetPerformanceCounter();
        midi_emit(0,36+i,80);
        snd_seq_event_t *e;
        int got=0;
        while(!got && SDL_GetPerformanceCounter()-start<hz/4) {
            if(snd_seq_event_input(test->peer,&e)>=0) got=e->type==SND_SEQ_EVENT_NOTEON && e->data.note.note==36+i;
            else SDL_Delay(1);
        }
        if(!got) break;
        Uint64 now=SDL_GetPerformanceCounter();
        test->worst=fmax(test->worst,1000.*(now-start)/hz);
        if(i) test->interval=fmax(test->interval,1000.*fabs((double)(now-prev_rx)-(double)(start-prev_tx))/hz);
        prev_rx=now;prev_tx=start;count++;
        SDL_Delay(7);
    }
    test->ok=count==64;SDL_AtomicSet(&test->done,1);return 0;
}

/* Measure the output of the actual ALSA input path. A quarter second separates
   the two fundamentals in the chord and averages away the control ramps. */
static float expression_audio[2*12000];
static void sample_expression(void) {
    run_frames(2048);
    render(expression_audio,12000);
}
static double expression_amplitude(double hz) {
    double re=0,im=0;
    for(int i=0;i<12000;i++) {
        double phase=6.283185307179586*hz*i/SR;
        re+=expression_audio[2*i]*cos(phase);
        im+=expression_audio[2*i]*sin(phase);
    }
    return hypot(re,im)/6000;
}
static int send_expression(snd_seq_t *peer,snd_seq_event_t *event) {
    if(snd_seq_event_output_direct(peer,event)<0) return 0;
    midi_poll();return 1;
}
static int expression_checks(snd_seq_t *peer,snd_seq_event_t *event) {
    Project *test=&b;
    blank(test);test->patch[0]=(Patch){.type=WAVE,.sustain=100,.cutoff=95};
    test->track[0].patch=test->track[1].patch=0;
    for(int t=0;t<2;t++) {
        test->track[t].level=60;test->track[t].pan=50;
        test->track[t].aux[0]=test->track[t].aux[1]=0;
    }
    test->expression[0]=(ExpressionMap){12,EXPR_LEVEL,0,EXPR_LEVEL,0};
    PROVE(new_session(test,-1));ui.dirty=0;
    snd_seq_ev_set_noteon(event,0,57,96);PROVE(send_expression(peer,event));
    snd_seq_ev_set_noteon(event,0,64,96);PROVE(send_expression(peer,event));
    sample_expression();
    double root=expression_amplitude(220),third=expression_amplitude(329.62756);
    PROVE(root>.008 && third>.008);
    snd_seq_ev_set_keypress(event,0,57,127);PROVE(send_expression(peer,event));
    sample_expression();
    PROVE(expression_amplitude(220)<root*.025 && expression_amplitude(329.62756)>third*.96);
    snd_seq_ev_set_chanpress(event,0,127);PROVE(send_expression(peer,event));
    sample_expression();PROVE(expression_amplitude(329.62756)<third*.025);
    snd_seq_ev_set_controller(event,0,121,0);PROVE(send_expression(peer,event));
    sample_expression();PROVE(expression_amplitude(220)>root*.96 && expression_amplitude(329.62756)>third*.96);
    snd_seq_ev_set_controller(event,1,1,127);PROVE(send_expression(peer,event));
    sample_expression();PROVE(expression_amplitude(220)>root*.96);
    snd_seq_ev_set_controller(event,0,1,127);PROVE(send_expression(peer,event));
    sample_expression();PROVE(expression_amplitude(220)<root*.025 && expression_amplitude(329.62756)<third*.025);
    snd_seq_ev_set_controller(event,0,1,0);PROVE(send_expression(peer,event));
    snd_seq_ev_set_pitchbend(event,0,8191);PROVE(send_expression(peer,event));
    sample_expression();
    PROVE(expression_amplitude(440)>root*.9 && expression_amplitude(659.255)>third*.9 && expression_amplitude(220)<root*.025);
    snd_seq_ev_set_pitchbend(event,0,-8192);PROVE(send_expression(peer,event));
    sample_expression();PROVE(expression_amplitude(110)>root*.9);
    /* A controller held before an incoming note immediately tunes that note. */
    snd_seq_ev_set_noteon(event,0,69,96);PROVE(send_expression(peer,event));
    sample_expression();PROVE(expression_amplitude(220)>root*.9);
    snd_seq_ev_set_controller(event,0,121,0);PROVE(send_expression(peer,event));
    sample_expression();PROVE(expression_amplitude(440)>root*.9 && !ui.dirty);

    /* A loaded second deck starts in tune even if the first deck still bends. */
    snd_seq_ev_set_pitchbend(event,0,8191);PROVE(send_expression(peer,event));
    PROVE(deck_cue(test,-1));
    deck_manual(100);run_frames(16000);deck_sync();
    PROVE(!deck_state());
    snd_seq_ev_set_noteon(event,0,57,96);PROVE(send_expression(peer,event));
    sample_expression();PROVE(expression_amplitude(220)>root*.9 && expression_amplitude(440)<root*.025);
    printf("PASS ALSA expression: 220/329.63 Hz chord, key and channel pressure, independent CC1, bend 110/220/440 Hz, CC121 and neutral incoming deck.\n");
    return 1;
}

int midi_loopback_check(void) {
    new_empty_project(&a);
    a.patch[0].type=ANALOG;a.patch[0].attack=a.patch[0].release=0;
    a.patch[0].sustain=100;
    engine_init();new_session(&a,-1);
    int client=midi_init(0);
    PROVE(client>=0);
    snd_seq_t *peer=NULL;
    PROVE(snd_seq_open(&peer,"default",SND_SEQ_OPEN_DUPLEX,SND_SEQ_NONBLOCK)>=0);
    snd_seq_set_client_name(peer,"Relay loopback peer");
    int port=snd_seq_create_simple_port(peer,"Keys",SND_SEQ_PORT_CAP_READ|SND_SEQ_PORT_CAP_WRITE|
        SND_SEQ_PORT_CAP_SUBS_READ|SND_SEQ_PORT_CAP_SUBS_WRITE,SND_SEQ_PORT_TYPE_APPLICATION);
    PROVE(port>=0 && snd_seq_connect_from(peer,port,client,0)>=0 && snd_seq_connect_to(peer,port,client,0)>=0);
    snd_seq_event_t event;
    snd_seq_ev_clear(&event);snd_seq_ev_set_source(&event,port);
    snd_seq_ev_set_subs(&event);snd_seq_ev_set_direct(&event);
    snd_seq_ev_set_noteon(&event,0,60,100);PROVE(snd_seq_event_output_direct(peer,&event)>=0);
    snd_seq_ev_set_controller(&event,0,64,127);PROVE(snd_seq_event_output_direct(peer,&event)>=0);
    snd_seq_ev_set_noteoff(&event,0,60,0);PROVE(snd_seq_event_output_direct(peer,&event)>=0);
    midi_poll();run_frames(8000);
    Meter m;meters(&m);PROVE(m.voices==1 && m.outpeak>.001f);
    snd_seq_ev_set_controller(&event,0,64,0);PROVE(snd_seq_event_output_direct(peer,&event)>=0);
    midi_poll();run_frames(8000);meters(&m);PROVE(!m.voices);

    PROVE(expression_checks(peer,&event));
    /* Two gates end inside one mix chunk, in reverse track order. The
       third ends at the same frame as the second. */
    a.bpm=120;a.midi_out=1;
    const int gates[]={2,1,1,3};
    for(int t=0;t<4;t++) {
        a.track[t].patch=0;a.clip[0][t].length=16;
        a.clip[0][t].steps[0]=(Step){60+t,100,gates[t],100,1,0};
    }
    new_session(&a,-1);scene_launch(0);run_frames(512);midi_poll();
    const int note_order[]={0,1,2,3,1,2,0,3};
    snd_seq_event_t *note_event;
    int note_index=0;
    while(snd_seq_event_input(peer,&note_event)>=0) {
        if(note_event->type!=SND_SEQ_EVENT_NOTEON && note_event->type!=SND_SEQ_EVENT_NOTEOFF) continue;
        PROVE(note_index<8 && note_event->data.note.channel==note_order[note_index] &&
             note_event->type==(note_index<4?SND_SEQ_EVENT_NOTEON:SND_SEQ_EVENT_NOTEOFF));
        note_index++;
    }
    PROVE(note_index==8);
    int tracks[]={0,1};
    SDL_Thread *producer=SDL_CreateThread(emit_test_notes,"MIDI test producer",&tracks[1]);
    PROVE(producer);
    emit_test_notes(&tracks[0]);SDL_WaitThread(producer,NULL);
    int counts[2]={0};
    for(int batch=0;batch<2;batch++) {
        midi_poll();
        snd_seq_event_t *received;
        while(snd_seq_event_input(peer,&received)>=0) {
            if(received->type!=SND_SEQ_EVENT_NOTEON) continue;
            int t=received->data.note.channel;
            PROVE(t<2 && received->data.note.note==36+counts[t]++);
        }
    }
    PROVE(counts[0]==80 && counts[1]==80);
    for(int i=0;i<1100;i++) midi_emit(0,60,100);
    midi_poll();midi_poll();
    unsigned stopped=0,silenced=0;
    snd_seq_event_t *received;
    while(snd_seq_event_input(peer,&received)>=0) {
        PROVE(received->type!=SND_SEQ_EVENT_NOTEON);
        if(received->type!=SND_SEQ_EVENT_CONTROLLER) continue;
        if(received->data.control.param==123) stopped|=1u<<received->data.control.channel;
        if(received->data.control.param==120) silenced|=1u<<received->data.control.channel;
    }
    PROVE(stopped==(1u<<TRACKS)-1 && silenced==stopped);
    char original[512],testdir[]="/tmp/relay-miditime-XXXXXX";
    PROVE(getcwd(original,sizeof original) && mkdtemp(testdir) && !chdir(testdir));
    for(int i=0;i<32;i++) PROVE(save_slot(i,&a));
    PROVE(midi_start_output());
    OutputTiming timing={.peer=peer};
    SDL_Thread *timed=SDL_CreateThread(timed_notes,"Relay ALSA receiver",&timing);PROVE(timed);
    while(!SDL_AtomicGet(&timing.done)) library_refresh();
    SDL_WaitThread(timed,NULL);PROVE(timing.ok && project_count==32);
    printf("PASS 64 timed notes during cold and repeated 32-project indexes: max ALSA delivery %.2f ms, max interval error %.2f ms (1 ms receiver poll).\n",timing.worst,timing.interval);
    for(int i=0;i<32;i++) {char file[64];slot_path(file,i);unlink(file);}
    rmdir("projects");chdir(original);rmdir(testdir);
    midi_close();
    /* Advertise hardware capabilities from a test ALSA client. No manual
       connection or note broadcast to other clients is needed for discovery. */
    int auto_client=midi_init(1);PROVE(auto_client>=0);
    snd_seq_set_client_name(peer,"Relay hotplug probe");
    for(int pass=0;pass<2;pass++) {
        int probe=snd_seq_create_simple_port(peer,"Keys",SND_SEQ_PORT_CAP_READ|SND_SEQ_PORT_CAP_WRITE|
            SND_SEQ_PORT_CAP_SUBS_READ|SND_SEQ_PORT_CAP_SUBS_WRITE,SND_SEQ_PORT_TYPE_MIDI_GENERIC|SND_SEQ_PORT_TYPE_HARDWARE);
        PROVE(probe>=0);
        for(int i=0;i<40 && strcmp(midi_connection(0),"Relay hotplug probe");i++) {SDL_Delay(5);midi_poll();}
        PROVE(!strcmp(midi_connection(0),"Relay hotplug probe") && !strcmp(midi_connection(1),"Relay hotplug probe"));
        PROVE(snd_seq_delete_simple_port(peer,probe)==0);
        for(int i=0;i<40 && !strcmp(midi_connection(0),"Relay hotplug probe");i++) {SDL_Delay(5);midi_poll();}
        PROVE(strcmp(midi_connection(0),"Relay hotplug probe") && strcmp(midi_connection(1),"Relay hotplug probe"));
    }
    midi_close();snd_seq_close(peer);decks_close();
    puts("PASS automatic ALSA hardware-port discovery input/output, unplug and reconnect using a virtual peer.");
    puts("PASS ALSA loopback: note/pedal input, 160 ordered notes from two producers, overflow clears stale notes on all 12 channels.");
    puts("PASS sequenced MIDI gates preserve chronological note-off order and simultaneous track order.");
    return 1;
}

static int live_transition_checks(void) {
    new_empty_project(&a);strcpy(a.name,"Outgoing");
    a.bpm=120;a.quant=0;a.clip[0][0].length=16;
    new_empty_project(&b);strcpy(b.name,"Incoming");b.bpm=168;b.clip[0][0].length=16;
    new_session(&a,12);scene_launch(0);run_frames(6000);
    PROVE(deck_cue(&b,13));deck_go(1);
    song.bpm=80;
    /* First step already lasted 6000 frames, the remaining fifteen now last 9000 each. */
    run_frames(135000);PROVE(deck_state()==2);
    run_frames(1);PROVE(deck_state()==3);
    song.bpm=100;
    run_frames(11520);PROVE(deck_percent()==10);
    deck_manual(20);run_frames(6000);
    PROVE(deck_state()==3 && deck_percent()==20);
    /* Simulate the audio callback handing off while the outgoing snapshot is on disk. */
    Project *owner=&song; a=song;strcpy(a.name,"Saved during fade");
    PROVE(save_slot(12,&a));deck_manual(100);run_frames(9000);
    PROVE(!deck_state() && owner==&song);
    PROVE(finish_session_save(owner,12,&a)==SAVE_SNAPSHOT);
    PROVE(ui.loadedslot==13 && !strcmp(song.name,"Incoming") && !strcmp(deck_previous(),a.name));
    Meter m;meters(&m);PROVE(m.bpm>100 && m.bpm<168);
    PROVE(deck_recall() && !strcmp(deck_title(),a.name));
    deck_cancel();run_frames(130000);meters(&m);PROVE(m.bpm==168);
    PROVE(read_slot(12,&a) && !strcmp(a.name,"Saved during fade") && a.bpm==100);
    unlink("projects/session-13.rly");
    reset_transport();
    puts("PASS downbeat after live tempo edit, manual crossfade, effective tempo glide and save ownership across handoff.");
    return 1;
}

static int live_tail_checks(void) {
    new_empty_project(&a);a.bpm=120;a.quant=0;
    a.clip[0][0].length=16;a.clip[1][0].length=16;
    a.track[0].patch=0;a.patch[0].type=ANALOG;a.patch[0].attack=a.patch[0].release=0;
    a.patch[0].sustain=100;a.patch[0].cutoff=90;
    a.rack[0][0].device=(Insert){ECHO,50,100};
    a.rack_time[0][0].echo_free=1;a.rack_time[0][0].free_time=50;
    new_session(&a,-1);scene_launch(0);run_frames(1);
    midi_note(0,60,110);run_frames(500);midi_note(0,60,0);launch(0,1);
    run_frames(5500);Meter m;meters(&m);PROVE(m.active[0]==1);
    float pcm[1024],peak=0;
    for(int n=0;n<100;n++) {
        render(pcm,512);
        for(int j=0;j<1024;j++) {PROVE(isfinite(pcm[j]));peak=fmaxf(peak,fabsf(pcm[j]));}
    }
    PROVE(peak>.002);
    reset_transport();
    puts("PASS insert echo tail survives switching to a silent clip.");
    return 1;
}

static int sampler_project_recall(int sample) {
    new_empty_project(&a);
    new_session(&a,-1);
    studio_shortcut(INSTRUMENT);
    for(int i=0;i<ENGINES;i++) if(engine_order[i]==SAMPLE) ui.engine_cursor=i;
    input(A);
    int patch=selected_patch();
    PROVE(ui.instrument_open==EDIT_ENGINE && song.patch[patch].type==SAMPLE);
    snprintf(song.patch[patch].sample,sizeof song.patch[patch].sample,"%s",samples[sample].name);
    song.sample_opts[patch].root=60;
    song.sample_opts[patch].reverse=1;
    patch_samples();
    input(MENU);PROVE(ui.modal==RENAME);
    strcpy(ui.editname,"Return sampler");input(START);
    PROVE(ui.user_bank && user_model() && !strcmp(user_name(ui.user_row),"Return sampler"));
    song.sample_opts[patch].reverse=0;
    input(A);PROVE(song.sample_opts[patch].reverse);
    reset_transport();midi_note(0,60,105);
    float before[4096],after[4096];
    render(before,2048);
    PROVE(save_live_session(15,"Recall check")==SAVE_CLEAN);
    new_session(&a,-1);ui.dirty=0;stage_home();
    for(int i=0;i<project_count;i++) if(project_slots[i]==15) ui.homepos=i+1;
    input(A);
    PROVE(ui.modal==NONE && ui.loadedslot==15 && !strcmp(song.name,"Recall check"));
    PROVE(!strcmp(song.user_sound[patch],"Return sampler") && song.sample_opts[patch].reverse &&
          !strcmp(song.patch[patch].sample,samples[sample].name));
    midi_note(0,60,105);render(after,2048);
    float peak=0,error=0;
    for(int i=0;i<4096;i++) {
        PROVE(isfinite(before[i]) && isfinite(after[i]));
        peak=fmaxf(peak,fabsf(before[i]));
        error=fmaxf(error,fabsf(before[i]-after[i]));
    }
    PROVE(peak>.001f && error<.00001f);
    PROVE(user_remove(SAMPLE,"Return sampler"));
    unlink("projects/session-16.rly");unlink("projects/last-slot");
    rmdir("presets/07");rmdir("presets");
    printf("PASS Sampler user preset and WAV recalled from project home, 2048 stereo frames, peak %.6f, maximum error %.8f.\n",peak,error);
    return 1;
}

/* Stereo source with disjoint channels makes an accidental downmix measurable. */
static int stereo_sampler_checks(void) {
    int keep=nsamples;
    PROVE(record_start());
    enum {half=12000};
    float pcm[1024];
    for(int frame=0;frame<2*half;frame+=480) {
        for(int i=0;i<480;i++) {
            pcm[2*i]=frame+i<half?.4f*sinf((frame+i)*.049087385f):0;
            pcm[2*i+1]=frame+i>=half?.4f*sinf((frame+i)*.09817477f):0;
        }
        capture_block(pcm,480);
    }
    const char *path=record_stop();PROVE(!record_failed());
    const char *card="Percussion session recording with an intentionally very long name - дубль 04.WAV";
    PROVE(!rename(path,card));
    int asset=ingest_wav(card);PROVE(asset>=keep && samples[asset].side && samples[asset].count==2*half);
    char library_key[100];snprintf(library_key,sizeof library_key,"%s",samples[asset].name);
    PROVE(strstr(sample_title(library_key),"Percussion session")==sample_title(library_key) &&
          !strcmp(library_key+strlen(library_key)-4,".wav"));
    PROVE(!unlink(card));drop_samples_after(keep);
    asset=resolve_sample(library_key);PROVE(asset>=keep && samples[asset].side && samples[asset].count==2*half);
    new_empty_project(&a);
    a.patch[0]=(Patch){.type=SAMPLE,.tone=100,.sustain=100,.cutoff=100};
    snprintf(a.patch[0].sample,sizeof a.patch[0].sample,"%s",samples[asset].name);
    a.track[0].patch=0;a.track[0].level=100;a.sample_opts[0].root=60;
    memset(a.returns,0,sizeof a.returns);
    a.rack[0][0].device.type=EQ_DEVICE;a.rack[0][0].eq[0]=(Band){40,22,30};
    a.rack[0][1].device.type=UTILITY_DEVICE;
    a.sample_edit[0].mode=SAMPLE_SLICES;a.sample_edit[0].slices=0;
    for(int slice=0;slice<2;slice++) {
        a.sample_opts[0].reverse=slice;new_session(&a,-1);midi_note(0,60+slice,120);
        render(pcm,64);midi_note(0,60+slice,0);
        float left=0,right=0;
        for(int j=0;j<10;j++) {
            render(pcm,512);
            for(int i=0;i<512;i++) {left=fmaxf(left,fabsf(pcm[2*i]));right=fmaxf(right,fabsf(pcm[2*i+1]));}
        }
        PROVE((slice?right:left)>.04f && (slice?left:right)<.00001f);
        midi_note(0,80,120);run_frames(18000);Meter m;meters(&m);PROVE(!m.voices);
    }
    a.rack[0][0].device.type=BYPASS;a.sample_opts[0].reverse=0;
    a.sample_edit[0].mode=SAMPLE_SHOT;a.sample_edit[0].tune=36;
    new_session(&a,-1);midi_note(0,60,120);render(pcm,64);midi_note(0,60,0);
    int crossings=0;float last=0;
    for(int j=0;j<8;j++) {render(pcm,512);for(int i=0;i<512;i++) {crossings+=last<=0 && pcm[2*i]>0;last=pcm[2*i];}}
    PROVE(crossings>=63 && crossings<=65);
    a.sample_edit[0].mode=SAMPLE_GATE;a.sample_edit[0].tune=24;
    a.sample_opts[0].loop=1;a.sample_edit[0].loop_in=10;a.sample_edit[0].loop_out=40;a.sample_edit[0].fade=12;
    for(int reverse=0;reverse<2;reverse++) {
        a.sample_opts[0].reverse=reverse;new_session(&a,-1);midi_note(0,60,120);run_frames(50000);
        render(pcm,512);float left=0,right=0;
        for(int i=0;i<512;i++) {left=fmaxf(left,fabsf(pcm[2*i]));right=fmaxf(right,fabsf(pcm[2*i+1]));}
        PROVE(left>.03f && right<.00001f);
        midi_note(0,60,0);run_frames(5000);render(pcm,512);PROVE(fabsf(pcm[100])<.00001f);
    }
    /* Retune a held loop, then collapse the panned signal to mono in place. */
    a.sample_opts[0].reverse=0;a.articulation[0].loop_snap=1;
    new_session(&a,-1);midi_note(0,60,120);run_frames(SR);
    song.sample_edit[0].tune=36;run_frames(1024);
    int edges=0;last=0;
    for(int j=0;j<8;j++) {
        render(pcm,512);
        for(int i=0;i<512;i++) {edges+=last<=0 && pcm[2*i]>0;last=pcm[2*i];}
    }
    PROVE(edges>=61 && edges<=67);
    song.sample_edit[0].stereo=0;run_frames(4096);
    render(pcm,512);float mono_error=0,mono_level=0;
    for(int i=0;i<512;i++) {
        mono_error=fmaxf(mono_error,fabsf(pcm[2*i]-pcm[2*i+1]));
        mono_level=fmaxf(mono_level,fabsf(pcm[2*i]));
    }
    PROVE(mono_level>.01f && mono_error<.0001f);
    /* Verify an extreme non-centred marker on the normal preset and project paths. */
    a.sample_edit[0].mode=SAMPLE_SLICES;a.sample_edit[0].offset[0]=-40;
    a.sample_edit[0].fine=62;
    PROVE(user_store(&a,0,"Stereo slices",0));user_index(SAMPLE);
    PROVE(user_select(SAMPLE,user_find("Stereo slices")));
    new_empty_project(&b);user_apply(&b,2);
    PROVE(!memcmp(&a.sample_edit[0],&b.sample_edit[2],sizeof(SampleEdit)));
    PROVE(write_file("slices.rly",&b) && read_file("slices.rly",&a) && a.sample_edit[2].offset[0]==-40);
    unlink("slices.rly");PROVE(user_remove(SAMPLE,"Stereo slices"));
    blank(&a);new_session(&a,-1);unlink(samples[asset].path);drop_samples_after(keep);unlink(path);
    puts("PASS stereo WAV import, isolated L/R through inserts, two keyed slices forward/reverse, one-shot note-off, octave tuning, live octave and stereo edits, snapped loops, editable markers and preset/project recall.");
    return 1;
}

static int dynamics_studio_checks(void) {
    new_empty_project(&a);new_session(&a,-1);ui.track=3;
    Knob knobs[64];
    for(int bus=-1;bus<4;bus++) {
        studio_shortcut(bus<0?PROCESS:SENDS);ui.rack=bus<0?0:bus;
        open_effect_picker();int n=studio_knobs(knobs);
        PROVE(n>0 && ui.panel==2);
        ui.device_choice=LIMITER_DEVICE-(bus>=1);input(A);
        PROVE((bus<0?edit_slot()->device.type:song.returns[bus].type)==LIMITER_DEVICE);
        input(DOWN);input(RIGHT);input(DOWN);input(LEFT);
        PeakSettings *p=bus<0?&song.rack_dynamics[3][0].limiter:&song.bus_dynamics[bus].limiter;
        PROVE(p->input==1 && p->ceiling==219);
    }
    studio_shortcut(PROCESS);song.rack[3][1].device.type=DRIVE;input(A);input(Y);
    PROVE(ui.rack==1 && song.rack[3][1].device.type==LIMITER_DEVICE && song.rack_dynamics[3][1].limiter.ceiling==219);
    input(A);input(DOWN);input(A);PROVE(edit_slot()->device.type==UTILITY_DEVICE);
    input(DOWN);input(RIGHT);
    PROVE(song.rack_utility[3][1].trim==49);
    song.rack[3][2].device.type=ECHO;
    input(Y);PROVE(ui.rack==2 && song.rack_utility[3][2].trim==49);
    studio_shortcut(SENDS);ui.rack=2;open_effect_picker();ui.device_choice=COMP;input(A);
    int n=studio_knobs(knobs);
    for(int j=0;j<n;j++) if(knobs[j].format==K_SIDECHAIN || knobs[j].format==K_COMP_ATTACK || knobs[j].format==K_QUARTER_DB) {
        ui.param=j;input(RIGHT);
    }
    PROVE(song.bus_dynamics[2].key==1 && song.bus_dynamics[2].makeup==1 && song.bus_dynamics[2].attack==1);
    studio_shortcut(MASTER);ui.rack=RACK_SLOTS;input(A);ui.param=2;input(LEFT);
    PROVE(song.output_limiter.ceiling==230);
    PROVE(write_file("dynamics-check.rly",&song) && read_file("dynamics-check.rly",&b) && !memcmp(&b,&song,sizeof b));
    unlink("dynamics-check.rly");
    b.bus_dynamics[0].key=TRACKS+1;PROVE(!valid(&b));
    puts("PASS 012 migration, four return pickers, dynamics controls, Utility, slot order and 013 project round trip.");
    return 1;
}
static int growing_fx_rack(void) {
    new_empty_project(&a);
    memset(a.returns,0,sizeof a.returns);
    new_session(&a,-1);ui.track=3;
    studio_shortcut(SENDS);
    for(int bus=0;bus<SEND_COUNT;bus++) {
        PROVE(studio_rows()==bus+1);
        ui.rack=studio_row_slot(bus);input(A);
        PROVE(ui.panel==2 && ui.rack==bus);
        ui.device_choice=ECHO;input(A);
        PROVE(song.returns[bus].type==ECHO);
        input(B);
    }
    input(QUICK_SEND);
    Knob knobs[64];int n=studio_knobs(knobs);
    PROVE(n==SEND_COUNT+1 && knobs[SEND_COUNT-1].index==SEND_COUNT-1);
    ui.param=SEND_COUNT-1;input(RIGHT);
    PROVE(project_send_gain(&song,3,SEND_COUNT-1)==1 && !project_send_gain(&song,2,SEND_COUNT-1));
    input(A);PROVE(ui.page==SENDS && ui.rack==SEND_COUNT-1);
    input(B);PROVE(ui.page==PROCESS && ui.param==SEND_COUNT-1);
    input(A);ui.param=studio_knobs(knobs)-1;PROVE(knobs[ui.param].format==K_REMOVE_EFFECT);
    input(A);PROVE(!song.returns[SEND_COUNT-1].type && !project_send_gain(&song,3,SEND_COUNT-1));
    ui.rack=studio_row_slot(SEND_COUNT-1);input(A);ui.device_choice=ECHO;input(A);
    for(int page=PROCESS;page<=MASTER;page++) {
        if(page!=PROCESS && page!=MASTER) continue;
        studio_shortcut(page);
        int track=page==MASTER?TRACKS:3;
        for(int i=0;i<RACK_SLOTS;i++) {
            PROVE(studio_rows()==i+(page==MASTER?4:2));
            ui.rack=studio_row_slot(i);input(A);PROVE(ui.panel==2 && ui.rack==i);
            ui.device_choice=DRIVE;input(A);input(B);
            PROVE(song.rack[track][i].device.type==DRIVE);
        }
        input(A);ui.param=studio_knobs(knobs)-1;
        PROVE(knobs[ui.param].format==K_REMOVE_EFFECT);input(A);
        PROVE(!song.rack[track][RACK_SLOTS-1].device.type);
        ui.rack=studio_row_slot(RACK_SLOTS-1);input(A);ui.device_choice=UTILITY_DEVICE;input(A);
        PROVE(song.rack[track][RACK_SLOTS-1].device.type==UTILITY_DEVICE);
    }
    PROVE(write_file("extended-effects.rly",&song) && read_file("extended-effects.rly",&b) && !memcmp(&song,&b,sizeof b));
    unlink("extended-effects.rly");
    puts("PASS growing insert and master lists, Send L routing, removal, and expanded project round trip.");
    return 1;
}
static int crossfade_recording_check(void) {
    new_empty_project(&a);a.bpm=120;a.quant=0;
    a.track[0].patch=0;a.track[0].level=100;
    a.patch[0].type=ANALOG;a.patch[0].attack=0;a.patch[0].sustain=100;a.patch[0].cutoff=100;
    a.output_limiter=(PeakSettings){96,200,0};
    b=a;b.output_limiter.ceiling=0;
    b.clip[0][0].length=1;b.clip[0][0].steps[0]=(Step){48,120,100,100,1,0};
    new_session(&a,-1);master_mode=0;master_x=50;master_y=0;reset_master_history();
    midi_note(0,48,125);run_frames(1000);
    PROVE(deck_cue(&b,-1));deck_manual(100);
    PROVE(record_start());
    enum {blocks=32,frames=512};
    int16_t expected[blocks*frames*2];float pcm[frames*2];
    float peak=0;int overlap=0;
    for(int j=0;j<blocks;j++) {
        if(j==16) {master_mode=4;master_y=80;}
        render(pcm,frames);capture_block(pcm,frames);
        int fading=deck_state()==3;
        overlap+=fading;
        for(int i=0;i<frames*2;i++) {
            float magnitude=fabsf(pcm[i]);
            PROVE(magnitude<=.794329f);
            if(!deck_state() && j>4) {PROVE(magnitude<=.251190f);peak=fmaxf(peak,magnitude);}
            expected[j*frames*2+i]=(int16_t)(pcm[i]*32767.f);
        }
    }
    const char *name=record_stop();
    PROVE(!record_failed() && !deck_state() && overlap>0 && peak>.25117f);
    FILE *f=fopen(name,"rb");PROVE(f && !fseek(f,44,SEEK_SET));
    int16_t actual[frames*2];
    for(int j=0;j<blocks;j++) PROVE(fread(actual,sizeof actual,1,f)==1 && !memcmp(actual,expected+j*frames*2,sizeof actual));
    PROVE(fgetc(f)==EOF);fclose(f);unlink(name);
    deck_sync();master_x=50;master_y=master_mode=0;reset_master_history();
    printf("PASS two-project limiter handoff, %d overlapping blocks, %.2f dBFS incoming peak, all %d recorded stereo frames match master PCM.\n",overlap,20*log10f(peak),frames*blocks);
    return 1;
}

static int mixer_meter_checks(void) {
    new_empty_project(&a);
    a.bpm=120;a.track[0].pan=0;a.track[0].patch=0;
    a.patch[0].type=ANALOG;a.patch[0].attack=0;a.patch[0].sustain=100;
    memset(a.returns,0,sizeof a.returns);
    b=a;b.track[0].pan=100;b.clip[0][0].length=16;
    b.clip[0][0].steps[0]=(Step){72,110,100,100,1,0};
    new_session(&a,-1);
    master_mode=0;master_x=50;master_y=0;reset_master_history();
    midi_note(0,60,105);
    float pcm[1024],previous[2]={0};
    Meter m;
    for(int block=0;block<16;block++) {
        if(block==4) {PROVE(deck_cue(&b,-1));deck_manual(50);}
        if(block==8) {master_x=18;master_y=80;}
        int frames=block%2 ? 512 : 113;
        render(pcm,frames);meters(&m);
        for(int ch=0;ch<2;ch++) {
            float peak=0;
            for(int i=0;i<frames;i++) peak=fmaxf(peak,fabsf(pcm[2*i+ch]));
            float expected=fmaxf(peak,previous[ch]*powf(.94f,frames/512.f));
            PROVE(fabsf(m.output[ch].level-expected)<.00001f);
            previous[ch]=expected;
        }
        if(block==3) PROVE(m.output[0].held>.01f && m.output[1].held<.00001f);
    }
    PROVE(m.output[1].held>.001f && m.channels[0].held>=m.channels[0].level);
    PeakMeter hold={0};
    track_peak(&hold,.5f,1,peak_fall(1));
    track_peak(&hold,0,3*SR/4-1,peak_fall(3*SR/4-1));PROVE(hold.held==.5f);
    track_peak(&hold,0,1,peak_fall(1));PROVE(hold.held<.01f);
    master_x=50;master_y=0;reset_transport();reset_master_history();
    puts("PASS stereo master meters match post-performance PCM during a crossfade, track hold and 750 ms release.");
    return 1;
}

int integration_test(void) {
    float buf[1024];
    PROVE(editor_checks());
    PROVE(tracker_checks());
    PROVE(micro_checks());
    PROVE(studio_checks());
    PROVE(clip_stop_checks());
    PROVE(library_navigation_checks());
    PROVE(midi_transport_checks());
    PROVE(midi_live_checks());
    PROVE(live_transition_checks());
    PROVE(live_tail_checks());
    PROVE(mixer_meter_checks());
    PROVE(dynamics_studio_checks());
    PROVE(growing_fx_rack());
    PROVE(stereo_sampler_checks());
    PROVE(crossfade_recording_check());
    static const int nframes = 4096;
    // A legal two-frame, 16-bit PCM wavetable, generated independently of the oscillator.
    FILE *f = fopen("tone.wav", "wb");
    PROVE(f);
    unsigned char hdr[44] = {'R', 'I', 'F', 'F', 0, 0, 0,  0, 'W', 'A', 'V', 'E', 'f', 'm',
                             't', ' ', 16,  0,   0, 0, 1,  0, 1,   0,   128, 187, 0,   0,
                             0,   119, 1,   0,   2, 0, 16, 0, 'd', 'a', 't', 'a'};
    uint32_t bytes = nframes * 2, total = bytes + 36;
    memcpy(hdr + 4, &total, 4);
    memcpy(hdr + 40, &bytes, 4);
    fwrite(hdr, 1, 44, f);
    for (int i = 0; i < nframes; i++) {
        int16_t q = 14000 * sinf(i * .00306796f * (1 + i / 2048));
        fwrite(&q, 2, 1, f);
    }
    fclose(f);
    int id = ingest_wav("tone.wav");
    PROVE(id >= 0);
    PROVE(sampler_project_recall(id));
    new_empty_project(&a);
    PROVE(valid(&a) && !a.arrange);
    for(int t=0;t<TRACKS;t++) for(int sc=0;sc<SCENES;sc++) PROVE(!a.clip[sc][t].length);
    a.clip[0][1].length = 16;
    a.clip[0][1].steps[4] = (Step){48, 90, 80, 100, 1, 0};
    a.chord[0][1][4][0] = 52;
    a.lengths[0][1][4][0] = 5;
    a.arrange = 1;
    a.instrument_color[3] = 2;
    a.track_color[5] = 4;
    b = a;
    PROVE(save_template(&b, "Test setup") && read_file("templates/Test setup.rlt", &b));
    PROVE(!b.arrange && !b.clip[0][1].length && !b.chord[0][1][4][0] && !b.lengths[0][1][4][0] &&
          b.instrument_color[3] == 2 && b.track_color[5] == 4 &&
          !memcmp(a.track,b.track,sizeof a.track) && !memcmp(a.sound,b.sound,sizeof a.sound));
    PROVE(save_template(&b, "Test setup"));
    PROVE(browser_start(BROWSE_TEMPLATE, 0) && nentries == 2);
    PROVE(remove_selected_template() && nentries == 1 && remove_selected_template() && !nentries);
    PROVE(browser_start(BROWSE_SAMPLE, 0) && !remove_selected_template());
    PROVE(ingest_wav(samples[id].path) == id);
    PROVE(!rmdir("templates"));
    snprintf(a.name, sizeof a.name, "Pack Test");
    snprintf(a.patch[11].sample, sizeof a.patch[11].sample, "%s", samples[id].name);
    PROVE(wave_from_file(&a.sound[4].osc[0], "tone.wav") && a.sound[4].osc[0].frames == 2);
    unsigned char syx[163] = {240, 67, 0, 0, 1, 27};
    memcpy(syx + 6, a.sound[5].dx, 155);
    int sum = 0;
    for (int i = 6; i < 161; i++)
        sum += syx[i];
    syx[161] = (-sum) & 127;
    syx[162] = 247;
    f = fopen("patch.syx", "wb");
    PROVE(f);
    fwrite(syx, 1, 163, f);
    fclose(f);
    PROVE(dx_from_file(&a.sound[5], "patch.syx", 0));
    syx[161] ^= 1;
    f = fopen("bad.syx", "wb");
    fwrite(syx, 1, 163, f);
    fclose(f);
    PROVE(!dx_from_file(&a.sound[5], "bad.syx", 0));
    PROVE(export_pack(&a));
    int resident = nsamples;
    snprintf(a.patch[12].sample, sizeof a.patch[12].sample, "media-12.wav");
    snprintf(a.patch[11].sample, sizeof a.patch[11].sample, "media-11.wav");
    PROVE(write_file("exchange/Pack-Test-001.relay/project.rly", &a));
    PROVE(!read_pack("exchange/Pack-Test-001.relay", &b) && nsamples == resident);
    a.patch[12].sample[0] = 0;
    PROVE(write_file("exchange/Pack-Test-001.relay/project.rly", &a));
    PROVE(read_pack("exchange/Pack-Test-001.relay", &b) && b.instrument_color[3] == 2 && b.track_color[5] == 4);
    PROVE(!memcmp(a.sound, b.sound, sizeof a.sound) && !memcmp(a.clip, b.clip, sizeof a.clip) &&
          !memcmp(a.chord, b.chord, sizeof a.chord));
    new_empty_project(&a);
    new_empty_project(&b);a.bpm=138;b.bpm=146;
    // Seed test performances on two independent sessions.
    for (int t = 0; t < TRACKS; t++) {
        a.clip[0][t].length = b.clip[0][t].length = 16;
        a.clip[0][t].steps[t] = b.clip[0][t].steps[t] = (Step){48 + t, 90, 80, 100, 1, 0};
    }
    strcpy(a.name, "Crossfade A");
    strcpy(b.name, "Crossfade B");
    song = a;
    reset_transport();
    scene_launch(0);
    // Select a project through the live browser only after deck A has started.
    render(buf,512);
    ui.dirty = 1;
    PROVE(save_slot(0,&b));
    ui.modal = PERFORM; ui.fx_tab = 1;
    input(Y);
    PROVE(ui.modal == HOME && ui.cue_library && ui.homepos == 1);
    input(A);
    PROVE(ui.modal == PERFORM && deck_state() == 1 && !strcmp(song.name,"Crossfade A"));
    input(A);
    double previous = 0;
    int both = 0;
    uint64_t hz = SDL_GetPerformanceFrequency();
    double max = 0, summs = 0;
    int blocks = 0, over = 0;
    for (int i = 0; i < 900; i++) {
        uint64_t clock = SDL_GetPerformanceCounter();
        render(buf, 512);
        double ms = (SDL_GetPerformanceCounter() - clock) * 1000. / hz;
        if (deck_state() == 3) {
            if (!both) {
                PROVE(deck_cue(&a, -1) && deck_following() && !strcmp(deck_following(),a.name));
            }
            both++;
            summs += ms;
            blocks++;
            if (ms > max)
                max = ms;
            if (ms > 512000. / SR)
                over++;
        }
        for (int j = 0; j < 1024; j++)
            PROVE(isfinite(buf[j]) && fabsf(buf[j]) <= .952f);
        previous += fabsf(buf[0]);
        deck_sync();
        if (!strcmp(song.name, b.name) && deck_state() == 1)
            break;
    }
    PROVE(both > 20 && previous > 0.1 && song.bpm == b.bpm && !strcmp(song.name, b.name));
    Meter m;
    meters(&m);
    PROVE(m.running && m.tick > 8 && !strcmp(deck_title(),a.name));
    deck_manual(100);
    for (int i=0;i<700 && strcmp(song.name,a.name);i++) { render(buf,512); deck_sync(); }
    PROVE(!strcmp(song.name,a.name) && !deck_state() && deck_previous() && !strcmp(deck_previous(), b.name));
    PROVE(deck_recall() && !strcmp(deck_title(), b.name));
    deck_cancel();
    unlink("projects/session-01.rly");
    printf("Trance to Psytrance transition: %d overlapping blocks; mean %.2f ms, max %.2f "
           "ms, late %d. WAV, DX, project packs, empty sessions and user template save/delete passed.\n",
           blocks, summs / blocks, max, over);
    // The caller created this private temporary test directory.
    for (int i = 0; i < nsamples; i++)
        if (!strncmp(samples[i].path, "samples/", 8))
            unlink(samples[i].path);
    unlink("tone.wav");
    unlink("patch.syx");
    unlink("bad.syx");
    unlink("exchange/Pack-Test-001.relay/media-11.wav");
    unlink("exchange/Pack-Test-001.relay/project.rly");
    rmdir("exchange/Pack-Test-001.relay");
    rmdir("exchange");
    rmdir("samples");
    return 1;
}
