/* Offline regression check. Link to Relay with the application main renamed.
   Run in an empty content directory. All takes and project packs are local fixtures. */
#include "../src/interface.h"
#include "../src/library.h"
#include "../src/studio.h"
#include "../src/user_presets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(x) do {if(!(x)) {fprintf(stderr,"Instrument check failed at %d: %s\n",__LINE__,#x);return 0;}} while(0)
static float audio[2*96000], reference[2*12000];
static Project copy;
static int phase_src,center_src,beat_src;
static double energy(int first,int count,int side) {
    double sum=0;
    for(int i=first;i<first+count;i++) {
        double x=(audio[2*i]+(side?-1:1)*audio[2*i+1])*.5;
        sum+=x*x;
    }
    return sqrt(sum/count);
}
static void dry_patch(int engine) {
    blank(&song);int ids[32];engine_presets(engine,ids);load_preset(&song,0,ids[0]);
    song.track[0].patch=0;song.track[0].pan=50;song.track[0].level=80;
    song.track[0].aux[0]=song.track[0].aux[1]=song.send_cd[0][0]=song.send_cd[0][1]=0;
    song.patch[0].attack=0;song.patch[0].sustain=100;song.patch[0].cutoff=100;
    song.patch[0].resonance=0;
}
static void start(int note,int vel) {
    reset_transport();reset_master_history();midi_note(0,note,vel);
}
static int make_tone(int kind) {
    int length=kind==2?48000:24000;
    if(!resample_begin(0,deck_id())) return -1;
    for(int i=0;i<length;i++) {
        float x=.65f*sinf(i*(kind==0?440:220)*6.283185307f/SR);
        if(kind==2 && (i%12000)>=2400) x=0;
        audio[2*i]=x;audio[2*i+1]=kind==0?-x:x;
    }
    capture_block(audio,length);return resample_finish(1);
}
static int stereo(void) {
    dry_patch(VECTOR);song.sound[0].unison=4;song.play[0].width=0;
    start(60,110);render(audio,12000);memcpy(reference,audio,sizeof reference);
    REQUIRE(energy(500,11000,1)<1e-7);
    song.play[0].width=100;
    start(60,110);render(audio,12000);
    double side=energy(500,11000,1),error=0;
    for(int i=0;i<12000;i++) error=fmax(error,fabs((audio[2*i]+audio[2*i+1])*.5-reference[2*i]));
    REQUIRE(side>.002 && error<.0001);
    song.play[0].width=0;song.play[0].wt_env=93;song.play[0].wt_decay=30;
    start(60,110);render(audio,12000);
    double delta=0;for(int i=0;i<12000;i++) delta=fmax(delta,fabs(audio[2*i]-reference[2*i]));
    REQUIRE(delta>.002);
    dry_patch(GRANULAR);strcpy(song.patch[0].sample,samples[phase_src].name);
    song.sample_opts[0].loop=1;song.sample_edit[0].stereo=1;
    start(60,110);render(audio,12000);
    REQUIRE(energy(500,11000,0)<1e-6 && energy(500,11000,1)>.005);
    printf("Vector side RMS %.5f, mono fold error %.8f, envelope delta %.5f, granular side RMS %.5f\n",side,error,delta,energy(500,11000,1));
    return 1;
}
static int crossings(int first,int frames) {
    int count=0;
    for(int i=first+1;i<first+frames;i++) if(audio[2*i]>=0 && audio[2*(i-1)]<0) count++;
    return count;
}
static int expression_engines(void) {
    for(int engine=0;engine<ENGINES;engine++) {
        dry_patch(engine);
        song.expression[0]=(ExpressionMap){24,EXPR_LEVEL,100,EXPR_FILTER,0};
        if(engine==SAMPLE || engine==GRANULAR) {
            strcpy(song.patch[0].sample,samples[center_src].name);
            song.sample_opts[0].root=60;song.sample_opts[0].end=100;song.patch[0].sample_start=0;
        }
        start(engine==KIT?36:60,100);
        const int bends[]={8191,-8192,0};
        float peak=0;
        for(int b=0;b<3;b++) {
            midi_expression(0,MIDI_BEND,0,bends[b]);
            midi_expression(0,MIDI_PRESSURE,0,b*50);
            midi_cc(0,1,b*41);
            render(audio,1024);
            for(int i=0;i<2048;i++) {REQUIRE(isfinite(audio[i]));peak=fmaxf(peak,fabsf(audio[i]));}
        }
        REQUIRE(peak>.00001f);
    }
    dry_patch(DX);
    uint8_t *d=song.sound[0].dx;
    d[134]=31;d[135]=d[139]=d[140]=0;d[144]=24;
    for(int i=0;i<6;i++) {
        uint8_t *op=d+21*i;
        op[0]=99;op[4]=op[5]=op[6]=99;op[16]=i?0:99;
        op[17]=0;op[18]=1;op[19]=0;op[20]=7;
    }
    song.expression[0].bend_range=12;
    start(57,110);render(audio,24000);
    int base=crossings(12000,12000);
    midi_expression(0,MIDI_BEND,0,8191);render(audio,24000);
    int up=crossings(12000,12000);
    midi_expression(0,MIDI_BEND,0,-8192);render(audio,24000);
    int down=crossings(12000,12000);
    REQUIRE(base>=54 && base<=56 && up>=109 && up<=111 && down>=27 && down<=29);
    dry_patch(SAMPLE);strcpy(song.patch[0].sample,samples[center_src].name);
    song.expression[0].bend_range=12;song.sample_opts[0].loop=1;song.sample_opts[0].reverse=1;
    song.sample_opts[0].root=60;song.sample_opts[0].end=100;song.patch[0].sample_start=0;
    start(60,110);midi_expression(0,MIDI_BEND,0,-8192);render(audio,20000);
    int reverse=crossings(8000,12000);REQUIRE(reverse>=27 && reverse<=29);
    dry_patch(LADDER);song.play[0].legato=1;song.play[0].glide=50;song.expression[0].bend_range=12;
    song.bank[0]=(OscBank){.level={100},.tune={24,24,24},.fine={50,50,50}};
    start(57,110);render(audio,8192);midi_expression(0,MIDI_BEND,0,-8192);
    midi_note(0,69,100);render(audio,24000);
    REQUIRE(crossings(0,2400)<=8 && crossings(18000,2400)>=10 && crossings(18000,2400)<=12);
    midi_note(0,69,0);render(audio,24000);
    REQUIRE(crossings(18000,2400)>=5 && crossings(18000,2400)<=6);
    printf("All %d engines finite at +/-24 st. Six/FM sine %d/%d/%d cycles per 250 ms. Reverse sampler %d. Ladder glide and held-key return passed.\n",ENGINES,base,up,down,reverse);
    return 1;
}
static int modulation_sound(void) {
    dry_patch(VECTOR);song.patch[0].tone=10;song.sound[0].blend=20;
    song.play[0].width=0;song.sound[0].lfo_depth=0;song.expression[0]=(ExpressionMap){2,EXPR_FILTER,0,EXPR_POSITION,100};
    start(57,100);render(audio,8192);render(reference,12000);
    start(57,100);render(audio,8192);midi_cc(0,1,127);render(audio,12000);
    double delta=0;
    for(int i=4000;i<24000;i++) delta=fmax(delta,fabs(audio[i]-reference[i]));
    REQUIRE(delta>.002);
    start(57,100);render(audio,8192);midi_expression(0,MIDI_PRESSURE,0,127);render(audio,12000);
    double dry=0,pressed=0;
    for(int i=4000;i<24000;i++) {dry+=reference[i]*reference[i];pressed+=audio[i]*audio[i];}
    REQUIRE(pressed<.1*dry);
    printf("Vector wheel-to-position PCM delta %.5f, pressure-to-filter change %.2f dB\n",delta,10*log10(pressed/dry));
    return 1;
}
static int queued_zone(void) {
    dry_patch(WAVE);reset_transport();
    copy=song;REQUIRE(deck_cue(&copy,-1));deck_manual(35);render(audio,512);REQUIRE(deck_state()==3);
    uint8_t pins[BANK]={0};pin_deck_samples(pins);REQUIRE(!pins[phase_src]);
    copy.patch[0].type=SAMPLE;copy.play[0].keymap=1;
    strcpy(copy.play[0].zone[4].wav[1],samples[phase_src].name);
    REQUIRE(deck_cue(&copy,-1));pin_deck_samples(pins);REQUIRE(pins[phase_src]);
    /* Four 24 MiB decodes force two evictions from the 64 MiB sample pool.
       A sparse WAV in this private test directory avoids keeping more PCM in RAM. */
    FILE *in=fopen(samples[center_src].path,"rb");REQUIRE(in);
    uint8_t header[44];REQUIRE(fread(header,1,sizeof header,in)==sizeof header);fclose(in);
    uint32_t bytes=12*1024*1024,riff=bytes+36;
    memcpy(header+4,&riff,4);memcpy(header+40,&bytes,4);
    FILE *out=fopen("samples/pressure.wav","wb");REQUIRE(out);
    REQUIRE(fwrite(header,1,sizeof header,out)==sizeof header && !fseek(out,bytes-1,SEEK_CUR));
    REQUIRE(fputc(0,out)!=EOF && !fclose(out));
    for(int i=0;i<3;i++) {
        char name[32];snprintf(name,sizeof name,"pressure-%d.wav",i);
        REQUIRE(load_sample_asset("samples/pressure.wav",name)>=0);
    }
    REQUIRE(samples[phase_src].pcm && !samples[center_src].pcm);
    reset_transport();memset(pins,0,sizeof pins);pin_deck_samples(pins);REQUIRE(!pins[phase_src]);
    REQUIRE(load_sample_asset("samples/pressure.wav","pressure-3.wav")>=0 && !samples[phase_src].pcm);
    puts("Following deck pins a zone-only WAV during overlap and releases it when cancelled");
    return 1;
}
static int bass(void) {
    dry_patch(LADDER);
    OscBank *osc=&song.bank[0];*osc=(OscBank){.wave={0},.level={100},.tune={24,24,24},.fine={50,50,50}};
    song.pwm_depth[0]=0;song.play[0].legato=1;song.play[0].glide=50;
    start(57,100);render(audio,12000);
    midi_note(0,69,110);render(audio,24000);
    int early=crossings(0,2400),late=crossings(18000,2400);
    REQUIRE(early>=10 && early<=13 && late>=21 && late<=23);
    midi_note(0,69,0);render(audio,24000);
    int back=crossings(18000,2400);
    REQUIRE(back>=10 && back<=12);
    midi_note(0,57,0);render(audio,96000);
    REQUIRE(energy(94000,2000,0)<.003);
    printf("Ladder 220 to 440 Hz and back, crossings in 50 ms: %d / %d / %d\n",early,late,back);
    return 1;
}
static int warps(void) {
    dry_patch(SAMPLE);strcpy(song.patch[0].sample,samples[beat_src].name);
    song.sample_edit[0].mode=SAMPLE_BEATS;song.sample_edit[0].slices=1;
    song.play[0].beat_length=1;song.sample_opts[0].loop=1;song.sample_opts[0].reverse=0;
    song.sample_opts[0].root=60;song.patch[0].sample_start=0;song.sample_opts[0].end=100;
    for(int bpm=80;bpm<=160;bpm+=80) {
        song.bpm=bpm;start(60,110);render(audio,96000);
        int spacing=SR*30/bpm;
        for(int j=1;j<5;j++) {
            REQUIRE(energy(j*spacing-400,300,0)<.001);
            REQUIRE(energy(j*spacing+100,1900,0)>.015);
            int c=crossings(j*spacing+100,1900);REQUIRE(c>=8 && c<=10);
        }
        printf("Beat warp at %d BPM: attacks every %d frames, 220 Hz preserved\n",bpm,spacing);
    }
    return 1;
}
static void set_zone(int z,int layer,int source) {strcpy(song.play[0].zone[z].wav[layer],samples[source].name);}
static int zones(void) {
    dry_patch(KIT);set_zone(0,0,center_src);set_zone(0,1,phase_src);
    start(36,64);render(audio,4096);REQUIRE(energy(512,3000,0)>.01 && energy(512,3000,1)<1e-6);
    start(36,120);render(audio,4096);REQUIRE(energy(512,3000,1)>.01 && energy(512,3000,0)<1e-6);
    set_zone(1,0,center_src);song.play[0].zone[0].choke=song.play[0].zone[1].choke=2;
    start(36,120);render(audio,1024);midi_note(0,38,72);render(audio,3000);
    REQUIRE(energy(2000,900,1)<.0001 && energy(2000,900,0)>.01);
    dry_patch(SAMPLE);song.play[0].keymap=1;
    song.play[0].zone[0].root=48;song.play[0].zone[1].root=72;
    set_zone(0,0,phase_src);set_zone(1,0,center_src);
    start(49,96);render(audio,4096);REQUIRE(energy(500,3000,1)>.01 && energy(500,3000,0)<.0001);
    start(72,96);render(audio,4096);REQUIRE(energy(500,3000,0)>.01 && energy(500,3000,1)<.0001);
    song.expression[0]=(ExpressionMap){7,EXPR_FILTER,22,EXPR_LEVEL,87};
    REQUIRE(write_file("zones.rly",&song) && read_file("zones.rly",&copy));
    REQUIRE(!memcmp(&copy.play[0],&song.play[0],sizeof(PlaySettings)));
    REQUIRE(user_store(&song,0,"Layer recall",0));user_index(SAMPLE);
    REQUIRE(user_select(SAMPLE,user_find("Layer recall")));user_apply(&copy,3);
    REQUIRE(!memcmp(&copy.play[3],&song.play[0],sizeof(PlaySettings)));
    REQUIRE(!memcmp(&copy.expression[3],&song.expression[0],sizeof(ExpressionMap)));
    REQUIRE(!memcmp(&copy.expression[0],&song.expression[0],sizeof(ExpressionMap)));
    REQUIRE(export_pack(&song) && read_pack("exchange/Untitled-001.relay",&copy));
    REQUIRE(resolve_sample(copy.play[0].zone[0].wav[0])>=0 && resolve_sample(copy.play[0].zone[1].wav[0])>=0);
    puts("Two velocity layers, choke, multisample key mapping, project/preset/pack recall passed");
    return 1;
}
static int taps(void) {
    dry_patch(SAMPLE);strcpy(song.patch[0].sample,samples[phase_src].name);
    song.sample_opts[0].end=100;song.sample_opts[0].root=60;song.patch[0].sample_start=0;
    song.returns[2]=(Insert){UTILITY_DEVICE,50,100};song.send_cd[0][0]=100;
    int types[]={0,1,2,TRACKS+3,TRACKS+4};
    for(int i=0;i<5;i++) {
        start(60,100);REQUIRE(resample_begin(types[i],deck_id()));
        render(audio,4096);capture_block(audio,4096);
        REQUIRE(resample_frames()==4096);int source=resample_finish(1);
        REQUIRE(source>=0 && samples[source].count==4096 && samples[source].side);
        float peak=0;for(int k=0;k<4096;k++) peak=fmaxf(peak,fabsf(samples[source].side[k]));
        REQUIRE((i==2 || i==4)?peak<.0001:peak>.01);
    }
    puts("Master, playing and silent tracks, wet and empty returns: five isolated stereo taps passed");
    return 1;
}
/* Open a real field through the device rack. The tests invoke the same button
   dispatcher as the console, including the WAV browser and capture modal. */
