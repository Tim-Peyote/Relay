#include "live_surface.h"
#include "interface.h"
#include "dynamics.h"
#include "library.h"
#include <math.h>
#include <string.h>
#define METHODS(d)                                                                                      \
    void rack##d##_engine_init(void), rack##d##_reset_transport(void), rack##d##_transport(void),       \
        rack##d##_launch(int, int), rack##d##_scene_launch(int), rack##d##_preview(int, int, int),      \
        rack##d##_patch_samples(void), rack##d##_meters(Meter *), rack##d##_render_deck(float *, int, int),       \
        rack##d##_midi_note(int, int, int);                                                             \
    int rack##d##_play_pad(int, int, int, int), rack##d##_until_bar(void);
METHODS(0) METHODS(1) void rack0_rack_set_tempo(float), rack1_rack_set_tempo(float);
float rack0_rack_tempo(void),rack1_rack_tempo(void);
static float (*const tempo[2])(void)={rack0_rack_tempo,rack1_rack_tempo};
static void (*set_tempo[2])(float) = {rack0_rack_set_tempo, rack1_rack_set_tempo};
typedef struct {
    Project *project;
    void (*init)(void), (*reset)(void), (*start)(void), (*clip)(int, int), (*scene)(int),
        (*preview)(int, int, int), (*samples)(void), (*meters)(Meter *), (*render)(float *, int, int),
        (*note)(int, int, int);
    int (*pad)(int, int, int, int), (*to_bar)(void);
} Deck;
#define INIT(d)                                                                                         \
    {&rack##d##_song,    rack##d##_engine_init,  rack##d##_reset_transport, rack##d##_transport,        \
     rack##d##_launch,   rack##d##_scene_launch, rack##d##_preview,         rack##d##_patch_samples,    \
     rack##d##_meters,   rack##d##_render_deck,       rack##d##_midi_note,       rack##d##_play_pad,         \
     rack##d##_until_bar}
static Deck decks[] = {INIT(0), INIT(1)};
static SDL_Thread *warm_thread;
static int warm_cancelled;
static int active, state, pending_slot = -1, manual, fade_bars, handoff,
                          manual_target;
static Project following_project, previous_project;
static int previous_slot, previous_dirty, previous_valid, incoming_dirty, following_dirty;
const char *deck_previous(void) { return previous_valid ? previous_project.name : NULL; }
static int following, following_slot;
int rack0_take_midi_edits(void),rack1_take_midi_edits(void);
static int (*const take_edits[])(void)={rack0_take_midi_edits,rack1_take_midi_edits};
const char *deck_following(void) { return following ? following_project.name : NULL; }
void deck_forget_slot(int slot) {
    if (previous_valid && previous_slot == slot) previous_valid=0;
    if (following && following_slot == slot) following=0;
    if (state==1 && pending_slot==slot) deck_cancel();
    if (ui.loadedslot==slot) {
        ui.loadedslot=-1;
        ui.library_only=1;
        previous_valid=0;
        SDL_UnlockAudioDevice(device);
        new_empty_project(&song);
        reset_transport();
        SDL_LockAudioDevice(device);
        discard_undo();
        ui.padrec=ui.dirty=0;
        surface_unpin();live_clear();quick_punch_release();
        master_x=50;master_y=master_hold=0;
        reset_master_history();
        memset(midi_damper,0,sizeof midi_damper);
    }
}
void rack0_clock_play(int), rack1_clock_play(int);
static void (*const clock_play[])(int) = {rack0_clock_play, rack1_clock_play};
int rack0_clock_running(void),rack1_clock_running(void);
static int (*const running[])(void)={rack0_clock_running,rack1_clock_running};
static int clock_paused,resume_active,resume_other;
static float blend, glide_from;
static int glide_left, glide_total, cancelling, cut_left;
void clock_transport(int play, int restart) {
    if (restart) {
        if (state >= 2) deck_cancel();
        if (state == 3) {
            clock_play[1-active](0);
            set_tempo[1-active](0);
            state = 0;
        }
        blend = 0;
        cancelling = 0;
        clock_play[active](0);
        decks[active].start();
    } else {
        if(!play && !clock_paused) {
            resume_active=running[active]();
            resume_other=state==3 && running[1-active]();
        }
        int resume_fade=play && state==3 && clock_paused;
        clock_play[active](resume_fade?resume_active:play);
        if (state == 3) clock_play[1-active](resume_fade?resume_other:play);
    }
    clock_paused = !play;
}
static SDL_sem *work, *done;
static SDL_Thread *worker;
static void (*worker_job)(void *);
static void *worker_arg;
static int worker_quit;
static float buffer_b[1024];
static PeakMeter output_peaks[2];
static float output_dc[2];
static float output_reduction=1.f;
static int render_next(void *unused) {
    (void)unused;
    /* The callback waits for this worker. Use the same SDL priority for both parts
       of the audio block while the display and file I/O are active. */
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_TIME_CRITICAL);
    for (;;) {
        SDL_SemWait(work);
        if (worker_quit)
            break;
        worker_job(worker_arg);
        SDL_SemPost(done);
    }
    return 0;
}
int audio_worker_start(void (*job)(void *),void *arg) {
    if(!worker) return 0;
    worker_job=job;
    worker_arg=arg;
    SDL_SemPost(work);
    return 1;
}

