#include "relay.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
void play_defaults(PlaySettings *p) {
    *p=(PlaySettings){.beat_length=2,.wt_env=50,.wt_decay=40};
    for(int i=0;i<SAMPLE_ZONES;i++) {p->zone[i].root=36+i*6;p->zone[i].split=96;}
}
void sound_defaults(Project *p) {
    memset(p->output_trim,48,sizeof p->output_trim);
    studio_defaults(p);
    strcpy(p->name, "Untitled");
    p->mic_gain = 30;
    for (int b=0;b<4;b++) p->master_eq[b] = (Band){(int[]){24,48,68,84}[b],18,28};
    for (int i=0;i<2;i++) p->master_ins[i] = (Insert){BYPASS,40,60};
    for (int i = 0; i < PATCHES; i++) {
        p->articulation[i]=ARTICULATION_DEFAULT;
        p->percussion[i]=DRUM_VOICE_DEFAULT;
        play_defaults(&p->play[i]);p->expression[i]=EXPRESSION_DEFAULT;
        p->sample_opts[i].end = 100;
        p->sample_opts[i].root = 60;
        Sound *s = &p->sound[i];
        s->unison = 2;
        s->detune = 24;
        s->blend = 42;
        s->lfo_depth = 27;
        s->lfo_rate = 21;
        s->sub = 16;
        uint8_t *d = s->dx;
        for (int j = 0; j < 6; j++) {
            uint8_t *o = d + j * 21;
            o[0] = 96;
            o[1] = 54;
            o[2] = 41;
            o[3] = 63;
            o[4] = 99;
            o[5] = 78;
            o[6] = 61;
            o[7] = 0;
            o[8] = 39;
            o[15] = 2;
            o[16] = j == 5 ? 98 : 76 + (j % 3) * 5;
            o[18] = 1 + (j + i) % 4;
            o[20] = 7;
        }
        for (int n = 0; n < 4; n++) {
            d[126 + n] = 75;
            d[130 + n] = 50;
        }
        d[134] = i % 32;
        d[135] = 3;
        d[137] = 32;
        d[144] = 24;
        memcpy(d + 145, "RELAY FM6 ", 10);
        d[155] = 63;
    }
}
void sanitize_dx(uint8_t *d) {
    for (int j = 0; j < 6; j++) {
        uint8_t *o = d + j * 21;
        const int max[] = {99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 3, 3, 7, 3, 7, 99, 1, 31, 99, 14};
        for (int k = 0; k < 21; k++)
            o[k] = bound(o[k], 0, max[k]);
    }
    const int max[] = {99, 99, 99, 99, 99, 99, 99, 99, 31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48};
    for (int k = 0; k < 19; k++)
        d[126 + k] = bound(d[126 + k], 0, max[k]);
}
int sounds_ok(const Project *p) {
    if (!memchr(p->name, 0, sizeof p->name) || p->mic_track >= TRACKS || p->mic_gain > 100 ||
        p->midi_out > 1 || p->midi_sync > 1)
        return 0;
    for (int t = 0; t < TRACKS; t++)
        if (!memchr(p->lane_name[t], 0, sizeof p->lane_name[t]))
            return 0;
    for (int i = 0; i < SCENES; i++)
        if (!memchr(p->scene_name[i], 0, sizeof p->scene_name[i]))
            return 0;
    for (int k = 0; k < PATCHES; k++) {
        const ExpressionMap *map=&p->expression[k];
        if(map->bend_range>24 || map->pressure_target>EXPR_POSITION || map->wheel_target>EXPR_POSITION ||
           map->pressure_depth>100 || map->wheel_depth>100) return 0;
        SampleEdit e=p->sample_edit[k];
        for(int j=0;j<31;j++) if(e.offset[j]<-45 || e.offset[j]>45) return 0;
        const PlaySettings *play=&p->play[k];
        if(play->width>100 || play->legato>1 || play->glide>100 || play->beat_length>5 || play->keymap>1 || play->wt_env>100 || play->wt_decay>100) return 0;
        for(int z=0;z<SAMPLE_ZONES;z++) {
            const SampleZone *zone=&play->zone[z];
            if(zone->root>120 || zone->split<1 || zone->split>127 || zone->choke>4) return 0;
            for(int l=0;l<ZONE_LAYERS;l++) if(!memchr(zone->wav[l],0,sizeof zone->wav[l])) return 0;
        }
        if(e.mode>SAMPLE_BEATS || e.slices>4 || e.tune>48 || e.fine>100 || e.loop_in>=e.loop_out ||
           e.loop_out>100 || e.fade>100 || e.stereo>1) return 0;
        if (p->sample_opts[k].end < 1 || p->sample_opts[k].end > 100 || p->sample_opts[k].root > 120 ||
            p->sample_opts[k].loop > 1 || p->sample_opts[k].reverse > 1)
            return 0;
        const Sound *s = &p->sound[k];
        if(modern_engine(p->patch[k].type) && s->layers.tag==LAYER_TAG) {
            const LayerSettings *m=&s->layers;
            for(int j=0;j<2;j++)
                if(m->mode[j]>3 || m->attack[j]>100 || m->decay[j]>100 || m->motion[j]>100) return 0;
            if(m->detail_b>100 || m->cross>100) return 0;
            for(int j=0;j<2;j++)
                if(s->routes[j].source>ROUTE_PRESSURE || s->routes[j].target>=MOD_TARGETS || s->routes[j].amount>98) return 0;
        }
        uint8_t test[156];
        memcpy(test, s->dx, 156);
        sanitize_dx(test);
        if (memcmp(test, s->dx, 156))
            return 0;
        if (s->unison < 1 || s->unison > 4 || s->detune > 100 || s->blend > 100 || s->warp > 100 ||
            s->lfo_rate > 100 || s->lfo_depth > 100 || s->sub > 100)
            return 0;
        for (int i = 0; i < 2; i++)
            if (s->osc[i].frames > WTFRAMES || !memchr(s->osc[i].name, 0, 18))
                return 0;
    }
    const uint8_t *notes = &p->chord[0][0][0][0], *lengths = &p->lengths[0][0][0][0];
    for (size_t i = 0; i < sizeof p->chord; i++)
        if (notes[i] > 120)
            return 0;
    for (size_t i = 0; i < sizeof p->lengths; i++)
        if (lengths[i] > STEPS)
            return 0;
    return 1;
}
int dx_from_file(Sound *s, const char *file, int index) {
    FILE *f = fopen(file, "rb");
    if (!f)
        return 0;
    uint8_t buf[4105];
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    int bulk = n == 4104 && buf[3] == 9 && buf[4] == 32 && buf[5] == 0,
        single = n == 163 && buf[3] == 0 && buf[4] == 1 && buf[5] == 27;
    if ((!bulk && !single) || buf[0] != 240 || buf[1] != 67 || buf[2] > 15 || buf[n - 1] != 247)
        return 0;
    int sum = 0;
    for (size_t i = 6; i < n - 1; i++) {
        if (buf[i] > 127)
            return 0;
        sum += buf[i];
    }
    if (sum & 127)
        return 0;
    if (bulk)
        dx_unpack(buf + 6 + 128 * bound(index, 0, 31), s->dx);
    else {
        memcpy(s->dx, buf + 6, 155);
        s->dx[155] = 63;
    }
    sanitize_dx(s->dx);
    return 1;
}
int wave_from_file(WaveBank *w, const char *file) {
    FILE *f = fopen(file, "rb");
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fclose(f);
    if (size <= 0 || size > 8 * 1024 * 1024)
        return 0;
    SDL_AudioSpec spec;
    Uint8 *raw;
    Uint32 len;
    if (!SDL_LoadWAV(file, &spec, &raw, &len))
        return 0;
    SDL_AudioCVT cvt;
    int ok =
        SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq, AUDIO_F32SYS, 1, spec.freq) >= 0;
    cvt.buf = ok ? malloc(len * cvt.len_mult) : NULL;
    cvt.len = len;
    if (cvt.buf)
        memcpy(cvt.buf, raw, len);
    SDL_FreeWAV(raw);
    if (!cvt.buf)
        return 0;
    if (SDL_ConvertAudio(&cvt) || cvt.len_cvt < 32) {
        free(cvt.buf);
        return 0;
    }
    float *src = (float *)cvt.buf;
    int n = cvt.len_cvt / 4, cycles = n >= 2048 && n % 2048 == 0 ? n / 2048 : 1, period = n / cycles;
    w->frames = bound(cycles, 1, WTFRAMES);
    for (int z = 0; z < w->frames; z++) {
        int frame = w->frames == 1 ? 0 : z * (cycles - 1) / (w->frames - 1);
        for (int i = 0; i < WTSIZE; i++) {
            double a = i * (double)period / WTSIZE;
            int j = (int)a;
            float x = src[frame * period + j] +
                      (src[frame * period + (j + 1) % period] - src[frame * period + j]) * (a - j);
            int16_t v = (int16_t)lrintf(fmaxf(-1, fminf(1, x)) * 32767);
            memcpy(w->pcm[z][i], &v, 2);
        }
    }
    const char *base = strrchr(file, '/');
    snprintf(w->name, sizeof w->name, "%.17s", base ? base + 1 : file);
    free(cvt.buf);
    return 1;
}
