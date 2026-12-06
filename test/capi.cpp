// C API so Python/numpy can drive RiftReverb for the impact analysis.
#include "../src/dsp/RiftDSP.hpp"
#include "plateau_map.hpp"
using namespace rift;

extern "C" {
void* tr_new(double sr) { auto* r = new RiftReverb(); r->setSampleRate(sr); return r; }
void tr_free(void* p) { delete (RiftReverb*)p; }
void tr_bend(void* p, int id, float v) { ((RiftReverb*)p)->setBend(id, v); }
int tr_num_bends() { return NUM_BENDS; }
const char* tr_label(int id) { return kBends[id].label; }
const char* tr_name(int id) { return kBends[id].name; }
float tr_min(int id) { return kBends[id].minV; }
float tr_max(int id) { return kBends[id].maxV; }
float tr_def(int id) { return kBends[id].defV; }
// knobs: size, decay, diffusion, modSpeed, modDepth, modShape, revHigh, revLow, tuned, preDelay
void tr_knobs(void* p, const float* k) {
    Knobs kn; kn.size = k[0]; kn.decay = k[1]; kn.diffusion = k[2]; kn.modSpeed = k[3];
    kn.modDepth = k[4]; kn.modShape = k[5]; kn.revHigh = k[6]; kn.revLow = k[7];
    kn.tuned = k[8] > 0.5f; kn.preDelay = k[9];
    Mapped m = mapKnobs(kn); applyRift(*(RiftReverb*)p, m, kn);
}
void tr_process(void* p, const float* in, float* outL, float* outR, int n) {
    auto* r = (RiftReverb*)p;
    for (int i = 0; i < n; ++i) { r->process(in[i], in[i]); outL[i] = (float)r->outL(); outR[i] = (float)r->outR(); }
}
}
