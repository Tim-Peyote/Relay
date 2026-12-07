#include <stddef.h>
#include <string.h>
#include "synth.h"
#include "exp2.h"
#include "sin.h"
#include "freqlut.h"
#include "controllers.h"
#include "dx7note.h"
#include "lfo.h"
#include "patch.h"
struct DXVoice {
    Dx7Note note;
    Lfo lfo;
    int32_t block[N];
    int pos;
    bool released;
};
static DXVoice dx[96];

extern "C" void dx_init() {
    Freqlut::init(48000);
    Exp2::init();
    Sin::init();
    Lfo::init(48000);
    PitchEnv::init(48000);
}
extern "C" void dx_trigger(int id, const unsigned char *p, int n, int vel) {
    DXVoice &v = dx[id];
    v = DXVoice{};
    v.note.init((const char *)p, n + (int)p[144] - 24, vel);
    v.lfo.reset((const char *)p + 137);
    v.lfo.keydown();
}
extern "C" float dx_sample(int id,int held,int32_t bend) {
    DXVoice &v = dx[id];
    if (!held && !v.released) {
        v.note.keyup();
        v.released = true;
    }
    if (!v.pos) {
        memset(v.block, 0, sizeof v.block);
        v.note.compute(v.block, v.lfo.getsample(), v.lfo.getdelay(), bend);
    }
    float x = v.block[v.pos] * (1.f / 16777216.f);
    v.pos = (v.pos + 1) & (N - 1);
    return x;
}
extern "C" void dx_unpack(const unsigned char *p, unsigned char *dst) {
    UnpackPatch((const char *)p, (char *)dst);
}
