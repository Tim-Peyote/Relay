#include "handheld.h"
#include "interface.h"
#include <alsa/asoundlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define MICMASK 8191
static int16_t micbuf[MICMASK + 1];
static SDL_atomic_t mr, mw, mrun, peak;
enum { MIC_TAKE_LIMIT=60*SR };
static int16_t take_pcm[MIC_TAKE_LIMIT];
static SDL_SpinLock take_lock;
static SDL_atomic_t taking,take_count,private_capture;
static int capture_max;
static unsigned capture_frames,capture_channels;
static snd_pcm_t *pcm;
static SDL_Thread *micthread;
static snd_mixer_t *mixer;
static snd_mixer_elem_t *els[3];
static long old[3][2];
static unsigned char saved_control[3][2];
static int channels[] = {1, 1, 2};
static void mic_route(int enable) {
    if (!brick_controls) return;
    const char *names[] = {"ADCL Input MIC1 Boost", "MIC1 gain volume", "ADC volume"};
    if (enable) {
        memset(saved_control,0,sizeof saved_control);
        if (snd_mixer_open(&mixer, 0) < 0)
            return;
        if (snd_mixer_attach(mixer, "hw:0") < 0 || snd_mixer_selem_register(mixer, NULL, NULL) < 0 ||
            snd_mixer_load(mixer) < 0) {
            snd_mixer_close(mixer);
            mixer = NULL;
            return;
        }
    }
    if (!mixer)
        return;
    for (int i = 0; i < 3; i++) {
        if (enable) {
            snd_mixer_selem_id_t *id;
            snd_mixer_selem_id_alloca(&id);
            snd_mixer_selem_id_set_name(id, names[i]);
            els[i] = snd_mixer_find_selem(mixer, id);
        }
        if (!els[i])
            continue;
        for (int c = 0; c < channels[i]; c++) {
            if(!enable && !saved_control[i][c]) continue;
            if (i == 0) {
                int val;
                if (enable) {
                    if (snd_mixer_selem_get_playback_switch(els[i], c, &val) < 0)
                        continue;
                    old[i][c] = val;saved_control[i][c]=1;
                }
                snd_mixer_selem_set_playback_switch(els[i], c, enable ? 1 : old[i][c]);
            } else {
                if (enable && snd_mixer_selem_get_playback_volume(els[i], c, &old[i][c]) < 0)
                    continue;
                if(enable) saved_control[i][c]=1;
                snd_mixer_selem_set_playback_volume(els[i], c, enable ? (i == 1 ? 20 : 150) : old[i][c]);
            }
        }
    }
    if (!enable) {
        snd_mixer_close(mixer);
        mixer = NULL;
    }
}
static int capture_thread(void *ignored) {
    (void)ignored;
    int16_t buf[512];
    while (SDL_AtomicGet(&mrun)) {
        int n = snd_pcm_readi(pcm, buf, 256);
        if (n < 0) {
            if (n != -EAGAIN && snd_pcm_recover(pcm, n, 1) < 0) {
                SDL_AtomicSet(&mrun, 0);
                break;
            }
            SDL_Delay(2);
            continue;
        }
        if(capture_channels==2) {
            for(int i=0;i<n;i++) buf[i]=(int16_t)(((int)buf[2*i]+buf[2*i+1])/2);
        }
        unsigned w = SDL_AtomicGet(&mw), r = SDL_AtomicGet(&mr);
        int level = 0;
        for (int i = 0; i < n; i++) {
            int v = abs(buf[i]);
            if (v > level)
                level = v;
            if (w - r <= MICMASK)
                micbuf[w++ & MICMASK] = buf[i];
        }
        if(SDL_AtomicGet(&taking)) {
            SDL_AtomicLock(&take_lock);
            if(SDL_AtomicGet(&taking)) {
                int count=SDL_AtomicGet(&take_count),copy=bound(n,0,MIC_TAKE_LIMIT-count);
                memcpy(take_pcm+count,buf,(size_t)copy*sizeof *buf);
                SDL_AtomicSet(&take_count,count+copy);
            }
            SDL_AtomicUnlock(&take_lock);
        }
        capture_frames += n;
        if (level > capture_max)
            capture_max = level;
        SDL_AtomicSet(&mw, w);
        SDL_AtomicSet(&peak, level);
    }
    return 0;
}
int mic_open(void) {
    if (micthread)
        mic_close();
    mic_route(1);
    const char *source = getenv("RELAY_CAPTURE_PCM");
    if (!source || !*source) source = brick_controls ? "hw:0,0" : "default";
    if (snd_pcm_open(&pcm, source, SND_PCM_STREAM_CAPTURE, SND_PCM_NONBLOCK) < 0) {
        mic_route(0);
        return 0;
    }
    snd_pcm_hw_params_t *hw;
    snd_pcm_hw_params_alloca(&hw);
    unsigned rate = SR;capture_channels=1;
    snd_pcm_uframes_t period = 512, buffer = 4096;
    if (snd_pcm_hw_params_any(pcm, hw) < 0 ||
        snd_pcm_hw_params_set_access(pcm, hw, SND_PCM_ACCESS_RW_INTERLEAVED) < 0 ||
        snd_pcm_hw_params_set_format(pcm, hw, SND_PCM_FORMAT_S16_LE) < 0 ||
        snd_pcm_hw_params_set_channels_near(pcm,hw,&capture_channels)<0 || capture_channels<1 || capture_channels>2 ||
        snd_pcm_hw_params_set_rate_near(pcm, hw, &rate, NULL) < 0 || rate != SR ||
        snd_pcm_hw_params_set_period_size_near(pcm, hw, &period, NULL) < 0 ||
        snd_pcm_hw_params_set_buffer_size_near(pcm, hw, &buffer) < 0 || snd_pcm_hw_params(pcm, hw) < 0 ||
        snd_pcm_prepare(pcm) < 0) {
        snd_pcm_close(pcm);
        pcm = NULL;
        mic_route(0);
        return 0;
    }
    capture_max = 0;
    capture_frames = 0;
    SDL_AtomicSet(&mr, 0);
    SDL_AtomicSet(&mw, 0);
    SDL_AtomicSet(&mrun, 1);
    micthread = SDL_CreateThread(capture_thread, "Brick microphone", NULL);
    if (!micthread) {
        mic_close();
        return 0;
    }
    return 1;
}
void mic_close(void) {
    SDL_AtomicSet(&mrun, 0);
    if (micthread) {
        SDL_WaitThread(micthread, NULL);
        micthread = NULL;
        fprintf(stderr, "Mic capture: %u frames; peak %d/32768\n", capture_frames, capture_max);
    }
    if (pcm) {
        snd_pcm_close(pcm);
        pcm = NULL;
    }
    mic_route(0);
    SDL_AtomicSet(&peak, 0);
}
int mic_on(void) {return SDL_AtomicGet(&mrun) && !SDL_AtomicGet(&private_capture);}
int mic_take_frames(void) {return SDL_AtomicGet(&take_count);}
int mic_take_begin(void) {
    if(SDL_AtomicGet(&taking) || nsamples>=BANK) return 0;
    if(!mic_on()) {
        SDL_AtomicSet(&private_capture,1);
        if(!mic_open()) {SDL_AtomicSet(&private_capture,0);return 0;}
    }
    SDL_AtomicSet(&take_count,0);SDL_AtomicSet(&taking,1);return 1;
}
int mic_take_finish(int save) {
    SDL_AtomicLock(&take_lock);SDL_AtomicSet(&taking,0);
    int count=mic_take_frames();SDL_AtomicUnlock(&take_lock);
    if(SDL_AtomicGet(&private_capture)) {mic_close();SDL_AtomicSet(&private_capture,0);}
    int id=save && count>=2?store_mic_sample(take_pcm,count):-1;
    if(!save || id>=0) SDL_AtomicSet(&take_count,0);
    return id;
}
float mic_peak(void) { return SDL_AtomicGet(&peak) / 32768.f; }
float mic_frame(void) {
    unsigned r = SDL_AtomicGet(&mr), w = SDL_AtomicGet(&mw);
    if (r == w)
        return 0;
    float val = micbuf[r & MICMASK] / 32768.f;
    SDL_AtomicSet(&mr, r + 1);
    return val;
}
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <poll.h>
#include <unistd.h>
static int raw_in=-1,raw_out=-1;
static SDL_atomic_t raw_writable;
static snd_midi_event_t *decoder;
static void raw_poll(void);
static void raw_close(void);
static int raw_flush(void);
static uint8_t pending[128*3];
static size_t pending_at,pending_end;
static snd_seq_t *seq;
static int port;
static uint32_t scan_at;
typedef struct {
    uint8_t ch, n, v;
} MidiOut;
static MidiOut queue[1024];
static unsigned mqhead, mqtail;
static SDL_SpinLock queue_lock;
static int panic, scan_hardware;
static SDL_mutex *seq_lock;
static SDL_sem *out_wake;
static SDL_Thread *out_thread;
static SDL_atomic_t out_stop;
static int send_output(void);
static int output_thread(void *unused) {
    (void)unused;
    while(!SDL_AtomicGet(&out_stop)) {
        SDL_SemWait(out_wake);
        while(send_output()==128) {}
    }
    return 0;
}
int midi_start_output(void) {
    if(out_thread) return 1;
    seq_lock=SDL_CreateMutex();out_wake=SDL_CreateSemaphore(0);
    SDL_AtomicSet(&out_stop,0);
    if(seq_lock && out_wake) out_thread=SDL_CreateThread(output_thread,"Relay MIDI out",NULL);
    if(out_thread) return 1;
    if(out_wake) SDL_DestroySemaphore(out_wake);
    if(seq_lock) SDL_DestroyMutex(seq_lock);
    out_wake=NULL;seq_lock=NULL;
    return 0;
}
int midi_ready(void) { return seq != NULL || raw_in>=0 || SDL_AtomicGet(&raw_writable); }
void midi_emit(int t, int n, int v) {
    if (!seq && !SDL_AtomicGet(&raw_writable)) return;
    /* Both render threads can emit at the same instant during a crossfade. */
    SDL_AtomicLock(&queue_lock);
    if(!seq && !SDL_AtomicGet(&raw_writable)) {SDL_AtomicUnlock(&queue_lock);return;}
    int wake=mqhead==mqtail;
    if (mqhead - mqtail >= 1024) panic = 1;
    else queue[mqhead++ & 1023] = (MidiOut){t, n, v};
    SDL_AtomicUnlock(&queue_lock);
    if(wake && out_wake) SDL_SemPost(out_wake);
}
static char port_name[2][48];
const char *midi_connection(int output) {
    if(!seq && scan_hardware) return (output?raw_out:raw_in)>=0?port_name[output]:"No device";
    return !seq?"Unavailable":port_name[output][0]?port_name[output]:"No device";
}
static void discover(void) {
    if(seq_lock) SDL_LockMutex(seq_lock);
    int had_input=port_name[0][0]!=0;
    memset(port_name,0,sizeof port_name);
    snd_seq_client_info_t *ci;
    snd_seq_port_info_t *pi;
    snd_seq_client_info_alloca(&ci);
    snd_seq_port_info_alloca(&pi);
    snd_seq_client_info_set_client(ci, -1);
    while (snd_seq_query_next_client(seq, ci) >= 0) {
        int c = snd_seq_client_info_get_client(ci);
        if (c == snd_seq_client_id(seq) || c < 16)
            continue;
        snd_seq_port_info_set_client(pi, c);
        snd_seq_port_info_set_port(pi, -1);
        while (snd_seq_query_next_port(seq, pi) >= 0) {
            int p = snd_seq_port_info_get_port(pi);
            unsigned caps = snd_seq_port_info_get_capability(pi);
            if (!(snd_seq_port_info_get_type(pi) & SND_SEQ_PORT_TYPE_HARDWARE))
                continue;
            for(int out=0;out<2;out++) {
                unsigned needed=out?(SND_SEQ_PORT_CAP_WRITE|SND_SEQ_PORT_CAP_SUBS_WRITE):
                                    (SND_SEQ_PORT_CAP_READ|SND_SEQ_PORT_CAP_SUBS_READ);
                if((caps&needed)!=needed) continue;
                snd_seq_addr_t us={(unsigned char)snd_seq_client_id(seq),(unsigned char)port};
                snd_seq_addr_t peer={(unsigned char)c,(unsigned char)p};
                snd_seq_port_subscribe_t *sub=NULL;
                if(snd_seq_port_subscribe_malloc(&sub)<0) continue;
                snd_seq_port_subscribe_set_sender(sub,out?&us:&peer);
                snd_seq_port_subscribe_set_dest(sub,out?&peer:&us);
                int ok=snd_seq_get_port_subscription(seq,sub)>=0 || snd_seq_subscribe_port(seq,sub)>=0;
                snd_seq_port_subscribe_free(sub);
                if(ok && !port_name[out][0]) snprintf(port_name[out],sizeof port_name[out],"%s",snd_seq_client_info_get_name(ci));
            }
        }
    }
    if(seq_lock) SDL_UnlockMutex(seq_lock);
    if(had_input && !port_name[0][0]) {
        SDL_LockAudioDevice(device);
        for(int t=0;t<TRACKS;t++) {midi_cc(t,121,0);midi_cc(t,123,0);}
        SDL_UnlockAudioDevice(device);
    }
}
int midi_init(int hardware) {
    scan_hardware=hardware;scan_at=SDL_GetTicks();
    if ((hardware && access("/dev/snd/seq",F_OK)!=0) ||
        snd_seq_open(&seq, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK) < 0) {
        if(hardware) fprintf(stderr,"MIDI: no sequencer, watching raw MIDI ports\n");
        seq = NULL;
        return -1;
    }
    snd_seq_set_client_name(seq, hardware ? "Relay" : "Relay MIDI test");
    port = snd_seq_create_simple_port(seq, "Session",
                                      SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_WRITE |
                                          SND_SEQ_PORT_CAP_SUBS_READ | SND_SEQ_PORT_CAP_SUBS_WRITE,
                                      SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
    if (port < 0) {
        snd_seq_close(seq);
        seq = NULL;
        return -1;
    }
    if(hardware) {
        snd_seq_connect_from(seq,port,SND_SEQ_CLIENT_SYSTEM,SND_SEQ_PORT_SYSTEM_ANNOUNCE);
        discover();midi_start_output();
    }
    scan_at = SDL_GetTicks() + 4000;
    return snd_seq_client_id(seq);
}
uint8_t midi_damper[TRACKS];
void midi_cc(int t, int cc, int v) {
    if(t<0 || t>=TRACKS) return;
    Track *a = &song.track[t];
    int val = bound(v * 100 / 127, 0, 100);
    if(cc==1) {midi_expression(t,MIDI_WHEEL,0,v);return;}
    if((cc>=16 && cc<=19) || cc==80) {
        int id=midi_patch(t);
        if(song.patch[id].type!=GRANULAR) return;
        Articulation *art=&song.articulation[id];
        uint8_t *map[]={&art->grain_position,&song.patch[id].tone,&song.sound[id].lfo_rate,&song.patch[id].shape};
        uint8_t *dst=cc==80?&art->grain_freeze:map[cc-16];
        if(cc==80) val=v>=64;
        if(*dst==val) return;
        *dst=val;mark_preset_edit(&song,id);
    } else if (cc == 7)
        a->level = val;
    else if (cc == 10)
        a->pan = val;
    else if (cc == 91)
        a->aux[1] = val;
    else if (cc == 93)
        a->aux[0] = val;
    else if (cc == 74) {
        int patch=midi_patch(t);
        if(song.patch[patch].cutoff==val) return;
        song.patch[patch].cutoff=val;
        mark_preset_edit(&song,patch);
    } else if(cc==64 || cc==121 || cc==120 || cc==123) {
        if(cc==64 || cc==121) midi_damper[t]=(cc==64 && v>=64);
        if(midi_keys_control(t,cc)) ui.dirty=1;
        return;
    } else
        return;
    ui.dirty = 1;
}
void midi_clock(int type) {
    static uint64_t group;
    static int pulses;
    if (!song.midi_sync) return;
    if (type == SND_SEQ_EVENT_START || type == SND_SEQ_EVENT_CONTINUE) {
        clock_transport(1, type == SND_SEQ_EVENT_START);
        group = SDL_GetPerformanceCounter();
        pulses = 0;
    }
    if (type == SND_SEQ_EVENT_STOP) {
        Meter m;meters(&m);
        if(m.running) clock_transport(0,0);
    }
    if (type == SND_SEQ_EVENT_CLOCK && ++pulses >= 24) {
        uint64_t now = SDL_GetPerformanceCounter();
        double dt = (double)(now - group) / SDL_GetPerformanceFrequency();
        if (group && dt > .24 && dt < 1.51)
            song.bpm = bound(lrint(60 / dt), 40, 240);
        group = now;
        pulses = 0;
    }
}
/* Called while the audio device is locked, once per small input batch. */
static void dispatch_event(snd_seq_event_t *e) {
    if (e->type == SND_SEQ_EVENT_NOTEON || e->type == SND_SEQ_EVENT_NOTEOFF) {
        int t = e->data.note.channel;
        if (t < TRACKS) {
            int v = e->type == SND_SEQ_EVENT_NOTEON ? e->data.note.velocity : 0;
            midi_note(t, e->data.note.note, v);
            int armed = ui.padrec && ui.modal == PADS && t == ui.track;
            if (record_midi_event(t, armed ? ui.scene : -1, e->data.note.note, v)) ui.dirty = 1;
        }
    } else if(e->type==SND_SEQ_EVENT_PITCHBEND || e->type==SND_SEQ_EVENT_CHANPRESS) {
        midi_expression(e->data.control.channel,e->type==SND_SEQ_EVENT_PITCHBEND?MIDI_BEND:MIDI_PRESSURE,0,e->data.control.value);
    } else if(e->type==SND_SEQ_EVENT_KEYPRESS) {
        midi_expression(e->data.note.channel,MIDI_KEY_PRESSURE,e->data.note.note,e->data.note.velocity);
    } else if (e->type == SND_SEQ_EVENT_CONTROLLER && e->data.control.channel < TRACKS)
        midi_cc(e->data.control.channel, e->data.control.param,
                bound(e->data.control.value, 0, 127));
    else if (e->type == SND_SEQ_EVENT_PGMCHANGE && e->data.control.channel < TRACKS) {
        song.track[e->data.control.channel].patch = bound(e->data.control.value, 0, PATCHES - 1);
        ui.dirty = 1;
    } else
        midi_clock(e->type);
}
static void receive_event(snd_seq_event_t *e) {
    if(ui.library_only) return;
    SDL_LockAudioDevice(device);
    deck_sync();dispatch_event(e);
    SDL_UnlockAudioDevice(device);
}
void midi_poll(void) {
    if (!seq) {
        if(scan_hardware) raw_poll();
        return;
    }
    uint32_t now = SDL_GetTicks();
    if (scan_hardware && (int32_t)(now - scan_at) >= 0) {
        discover();
        scan_at = now + 4000;
    }
    int limit = 128;
    while(limit--) {
        snd_seq_event_t *source,copy;
        if(seq_lock) SDL_LockMutex(seq_lock);
        int received=snd_seq_event_input(seq,&source);
        if(received>=0) copy=*source;
        if(seq_lock) SDL_UnlockMutex(seq_lock);
        if(received<0) break;
        snd_seq_event_t *e=&copy;
        if(scan_hardware && e->source.client==SND_SEQ_CLIENT_SYSTEM &&
           (e->type==SND_SEQ_EVENT_PORT_START || e->type==SND_SEQ_EVENT_PORT_EXIT || e->type==SND_SEQ_EVENT_PORT_CHANGE)) {
            discover();continue;
        }
        receive_event(e);
    }
    if(!out_thread) send_output();
}
static int send_output(void) {
    MidiOut local[128];
    int n = 0;
    SDL_AtomicLock(&queue_lock);
    int all = panic;
    if(all) mqtail=mqhead;
    else while (n < 128 && mqtail != mqhead)
        local[n++] = queue[mqtail++ & 1023];
    panic = 0;
    SDL_AtomicUnlock(&queue_lock);
    if(!n && !all) return 0;
    if(!seq) {
        for(int i=0;i<(all?32:n);i++) {
            pending[pending_end++]=all?0xb0|(i/2):0x90|local[i].ch;
            pending[pending_end++]=all?(i%2?120:123):local[i].n;
            pending[pending_end++]=all?0:local[i].v;
        }
        raw_flush();
        return n;
    }
    if(seq_lock) SDL_LockMutex(seq_lock);
    for (int i = 0; i < n + (all ? 2*TRACKS : 0); i++) {
        snd_seq_event_t ev;
        snd_seq_ev_clear(&ev);
        snd_seq_ev_set_source(&ev, port);
        snd_seq_ev_set_subs(&ev);
        snd_seq_ev_set_direct(&ev);
        if (i >= n)
            snd_seq_ev_set_controller(&ev, (i - n)/2, (i-n)%2 ? 120 : 123, 0);
        else if (local[i].v)
            snd_seq_ev_set_noteon(&ev, local[i].ch, local[i].n, local[i].v);
        else
            snd_seq_ev_set_noteoff(&ev, local[i].ch, local[i].n, 0);
        snd_seq_event_output_direct(seq, &ev);
    }
    if(seq_lock) SDL_UnlockMutex(seq_lock);
    return n;
}
/* Minimal firmware may ship raw USB MIDI nodes without /dev/snd/seq.
   Only the UI thread touches descriptors. Never open or write in render(). */
static void raw_close(void) {
    SDL_AtomicSet(&raw_writable,0);
    if(raw_in>=0) close(raw_in);
    if(raw_out>=0) close(raw_out);
    raw_in=raw_out=-1;
    if(decoder) snd_midi_event_free(decoder);
    decoder=NULL;
    pending_at=pending_end=0;
    SDL_AtomicLock(&queue_lock);
    mqtail=mqhead;panic=0;
    SDL_AtomicUnlock(&queue_lock);
}
static void raw_lost(void) {
    int had_input=raw_in>=0;
    raw_close();
    if(had_input) {
        SDL_LockAudioDevice(device);
        for(int t=0;t<TRACKS;t++) {midi_cc(t,121,0);midi_cc(t,123,0);}
        SDL_UnlockAudioDevice(device);
    }
    scan_at=SDL_GetTicks()+500;
}
static int raw_flush(void) {
    if(pending_at==pending_end) return 1;
    ssize_t n=write(raw_out,pending+pending_at,pending_end-pending_at);
    if(n<0) {
        if(errno!=EAGAIN && errno!=EINTR) raw_lost();
        return 0;
    }
    pending_at+=(size_t)n;
    if(pending_at!=pending_end) return 0;
    pending_at=pending_end=0;
    return 1;
}
static int raw_open(const char *node,int output) {
    int fd=open(node,O_NONBLOCK|O_CLOEXEC|(output?O_WRONLY:O_RDONLY));
    if(fd<0) return -1;
    unsigned card,port_id;
    snprintf(port_name[output],sizeof port_name[output],"Raw MIDI");
    if(sscanf(node,"/dev/snd/midiC%uD%u",&card,&port_id)==2) {
        char path[80],name[32]={0};
        snprintf(path,sizeof path,"/proc/asound/card%u/id",card);
        FILE *f=fopen(path,"r");
        if(f) {if(fgets(name,sizeof name,f))name[strcspn(name,"\r\n")]=0;fclose(f);}
        snprintf(port_name[output],sizeof port_name[output],"%.23s  C%u D%u",*name?name:"MIDI",card,port_id);
    }
    return fd;
}
static void raw_poll(void) {
    uint32_t now=SDL_GetTicks();
    if((raw_in<0 || raw_out<0) && (int32_t)(now-scan_at)>=0) {
        int before_in=raw_in,before_out=raw_out;
        scan_at=now+2000;
        glob_t nodes={0};
        if(!glob("/dev/snd/midiC[0-9]*D[0-9]*",0,NULL,&nodes)) {
            for(size_t i=0;i<nodes.gl_pathc;i++) {
                if(raw_in<0) raw_in=raw_open(nodes.gl_pathv[i],0);
                if(raw_out<0) raw_out=raw_open(nodes.gl_pathv[i],1);
                if(raw_in>=0 && raw_out>=0) break;
            }
        }
        globfree(&nodes);
        if(raw_in>=0 && !decoder && snd_midi_event_new(256,&decoder)<0) {
            close(raw_in);raw_in=-1;
        }
        SDL_AtomicSet(&raw_writable,raw_out>=0);
        if(before_in!=raw_in || before_out!=raw_out)
            fprintf(stderr,"MIDI: raw input %s, output %s\n",raw_in>=0?"ready":"off",raw_out>=0?"ready":"off");
    }
    if(raw_in<0 && raw_out<0) return;
    struct pollfd fds[2]={{raw_in,POLLIN,0},{raw_out,POLLOUT,0}};
    if(poll(fds,2,0)<0) return;
    if((fds[0].revents|fds[1].revents)&(POLLERR|POLLHUP|POLLNVAL)) {raw_lost();return;}
    if(fds[0].revents&POLLIN) {
        uint8_t bytes[256];
        ssize_t n=read(raw_in,bytes,sizeof bytes);
        if(!n || (n<0 && errno!=EINTR && errno!=EAGAIN)) {raw_lost();return;}
        /* Decode running status, interleaved timing bytes and split messages
           outside the audio lock. Ignore SysEx here (bank import is manual). */
        snd_seq_event_t batch[16];int count=0;
        for(ssize_t i=0;i<n;i++) {
            snd_seq_event_t e={0};
            if(snd_midi_event_encode_byte(decoder,bytes[i],&e)>0 && !ui.library_only &&
               e.type!=SND_SEQ_EVENT_SYSEX && e.type!=SND_SEQ_EVENT_SENSING)
                batch[count++]=e;
            if(count && (count==16 || i+1==n)) {
                SDL_LockAudioDevice(device);deck_sync();
                for(int j=0;j<count;j++) dispatch_event(&batch[j]);
                SDL_UnlockAudioDevice(device);count=0;
            }
        }
    }
    if((fds[1].revents&POLLOUT) && raw_flush()) {
        for(int batch=0;batch<4 && raw_out>=0;batch++)
            if(send_output()<128 || pending_end) break;
    }
}
void midi_close(void) {
    if(!seq) {
        if(raw_out>=0 && raw_flush()) {
            SDL_AtomicLock(&queue_lock);panic=1;SDL_AtomicUnlock(&queue_lock);
            send_output();
        }
        raw_close();scan_hardware=0;
    }
    if (seq) {
        if(out_thread) {
            SDL_AtomicSet(&out_stop,1);SDL_SemPost(out_wake);
            SDL_WaitThread(out_thread,NULL);out_thread=NULL;
            SDL_DestroySemaphore(out_wake);SDL_DestroyMutex(seq_lock);
            out_wake=NULL;seq_lock=NULL;
        }
        SDL_AtomicLock(&queue_lock);
        panic = 1;
        SDL_AtomicUnlock(&queue_lock);
        midi_poll();
        snd_seq_close(seq);
        seq = NULL;
    }
}
