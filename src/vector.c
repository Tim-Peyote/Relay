#include "relay.h"
#include <math.h>
#include <string.h>
// Seven octave bands, Fourier-truncated per pitch range. Custom tables live in the project.
enum { BANDS = 7 };
static int16_t wt[2][PATCHES][2][BANDS][WTFRAMES][WTSIZE + 1];
static int16_t factory[2][BANDS][WTFRAMES][WTSIZE + 1];
static int built;
static void fft(float *re, float *im, int inverse) {
    for (int i = 1, j = 0; i < WTSIZE; i++) {
        int bit = WTSIZE >> 1;
        while (j & bit) {
            j ^= bit;
            bit >>= 1;
        }
        j ^= bit;
        if (i < j) {
            float t = re[i];
            re[i] = re[j];
            re[j] = t;
            t = im[i];
            im[i] = im[j];
            im[j] = t;
        }
    }
    for (int n = 2; n <= WTSIZE; n *= 2) {
        float a = (inverse ? 1 : -1) * 6.2831853f / n, cr = cosf(a), ci = sinf(a);
        for (int i = 0; i < WTSIZE; i += n) {
            float wr = 1, wi = 0;
            for (int k = 0; k < n / 2; k++) {
                int j = i + k, h = j + n / 2;
                float tr = wr * re[h] - wi * im[h], ti = wi * re[h] + wr * im[h], r = re[j], v = im[j];
                re[h] = r - tr;
                im[h] = v - ti;
                re[j] = r + tr;
                im[j] = v + ti;
                float old = wr;
                wr = old * cr - wi * ci;
                wi = old * ci + wi * cr;
            }
        }
    }
}
static void spectrum(float *src, int16_t dst[BANDS][WTFRAMES][WTSIZE + 1], int frame) {
    float re[WTSIZE], im[WTSIZE] = {0};
    memcpy(re, src, sizeof re);
    fft(re, im, 0);
    for (int b = 0; b < BANDS; b++) {
        int limit = 127 >> b;
        float r[WTSIZE] = {0}, v[WTSIZE] = {0};
        for (int i = 1; i <= limit; i++) {
            r[i] = re[i];
            v[i] = im[i];
            r[WTSIZE - i] = re[WTSIZE - i];
            v[WTSIZE - i] = im[WTSIZE - i];
        }
        fft(r, v, 1);
        for (int i = 0; i < WTSIZE; i++)
            dst[b][frame][i] = lrintf(fmaxf(-1, fminf(1, r[i] / WTSIZE)) * 32767);
        dst[b][frame][WTSIZE] = dst[b][frame][0];
    }
}
void vector_prepare(int deck, int id, const Sound *s) {
    float src[WTSIZE];
    if (!built) {
        for (int o = 0; o < 2; o++)
            for (int f = 0; f < WTFRAMES; f++) {
                for (int j = 0; j < WTSIZE; j++) {
                    float p = 6.2831853f * j / WTSIZE, m = f / 15.f;
                    src[j] = o ? sinf(p + (1 + 4 * m) * sinf(p * 2)) * .77f
                               : (1 - m) * sinf(p) + m * (2.f * j / WTSIZE - 1);
                }
                spectrum(src, factory[o], f);
            }
        built = 1;
    }
    for (int o = 0; o < 2; o++)
        for (int f = 0; f < s->osc[o].frames; f++) {
            for (int j = 0; j < WTSIZE; j++) {
                int16_t v;
                memcpy(&v, s->osc[o].pcm[f][j], 2);
                src[j] = v / 32768.f;
            }
            spectrum(src, wt[deck][id][o], f);
        }
}
void vector_tables(int deck, int id, int o, int band, int frames, float morph, const int16_t **a,
                   const int16_t **b, float *frac) {
    const int16_t (*table)[WTSIZE + 1] = frames ? wt[deck][id][o][band] : factory[o][band];
    int n = frames ? frames : WTFRAMES;
    float z = morph * (n - 1);
    int f = (int)z, g = f + 1 < n ? f + 1 : f;
    *a = table[f];
    *b = table[g];
    *frac = z - f;
}
