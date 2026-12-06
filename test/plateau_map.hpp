// Mirrors Plateau::getParameters() knob -> DSP mapping (no CV), so the
// harness drives both the stock Valley Dattorro and Rift identically.
#pragma once
#include <cmath>
#include <algorithm>

struct Knobs {
    float preDelay = 0.f;       // 0..0.5 s
    float inLow = 10.f, inHigh = 10.f;   // 0..10
    float size = 0.5f;          // 0..1
    float diffusion = 10.f;     // 0..10
    float decay = 0.54995f;     // 0.1..0.9999
    float revLow = 10.f, revHigh = 10.f; // 0..10
    float modSpeed = 0.f, modShape = 0.5f, modDepth = 0.5f; // 0..1, 0..1, 0..16
    bool tuned = false, diffuseInput = true, freeze = false;
};

struct Mapped {
    double size, preDelay, inLowPitch, inHighPitch, decay, diffusion;
    double revLowPitch, revHighPitch, modSpeed, modShape, modDepth;
};

template <typename T> static T cl(T x, T a, T b) { return std::min(std::max(x, a), b); }

inline Mapped mapKnobs(const Knobs& k) {
    Mapped m;
    float size = k.size;
    if (k.tuned) { size = 0.0025f * std::pow(2.f, size * 5.f); size = cl(size, 0.0025f, 2.5f); }
    else { size *= size; size = 0.01f + size * (4.0f - 0.01f); size = cl(size, 0.01f, 4.0f); }
    m.size = size;
    m.preDelay = cl(k.preDelay, 0.f, 1.f);
    float d = cl(k.decay, 0.1f, 0.9999f); d = 1.f - d; m.decay = 1.f - d * d;
    m.diffusion = cl(k.diffusion, 0.f, 10.f);
    m.inLowPitch = 10.f - cl(k.inLow + 5.f, 0.f, 10.f);   // Plateau adds +5 then flips
    m.inHighPitch = cl(k.inHigh + 5.f, 0.f, 10.f);
    m.revLowPitch = 10.f - cl(k.revLow + 5.f, 0.f, 10.f);
    m.revHighPitch = cl(k.revHigh + 5.f, 0.f, 10.f);
    float ms = cl(k.modSpeed, 0.f, 1.f); ms *= ms; m.modSpeed = ms * 99.f + 1.f;
    m.modShape = cl(0.001f + k.modShape * 0.998f, 0.001f, 0.999f);
    m.modDepth = cl(k.modDepth, 0.f, 16.f);
    return m;
}

// Works for both valley Dattorro and rift::RiftReverb (same method set, mapped names)
template <typename R> void applyValley(R& r, const Mapped& m, const Knobs& k) {
    r.setTimeScale(m.size); r.setPreDelay(m.preDelay);
    r.setInputFilterLowCutoffPitch(m.inLowPitch); r.setInputFilterHighCutoffPitch(m.inHighPitch);
    r.enableInputDiffusion(k.diffuseInput); r.setDecay(m.decay); r.setTankDiffusion(m.diffusion);
    r.setTankFilterLowCutFrequency(m.revLowPitch); r.setTankFilterHighCutFrequency(m.revHighPitch);
    r.setTankModSpeed(m.modSpeed); r.setTankModDepth(m.modDepth); r.setTankModShape(m.modShape);
}
template <typename R> void applyRift(R& r, const Mapped& m, const Knobs& k) {
    r.setTimeScale(m.size); r.setPreDelay(m.preDelay);
    r.setInputLowCutPitch(m.inLowPitch); r.setInputHighCutPitch(m.inHighPitch);
    r.enableInputDiffusion(k.diffuseInput); r.setDecay(m.decay); r.setDiffusion(m.diffusion);
    r.setTankLowCutPitch(m.revLowPitch); r.setTankHighCutPitch(m.revHighPitch);
    r.setModSpeed(m.modSpeed); r.setModDepth(m.modDepth); r.setModShape(m.modShape);
    r.freeze(k.freeze);
}
