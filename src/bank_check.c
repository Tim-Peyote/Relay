#include "native_instruments.h"
#include "interface.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Render the actual imported voice through the sequencer's MIDI input path.
   The optional slot writes a short isolated reference to recordings/. */
int bank_check(const char *file,int row,int note) {
    NativeBank bank={0};
    if(!native_bank_read(&bank,file) || !bank.count || row>=bank.count) {native_bank_close(&bank);return 0;}
    blank(&song);engine_init();int played=0,unavailable=0,quiet=0,ok=1;
    float frame[512*2];
    for(int i=0;i<bank.count;i++) {
        if(row>=0 && i!=row) continue;
        BankProgram *v=&bank.programs[i];
        if(!native_playable(v)) {unavailable++;continue;}
        blank(&song);
        if(!native_apply(&song,0,v) || !valid(&song)) {ok=0;break;}
        reset_transport();reset_master_history();midi_note(0,note,100);
        int blocks=row>=0?192:32;
        if(row>=0 && !record_start()) {ok=0;break;}
        double power=0;
        for(int b=0;b<blocks;b++) {
            if(b==144) midi_note(0,note,0);
            render(frame,512);
            for(int j=0;j<1024;j++) {if(!isfinite(frame[j]) || fabsf(frame[j])>1.001f) ok=0;power+=frame[j]*frame[j];}
            if(row>=0) capture_offline(frame,512);
        }
        if(row>=0) {const char *name=record_stop();printf("%s / %s / MIDI %d: %s\n",native_model_name(v->model),v->name,note,name);if(record_failed()) ok=0;}
        played++;if(power<.0000001) {quiet++;printf("Quiet at note %d: slot %d %s\n",note,v->slot,v->name);}
    }
    printf("%s: %d programs, %d rendered, %d missing source or engine, %d quiet at MIDI %d\n",native_model_name(bank.programs[0].model),bank.count,played,unavailable,quiet,note);
    int expected=row<0?bank.count:1;
    native_bank_close(&bank);
    return ok && played==expected && !unavailable && !quiet;
}
