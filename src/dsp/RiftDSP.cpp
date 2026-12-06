// RiftDSP.cpp — see RiftDSP.hpp. GPL-3.0-or-later.
#include "RiftDSP.hpp"

namespace rift {

constexpr double RiftReverb::kTankBase[8];
constexpr double RiftReverb::kTapBase[7];
constexpr double RiftReverb::kInBase[4];
constexpr double RiftReverb::kLfoBase[4];

RiftReverb::RiftReverb() {
    for (int i = 0; i < NUM_BENDS; ++i) {
        bend[i] = bendValue(i, kBends[i].defV);
        bendTarget[i] = bendCur[i] = kBends[i].defV;
    }
    setSampleRate(44100.0);
}

void RiftReverb::allocate() {
    const int64_t lineLen = (int64_t)(kMaxLineSeconds * sampleRate) + 8;
    const int64_t inLen = (int64_t)(kMaxInApfSeconds * sampleRate) + 8;
    lApf1 = AllpassFilter<double>(lineLen);
    lApf2 = AllpassFilter<double>(lineLen);
    rApf1 = AllpassFilter<double>(lineLen);
    rApf2 = AllpassFilter<double>(lineLen);
    lDly1 = InterpDelay<double>(lineLen);
    lDly2 = InterpDelay<double>(lineLen);
    rDly1 = InterpDelay<double>(lineLen);
    rDly2 = InterpDelay<double>(lineLen);
    for (auto& a : inApf) a = AllpassFilter<double>(inLen);
    preDelay = InterpDelay<double>((int64_t)(sampleRate * 1.05) + 16);
}

void RiftReverb::setSampleRate(double sr) {
    sampleRate = clampv(sr, 1000.0, 768000.0);
    // Plateau quirk: Dattorro1997Tank clamps its own sample rate to 44.1 kHz
    // (its maxSampleRate member is never raised), so above 44.1 kHz the tank
    // lengths, taps, LFO excursion, fade and output DC blocker are all computed
    // as if at 44.1 kHz, while the input diffusers use the real rate.
    // Rift keeps this so it sounds exactly like Plateau at default bends.
    tankRate = std::min(sampleRate, 44100.0);
    srScale = tankRate / kRefRate;
    inScale = sampleRate / kRefRate;
    fadeStep = 1.0 / tankRate;
    kGuardBlock = std::max(64, (int)(sampleRate * 0.05));           // 50 ms windows
    guardInRelease = std::exp(-1.0 / (0.3 * sampleRate));
    allocate();

    // Plateau quirk: Valley's one-pole filters don't recompute coefficients on a
    // sample-rate change, so the 20 Hz DC blockers keep 44.1 kHz coefficients.
    inDCL.setSampleRate(44100.0); inDCL.setCutoff(20.0);
    inDCR.setSampleRate(44100.0); inDCR.setCutoff(20.0);
    inLPF.setSampleRate(sampleRate);
    inHPF.setSampleRate(sampleRate);
    outDCL.setSampleRate(44100.0);
    outDCR.setSampleRate(44100.0);
    outDCL.setCutoff(bend[B_DC_CUT]);
    outDCR.setCutoff(bend[B_DC_CUT]);
    // Plateau quirk: the tank damping filters were never told the sample rate,
    // so they always compute their coefficients for 44.1 kHz. Kept for parity.
    lHiCut.setSampleRate(44100.0); rHiCut.setSampleRate(44100.0);
    lLoCut.setSampleRate(44100.0); rLoCut.setSampleRate(44100.0);

    timesDirty = coefsDirty = lfoDirty = true;
    setPreDelay(preDelaySec);
    clear();
}

void RiftReverb::clear() {
    inDCL.clear(); inDCR.clear(); inLPF.clear(); inHPF.clear();
    preDelay.clear();
    for (auto& a : inApf) a.clear();
    lApf1.clear(); lApf2.clear(); rApf1.clear(); rApf2.clear();
    lDly1.clear(); lDly2.clear(); rDly1.clear(); rDly2.clear();
    lHiCut.clear(); rHiCut.clear(); lLoCut.clear(); rLoCut.clear();
    outDCL.clear(); outDCR.clear();
    leftSum = rightSum = leftOut = rightOut = 0.0;
    inEnv = guardEnergy = prevGuardEnergy = guardPeak = 0.0;
    guardGain = guardCeiling = 1.0; guardStrikes = guardCount = 0; quietSamples = 0; wasQuiet = false; quietRef = 1.0;
}

void RiftReverb::setPreDelay(double s) {
    preDelaySec = s;
    preDelay.setDelayTime(s * sampleRate);
}

void RiftReverb::setTankHighCutPitch(double p) {
    if (p == tankHighPitch) return;
    tankHighPitch = p;
    double f = 440.0 * std::pow(2.0, p - 5.0);
    lHiCut.setCutoff(f); rHiCut.setCutoff(f);
}

void RiftReverb::setTankLowCutPitch(double p) {
    if (p == tankLowPitch) return;
    tankLowPitch = p;
    double f = 440.0 * std::pow(2.0, p - 5.0);
    lLoCut.setCutoff(f); rLoCut.setCutoff(f);
}

void RiftReverb::setModShape(double s) {
    if (s == modShape) return;
    modShape = s;
    for (auto& l : lfo) l.setRevPoint(s);
}

void RiftReverb::freeze(bool f) {
    frozen = f;
    fadeDir = f ? -1.0 : 1.0;
}

void RiftReverb::setSlew(double seconds) {
    // One-pole glide, advanced every kSlewBlock samples (1 = every sample;
    // longer blocks step the delay lengths and click, see test/clicktest.cpp).
    slewCoef = seconds <= 0.0 ? 0.0 : std::exp(-(double)kSlewBlock / (seconds * sampleRate));
}

void RiftReverb::setBend(int id, float v) {
    if (id < 0 || id >= NUM_BENDS) return;
    // Clamp to the tested range no matter what the caller sends (CV, presets...)
    if (!unclampedForTesting) v = clampv(v, kBends[id].minV, kBends[id].maxV);
    if (v == bendTarget[id]) return;
    bendTarget[id] = v;
    guardCeiling = 1.0;   // new settings: let the guard re-learn
    if (slewCoef == 0.0) { bendCur[id] = v; applyBend(id, v); }
    else bendsMoving = NUM_BENDS;   // tickSlew recounts on its next pass
}

// One-pole glide of every moving bend toward its target, in knob units (so
// octave-scaled lengths glide exponentially, like turning the knob slowly).
void RiftReverb::tickSlew() {
    if (bendsMoving == 0) return;   // nothing gliding: skip the loop entirely
    int moving = 0;
    for (int i = 0; i < NUM_BENDS; ++i) {
        const float t = bendTarget[i];
        float c = bendCur[i];
        if (c == t) continue;
        c = (float)(t + (c - t) * slewCoef);
        if (std::fabs(c - t) < 1e-6f * (kBends[i].maxV - kBends[i].minV)) c = t;
        bendCur[i] = c;
        applyBend(i, c);
        if (c != t) ++moving;
    }
    bendsMoving = moving;
}

void RiftReverb::applyBend(int id, float v) {
    double nv = bendValue(id, v);
    if (nv == bend[id]) return;
    bend[id] = nv;
    if (id <= B_IN_APF4 || id == B_REF_RATE || id == B_LFO_EXCURSION) timesDirty = true;
    if (id >= B_TANK_APF1_G && id <= B_IN_DIFF2) coefsDirty = true;
    if (id >= B_LFO1_RATE && id <= B_LFO4_RATE) lfoDirty = true;
    if (id == B_TWIST) { twistC = std::cos(nv); twistS = std::sin(nv); }
    if (id == B_DC_CUT) { outDCL.setCutoff(nv); outDCR.setCutoff(nv); }
}

void RiftReverb::updateTimes() {
    const double g = bend[B_REF_RATE];
    const double lineMax = (double)lDly1.length() - 4.0;
    const double k = timeScale * srScale * g;
    for (int i = 0; i < 8; ++i)
        lineTime[i] = clampv(kTankBase[i] * k * bend[B_L_APF1 + i], 0.0, lineMax);
    lDly1.setDelayTime(lineTime[LDLY1]);
    lDly2.setDelayTime(lineTime[LDLY2]);
    rDly1.setDelayTime(lineTime[RDLY1]);
    rDly2.setDelayTime(lineTime[RDLY2]);

    loopTripSamples = lineTime[LAPF1] + lineTime[LDLY1] + lineTime[LAPF2] + lineTime[LDLY2]
                    + lineTime[RAPF1] + lineTime[RDLY1] + lineTime[RAPF2] + lineTime[RDLY2];

    // Output taps scale with sample rate and global time, but (like Plateau)
    // NOT with Size — that mismatch is part of Plateau's character.
    for (int i = 0; i < 7; ++i)
        // stock position is Plateau's integer tap; bends scale it fractionally
        taps[i] = clampv((double)(long)(kTapBase[i] * srScale) * g * bend[B_TAP1 + i], 0.0, lineMax);
    for (int i = 0; i < 7; ++i) {
        const double t = clampv(taps[i], 0.0, lineMax - 1.0);
        tapI[i] = (int64_t)t;
        tapF[i] = t - (double)tapI[i];
    }

    const double inMax = (double)inApf[0].delay.length() - 4.0;
    for (int i = 0; i < 4; ++i)
        inApf[i].delay.setDelayTime(clampv(kInBase[i] * inScale * g * bend[B_IN_APF1 + i], 0.0, inMax));

    // (stock: 16 samples of excursion per unit of Mod Depth, scaled to the SR)
    lfoExcursionPerDepth = 16.0 * bend[B_LFO_EXCURSION] * srScale * g;
    timesDirty = false;
}

void RiftReverb::updateCoefs() {
    const double d = diffusion / 10.0;
    lApf1.setGain(bend[B_TANK_APF1_G] * d);
    rApf1.setGain(bend[B_TANK_APF1_G] * d);
    lApf2.setGain(bend[B_TANK_APF2_G] * d);
    rApf2.setGain(bend[B_TANK_APF2_G] * d);
    inApf[0].setGain(bend[B_IN_DIFF1]);
    inApf[1].setGain(bend[B_IN_DIFF1]);
    inApf[2].setGain(bend[B_IN_DIFF2]);
    inApf[3].setGain(bend[B_IN_DIFF2]);
    coefsDirty = false;
}

void RiftReverb::updateLfos() {
    for (int i = 0; i < 4; ++i)
        lfo[i].setFrequency(kLfoBase[i] * bend[B_LFO1_RATE + i] * modSpeed);
    lfoDirty = false;
}

void RiftReverb::process(double inL, double inR) {
    if (bendsMoving && ++slewPhase >= kSlewBlock) { slewPhase = 0; tickSlew(); }
    if (timesDirty) updateTimes();
    if (coefsDirty) updateCoefs();
    if (lfoDirty) updateLfos();

    // ---------------- input section (Dattorro::process) ----------------
    inDCL.input = inL;
    inDCR.input = inR;
    inLPF.setCutoff(inputHighCut);
    inHPF.setCutoff(inputLowCut);
    inLPF.input = inDCL.process() + inDCR.process();
    inHPF.input = inLPF.process();
    inHPF.process();
    preDelay.input = inHPF.output;
    preDelay.process();
    inApf[0].input = preDelay.output;
    inApf[1].input = inApf[0].process();
    inApf[2].input = inApf[1].process();
    inApf[3].input = inApf[2].process();
    const double feed = preDelay.output * (1.0 - diffuseInput) + inApf[3].process() * diffuseInput;

    // ---------------- tank (Dattorro1997Tank::process) ----------------
    const double exc = modDepth * lfoExcursionPerDepth;
    lApf1.delay.setDelayTime(lfo[0].process() * exc + lineTime[LAPF1]);
    lApf2.delay.setDelayTime(lfo[1].process() * exc + lineTime[LAPF2]);
    rApf1.delay.setDelayTime(lfo[2].process() * exc + lineTime[RAPF1]);
    rApf2.delay.setDelayTime(lfo[3].process() * exc + lineTime[RAPF2]);

    const double decay = frozen ? 1.0 : decayParam;
    const double split = bend[B_DECAY_SPLIT];
    const double inner = (split == 1.0) ? decay : std::pow(decay, split);
    const double outer = ((split == 1.0) ? decay : std::pow(decay, 2.0 - split)) * bend[B_LOOP_GAIN] * guardGain;

    leftSum += feed;
    rightSum += feed;

    lApf1.input = leftSum;
    lDly1.input = lApf1.process();
    lDly1.process();
    lHiCut.input = lDly1.output;
    lLoCut.input = lHiCut.process();
    lApf2.input = (lDly1.output * (1.0 - fade) + lLoCut.process() * fade) * inner;
    lDly2.input = lApf2.process();
    lDly2.process();

    rApf1.input = rightSum;
    rDly1.input = rApf1.process();
    rDly1.process();
    rHiCut.input = rDly1.output;
    rLoCut.input = rHiCut.process();
    rApf2.input = (rDly1.output * (1.0 - fade) + rLoCut.process() * fade) * inner;
    rDly2.input = rApf2.process();
    rDly2.process();

    // Figure-8 cross feedback. Twist = 0 is exactly Plateau; other angles
    // rotate L/R feedback (orthogonal, so it never adds energy by itself).
    // Rail: with Loop gain <= 1 it sits at 100. Stock Plateau legitimately
    // reaches ~70 inside the loop in tuned mode, so this never touches stock
    // behaviour; it only catches bent runaways (which otherwise climb to Inf)
    // and holds them at the loudness of Plateau's own loudest resonances.
    // With Loop gain > 1 the loop is meant to self-oscillate, so the rail drops
    // to a soft saturator that holds the drone near normal level.
    const double railLevel = bend[B_LOOP_GAIN] > 1.0 ? kOverdriveRail : kRail;
    const double a = lDly2.output, b = rDly2.output;
    rightSum = rail((twistC * a + twistS * b) * outer, railLevel);
    leftSum  = rail((twistC * b - twistS * a) * outer, railLevel);
    const double loopAbs = std::max(std::fabs(leftSum), std::fabs(rightSum));
    maxLoopAbs = std::max(maxLoopAbs, loopAbs);

    // ---- Runaway guard ----------------------------------------------------
    // Some bend combinations (short lines + fast modulation + coefficients
    // near 1) turn the tank into a parametric amplifier that keeps GROWING
    // with no input, even with Loop gain <= 1. The guard measures loop energy
    // in 50 ms windows; if, with the input silent, energy rises by >10% for
    // 4 windows in a row (200 ms), or the loop sits at 90% of the protective
    // rail, it pulls the loop gain down until the tail decays, then recovers.
    // Stock settings never grow without input, so the guard never touches
    // stock behaviour. It stands aside in Freeze and with Loop gain > 1
    // (sustain is the point there; the overdrive rail bounds those).
    inEnv = std::max(std::fabs(feed), inEnv * guardInRelease);
    quietSamples = (inEnv < 1e-3) ? quietSamples + 1 : 0;
    guardEnergy += loopAbs * loopAbs;
    guardPeak = std::max(guardPeak, loopAbs);
    if (++guardCount >= kGuardBlock) {
        const double e = guardEnergy / guardCount;
        const bool exempt = !runawayGuard || frozen || bend[B_LOOP_GAIN] > 1.0;
        // "quiet" only once the input has been silent for two full trips round
        // the figure-8 (a long tank keeps building for a while after the input
        // stops; that is normal and must not trip the guard).
        const bool quiet = quietSamples > 2.0 * loopTripSamples + 0.25 * sampleRate;
        if (quiet && !wasQuiet) quietRef = std::max(e, 1e-6);
        wasQuiet = quiet;
        // growing fast, or has climbed 10 dB above where the tail started
        const bool growing = e > 1e-4 && (e > prevGuardEnergy * 1.1 || (quiet && e > 10.0 * quietRef));
        const bool pinned = guardPeak > kRail * 0.9;
        if (!exempt && ((quiet && growing) || pinned)) {
            if (++guardStrikes >= kGuardStrikes) {
                // remember that this gain was too much for the current settings
                guardCeiling = std::min(guardCeiling, guardGain * 0.85);
                guardGain *= 0.5;
                guardStrikes = 0;
            }
        } else {
            if (!growing) guardStrikes = 0;
            guardGain = exempt ? 1.0 : std::min(guardCeiling, guardGain * 1.02 + 0.001);
        }
        guardGain = std::max(guardGain, 0.02);
        prevGuardEnergy = e;
        guardEnergy = 0.0; guardPeak = 0.0; guardCount = 0;
    }

    double l = lApf1.output;
    l += lDly1.tapPre(tapI[0], tapF[0]);
    l += lDly1.tapPre(tapI[1], tapF[1]);
    l -= lApf2.delay.tapPre(tapI[2], tapF[2]);
    l += lDly2.tapPre(tapI[3], tapF[3]);
    l -= rDly1.tapPre(tapI[4], tapF[4]);
    l -= rApf2.delay.tapPre(tapI[5], tapF[5]);
    l -= rDly2.tapPre(tapI[6], tapF[6]);

    double r = rApf1.output;
    r += rDly1.tapPre(tapI[0], tapF[0]);
    r += rDly1.tapPre(tapI[1], tapF[1]);
    r -= rApf2.delay.tapPre(tapI[2], tapF[2]);
    r += rDly2.tapPre(tapI[3], tapF[3]);
    r -= lDly1.tapPre(tapI[4], tapF[4]);
    r -= lApf2.delay.tapPre(tapI[5], tapF[5]);
    r -= lDly2.tapPre(tapI[6], tapF[6]);

    outDCL.input = l;
    outDCR.input = r;
    leftOut = outDCL.process() * 0.5;
    rightOut = outDCR.process() * 0.5;

    fade = clampv(fade + fadeStep * fadeDir, 0.0, 1.0);

    // Safety net: any non-finite value anywhere wipes the tank instead of
    // letting NaN/Inf reach Rack's cables.
    if (!std::isfinite(leftOut) || !std::isfinite(rightOut) ||
        !std::isfinite(leftSum) || !std::isfinite(rightSum)) {
        clear();
        ++safetyResets;
    }
}

} // namespace rift