void audio_worker_wait(void) { SDL_SemWait(done); }

typedef struct { int deck,frames; } DeckJob;
static void render_second_deck(void *arg) {
    const DeckJob *job=arg;
    decks[job->deck].render(buffer_b,job->frames,0);
}
void decks_close(void) {
    if (worker) {
        worker_quit = 1;
        SDL_SemPost(work);
        SDL_WaitThread(worker, NULL);
        worker = NULL;
    }
    if (work)
        SDL_DestroySemaphore(work);
    if (done)
        SDL_DestroySemaphore(done);
    work = done = NULL;
}
int deck_id(void) {
    return active;
}
int deck_state(void) {
    return state;
}
int deck_percent(void) {
    return (int)(blend * 100 + .5f);
}
const char *deck_title(void) {
    return decks[1 - active].project->name;
}
void deck_sync(void) {
    current_project = decks[active].project;
    if (handoff) {
        surface_unpin();
        ui.dirty|=take_edits[1-active]();
        discard_undo();
        previous_project = *decks[1 - active].project;
        previous_slot = ui.loadedslot;
        previous_dirty = ui.dirty;
        previous_valid = 1;
        if(previous_dirty) start_live_draft(&previous_project,previous_slot);
        ui.loadedslot = pending_slot;
        if (pending_slot >= 0)
            ui.slot = pending_slot;
        ui.dirty = incoming_dirty;
        handoff = 0;
    }
    ui.dirty|=take_edits[active]();
    if (following && state == 0 && !cue_loading()) {
        following = 0;
        int dirty = following_dirty;
        if(deck_cue(&following_project, following_slot)) incoming_dirty = dirty;
    }
}
void engine_init(void) {
    decks[0].init();
    decks[1].init();
    if (!worker) {
        worker_quit=0;
        work = SDL_CreateSemaphore(0);
        done = SDL_CreateSemaphore(0);
        if (work && done)
            worker = SDL_CreateThread(render_next, "Relay audio DSP", NULL);
        if(!worker) decks_close();
    }
}
void reset_transport(void) {
    cut_left=0;
    if(warm_thread) warm_cancelled=1;
    memset(output_peaks,0,sizeof output_peaks);
    output_dc[0]=output_dc[1]=0;
    clock_paused = 0;
    following = 0;
    state = 0;
    blend = 0;
    glide_left = 0;
    cancelling = 0;
    decks[active].reset();
}
void transport(void) {
    if (clock_paused) { clock_transport(1, 0); return; }
    if (state >= 2) {
        int mixing=state==3;
        if(mixing) {
            clock_play[active](0);
            clock_play[1-active](0);
            set_tempo[1-active](0);
        }
        following=0;
        state = 0;
        blend = 0;
        cancelling = 0;
        if(mixing) return;
    }
    decks[active].start();
}
void launch(int t, int s) {
    if (clock_paused) clock_transport(1, 0);
    decks[active].clip(t, s);
}
int rack0_stop_track_clip(int), rack1_stop_track_clip(int);
int stop_track_clip(int t) {
    return active ? rack1_stop_track_clip(t) : rack0_stop_track_clip(t);
}
void rack0_chain_swap(int,int), rack1_chain_swap(int,int);
void chain_swap(int a,int b) {
    if(active) rack1_chain_swap(a,b); else rack0_chain_swap(a,b);
}
void rack0_chain_resize(int,int), rack1_chain_resize(int,int);
void chain_resize(int pos,int delta) {
    if(active) rack1_chain_resize(pos,delta); else rack0_chain_resize(pos,delta);
}
void rack0_chain_splice(int,int), rack1_chain_splice(int,int);
void chain_splice(int pos, int delta) {
    if (active) rack1_chain_splice(pos, delta); else rack0_chain_splice(pos, delta);
}
void scene_launch(int s) {
    if (clock_paused) clock_transport(1, 0);
    decks[active].scene(s);
}
void rack0_audition_patch(int,int,int),rack1_audition_patch(int,int,int);
void rack0_audition_velocity(int,int,int,int),rack1_audition_velocity(int,int,int,int);
void audition_velocity(int t,int patch,int n,int vel) {
    if(active) rack1_audition_velocity(t,patch,n,vel);else rack0_audition_velocity(t,patch,n,vel);
}
void audition_patch(int t,int patch,int n) { if(active) rack1_audition_patch(t,patch,n); else rack0_audition_patch(t,patch,n); }
void preview(int t, int s, int r) {
    decks[active].preview(t, s, r);
}
int play_pad(int t, int s, int n, int rec) {
    return decks[active].pad(t, s, n, rec);
}
void rack0_pin_rack_samples(uint8_t *),rack1_pin_rack_samples(uint8_t *);
void pin_deck_samples(uint8_t pinned[BANK]) {
    if(active==0 || state) rack0_pin_rack_samples(pinned);
    if(active==1 || state) rack1_pin_rack_samples(pinned);
    if(warm_thread) for(int k=0;k<PATCHES*PATCH_MEDIA;k++) {
        int i=sample_by_name(project_media(decks[1-active].project,k));
        if(i>=0) pinned[i]=1;
    }
    if(following) for(int k=0;k<PATCHES*PATCH_MEDIA;k++) {
        int i=sample_by_name(project_media(&following_project,k));
        if(i>=0) pinned[i]=1;
    }
}
void patch_samples(void) {
    decks[active].samples();
}
void meters(Meter *m) {
    decks[active].meters(m);
    m->output_reduction=output_reduction;
    memcpy(m->output,output_peaks,sizeof output_peaks);
    if(state==3) m->running|=running[1-active]();
}
int rack0_midi_patch(int),rack1_midi_patch(int);
int rack0_sampler_has_zones(int),rack1_sampler_has_zones(int);
int sampler_has_zones(int patch) {return active?rack1_sampler_has_zones(patch):rack0_sampler_has_zones(patch); }
void rack0_midi_expression(int,int,int,int),rack1_midi_expression(int,int,int,int);
void midi_expression(int track,int kind,int note,int value) {
    if(active) rack1_midi_expression(track,kind,note,value);
    else rack0_midi_expression(track,kind,note,value);
}
int rack0_midi_keys_control(int,int),rack1_midi_keys_control(int,int);
int midi_patch(int t) {return active?rack1_midi_patch(t):rack0_midi_patch(t);}
int midi_keys_control(int t,int cc) {return active?rack1_midi_keys_control(t,cc):rack0_midi_keys_control(t,cc);}
void midi_note(int t, int n, int v) {
    decks[active].note(t, n, v);
}
int rack0_record_midi_event(int,int,int,int), rack1_record_midi_event(int,int,int,int);
void rack0_finish_midi_take(void), rack1_finish_midi_take(void);
int record_midi_event(int t, int s, int n, int v) {
    return active ? rack1_record_midi_event(t,s,n,v) : rack0_record_midi_event(t,s,n,v);
}
void rack0_stamp_midi_take(void),rack1_stamp_midi_take(void);
void stamp_midi_take(void) {
    if(active) rack1_stamp_midi_take();else rack0_stamp_midi_take();
    ui.dirty|=take_edits[active]();
}
void finish_midi_take(void) {
    if (active) rack1_finish_midi_take(); else rack0_finish_midi_take();
    ui.dirty|=take_edits[active]();
}
static SDL_atomic_t warm_done;
int deck_warming(void) {return warm_thread!=NULL;}
static int warm_rack(void *arg) {
    Deck *d=arg;
    d->reset();
    SDL_AtomicSet(&warm_done,1);
    return 0;
}
int finish_deck_warm(int wait) {
    if(!warm_thread || (!wait && !SDL_AtomicGet(&warm_done))) return 0;
    SDL_WaitThread(warm_thread,NULL);
    SDL_LockAudioDevice(device);
    warm_thread=NULL;
    if(!wait && !warm_cancelled) {state=1;notice("Deck B ready");}
    SDL_UnlockAudioDevice(device);
    return 1;
}
int deck_cue(const Project *p, int slot) {
    /* A running fade can finish during WAV decoding. Archive the outgoing
       rack before reusing it, including when the user requested Recall. */
    static Project candidate;
    if(warm_thread) return 0;
    candidate=*p;
    p=&candidate;
    char error[104];
    SDL_UnlockAudioDevice(device);
    int ready=prepare_project_samples(p,error,sizeof error);
    SDL_LockAudioDevice(device);
    if(!ready) {notice(error);return 0;}
    do {
        if(handoff) {following=0;deck_sync();}
        SDL_UnlockAudioDevice(device);
        int safe=finish_live_draft();
        SDL_LockAudioDevice(device);
        if(!safe) {notice("Live draft write failed - check internal storage");return 0;}
    } while(handoff);
    if (state >= 2) {
        following_project = *p;
        following_slot = slot;
        following_dirty = slot < 0;
        following = 1;
        return 1;
    }
    // The inactive deck is invisible to the audio renderer until its reset is complete.
    following=0;cut_left=0;
    state = 0;
    Deck *next = &decks[1 - active];
    SDL_UnlockAudioDevice(device);
    *next->project = *p;
    if(device) {
        warm_cancelled=0;
        SDL_AtomicSet(&warm_done,0);
        warm_thread=SDL_CreateThread(warm_rack,"Relay prepare instruments",next);
    }
    if(!warm_thread) next->reset();
    SDL_LockAudioDevice(device);
    incoming_dirty = slot < 0;
    pending_slot = slot;
    blend = 0;
    if(!warm_thread) state = 1;
    return 1;
}
int deck_recall(void) {
    int dirty=previous_dirty;
    if (!previous_valid || !deck_cue(&previous_project, previous_slot)) return 0;
    if (following) following_dirty = dirty;
    else incoming_dirty = dirty;
    return 1;
}
int deck_cut_pending(void) {return cut_left>0 && state>=2;}
void deck_cut(void) {
    if(!state) return;
    if(state==1) state=2;
    cut_left=SR*12/1000;
    manual=cancelling=0;
}
void deck_go(int bars) {
    if (state != 1)
        return;
    cut_left=0;
    cancelling = 0;
    manual = 0;
    fade_bars = bars>0?bars:1;
    state = 2;
}
int deck_fader_target(void) {
    return state>=2 && manual ? manual_target : deck_percent();
}
void deck_manual(int pct) {
    cut_left=0;
    if (!state)
        return;
    if (state == 1) {
        cancelling = 0;
        manual = 1;
        state = 2;
    }
    cancelling=0;
    manual = 1;
    manual_target = bound(pct, 0, 100);
}
void deck_cancel(void) {
    cut_left=0;
    if(warm_thread) warm_cancelled=1;
    following = 0;
    if (state == 3) {
        cancelling = 1;
        manual = 1;
        manual_target = 0;
        return;
    }
    state = 0;
    blend = 0;
    manual_target = 0;
}
static void process(float *dst, int n) {
    int other = 1 - active;
    if (glide_left && !clock_paused) {
        glide_left = bound(glide_left - n, 0, glide_total);
        float b = decks[active].project->bpm;
        set_tempo[active](glide_left ? b + (glide_from - b) * glide_left / glide_total : 0);
    }

    if (state != 3) {
        decks[active].render(dst,n,1);
        return;
    }
    float bpm=tempo[active]();
    set_tempo[other](bpm);
    DeckJob second={other,n};
    int pending=audio_worker_start(render_second_deck,&second);
    decks[active].render(dst,n,0);
    if(pending) audio_worker_wait();
    else render_second_deck(&second);
    float step = cut_left ? (1-blend)/cut_left : manual ? (manual_target * .01f - blend) / fmaxf(n, SR * .012f) : bpm / (fade_bars * SR * 240.f);
    float start = blend;
    if (!clock_paused) blend = fmaxf(0, fminf(1, blend + step * n));
    if(cut_left && !clock_paused) {cut_left-=n;if(!cut_left) blend=1;}
    if (manual && fabsf(blend - manual_target * .01f) < .0005f)
        blend = manual_target * .01f;
    float ga = cosf(1.57079633f * start), gb = sinf(1.57079633f * start);
    float da = (cosf(1.57079633f * blend) - ga) / n, db = (sinf(1.57079633f * blend) - gb) / n;
    for (int i = 0; i < n; i++) {
        ga += da;
        gb += db;
        for (int c = 0; c < 2; c++)
            dst[i * 2 + c] = dst[i * 2 + c] * ga + buffer_b[i * 2 + c] * gb;
    }
    if (cancelling && blend <= .0005f) {
        clock_play[other](0);
        set_tempo[other](0);
        state = 0;
        blend = 0;
        cancelling = 0;
        return;
    }
    if (blend >= .999995f) {
        glide_from = bpm;
        glide_total = glide_left = (int)(SR * 240.f / glide_from);
        clock_play[active](0);
        active = other;
        state = 0;
        handoff = 1;
        manual_target = 0;
        blend = 0;
    }
}
static PeakCoeffs output_settings(void) {
    PeakCoeffs current=peak_coeffs(decks[active].project->output_limiter);
    if(state!=3) return current;
    return peak_interpolate(current,peak_coeffs(decks[1-active].project->output_limiter),blend);
}
void render(float *dst, int frames) {
    if(ui.library_only) {memset(dst,0,(size_t)frames*2*sizeof *dst);return;}
    while (frames) {
        int n = frames > 512 ? 512 : frames;
        if(state==2 && !clock_paused) {
            int until=decks[active].to_bar();
            if(until<=0) {
                decks[1-active].start();
                state=3;
            } else if(until<n) n=until;
        }
        if(state==3 && cut_left) {if(n>64) n=64;if(n>cut_left) n=cut_left;}
        int fading=state==3;
        PeakCoeffs start=output_settings();
        process(dst, n);
        PeakCoeffs end=fading?output_settings():start;
        /* Remove accumulated offset once, after the deck blend. A 10 Hz pole
           at 48 kHz keeps DC out of the performance chain and limiter. */
        for(int i=0;i<2*n;i+=2) {
            dst[i]-=output_dc[0];dst[i+1]-=output_dc[1];
            output_dc[0]+=.00130814f*dst[i];output_dc[1]+=.00130814f*dst[i+1];
        }
        output_reduction=master_fx(dst,n,tempo[active](),start,end);
        float left=0,right=0;
        for(int i=0;i<n;i++) {
            left=fmaxf(left,fabsf(dst[2*i]));
            right=fmaxf(right,fabsf(dst[2*i+1]));
        }
        float fall=peak_fall(n);
        track_peak(&output_peaks[0],left,n,fall);
        track_peak(&output_peaks[1],right,n,fall);
        dst += 2 * n;
        frames -= n;
    }
}