static int focus_field(const char *name) {
    ui.page=INSTRUMENT;ui.instrument_open=EDIT_ENGINE;ui.modal=NONE;ui.panel=1;
    for(int r=1;r<studio_rows();r++) {
        ui.rack=r;Knob knobs[64];int n=studio_knobs(knobs);
        for(int j=0;j<n;j++) if(!strcmp(knobs[j].label,name)) {ui.param=j;return 1;}
    }
    return 0;
}
static int interface_checks(void) {
    ui=(Ui){.track=0,.scene=0,.engine_cursor=-1,.loadedslot=-1};
    dry_patch(KIT);REQUIRE(focus_field("Drum voice"));input(RIGHT);REQUIRE(ui.drum==1);
    REQUIRE(focus_field("Velocity layer"));input(RIGHT);REQUIRE(ui.layer==1);
    REQUIRE(focus_field("Assign WAV"));input(A);REQUIRE(ui.modal==FILES && browse_kind==BROWSE_SAMPLE);
    for(entry_index=0;entry_index<nentries;entry_index++)
        if(!strcmp(entries[entry_index].name,samples[phase_src].name)) break;
    REQUIRE(entry_index<nentries);input(A);REQUIRE(ui.modal==NONE && song.patch[0].type==KIT);
    REQUIRE(!strcmp(song.play[0].zone[1].wav[1],samples[phase_src].name));
    REQUIRE(focus_field("Clear layer"));input(A);REQUIRE(!song.play[0].zone[1].wav[1][0]);
    dry_patch(SAMPLE);REQUIRE(focus_field("Playback"));input(RIGHT);input(RIGHT);input(RIGHT);
    REQUIRE(song.sample_edit[0].mode==SAMPLE_BEATS && focus_field("Loop beats"));
    input(RIGHT);REQUIRE(song.play[0].beat_length==3);
    REQUIRE(focus_field("Keyboard zones"));input(RIGHT);REQUIRE(song.play[0].keymap);
    REQUIRE(focus_field("Sample zone"));input(RIGHT);REQUIRE(ui.zone==1);
    REQUIRE(focus_field("Record from"));input(RIGHT);REQUIRE(ui.capture_source==1);
    REQUIRE(focus_field("Resample audio"));input(A);REQUIRE(ui.modal==RESAMPLE_TAKE);
    midi_note(0,60,105);render(audio,4096);input(A);REQUIRE(ui.modal==NONE && !song.play[0].keymap);
    REQUIRE(!strncmp(song.patch[0].sample,"Resample-",9));
    dry_patch(VECTOR);REQUIRE(focus_field("Unison width"));input(RIGHT);REQUIRE(song.play[0].width==61);
    dry_patch(LADDER);REQUIRE(focus_field("Legato"));input(RIGHT);REQUIRE(song.play[0].legato);
    REQUIRE(focus_field("Bend range"));input(RIGHT);REQUIRE(song.expression[0].bend_range==3);
    REQUIRE(focus_field("Pressure target"));input(LEFT);REQUIRE(song.expression[0].pressure_target==EXPR_FILTER);
    dry_patch(VECTOR);REQUIRE(focus_field("Wheel target"));input(LEFT);REQUIRE(song.expression[0].wheel_target==EXPR_LEVEL);
    puts("Console input: map WAV, remove layer, edit warp and zones, resample track, enable width and legato");
    return 1;
}
int main(int argc,char **argv) {
    if(argc==4 && !strcmp(argv[1],"--render-user")) return render_user_file(argv[2],argv[3])?0:2;
    blank(&song);engine_init();load_factory_sources();
    phase_src=make_tone(0);center_src=make_tone(1);beat_src=make_tone(2);
    if(phase_src<0 || center_src<0 || beat_src<0) return 2;
    int ok=stereo() && bass() && warps() && zones() && taps() && interface_checks() && expression_engines() && modulation_sound() && queued_zone();
    decks_close();free_samples();return ok?0:2;
}
