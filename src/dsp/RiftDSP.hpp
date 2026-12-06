// RiftDSP.hpp
// Plateau's Dattorro (1997) plate, re-plumbed so every internal constant is a
// runtime variable. Topology is identical to Valley Plateau: input DC block ->
// input LPF/HPF -> pre-delay -> 4 input allpasses -> figure-8 tank with 8
// delay/allpass stages and 14 output taps.
//
// Derived from Valley Audio's Plateau / Dattorro.cpp (Dale Johnson),
// GPL-3.0-or-later. Reference: Dattorro, J. (1997). Effect design part 1.
#pragma once
#include "RiftPrimitives.hpp"
#include "RiftBends.hpp"
#include <array>

namespace rift {

class RiftReverb {
public:
    // Longest any single tank line may become, in seconds. Caps memory and
    // keeps every bent length inside its buffer.
    static constexpr double kMaxLineSeconds = 2.5;
    static constexpr double kMaxInApfSeconds = 0.5;
    static constexpr double kRail = 100.0;          // protective rail inside the loop
    static constexpr double kOverdriveRail = 2.5;   // rail used when Loop gain > 1

    RiftReverb();

    void setSampleRate(double sr);
    void clear();
    void process(double inL, double inR);
    double outL() const { return leftOut; }
    double outR() const { return rightOut; }

    // --- Plateau's front-panel controls (same units as Valley's Dattorro) ---
    // Setters are called every sample by the module: each one only does work
    // (and only marks state dirty) when its value actually changes.
    void setTimeScale(double s) { s = std::max(0.0001, s); if (s != timeScale) { timeScale = s; timesDirty = true; } }
    void setPreDelay(double seconds);
    void setInputLowCutPitch(double p)  { if (p != inLowPitch)  { inLowPitch = p;  inputLowCut  = 440.0 * std::pow(2.0, p - 5.0); } }
    void setInputHighCutPitch(double p) { if (p != inHighPitch) { inHighPitch = p; inputHighCut = 440.0 * std::pow(2.0, p - 5.0); } }
    void enableInputDiffusion(bool e) { diffuseInput = e ? 1.0 : 0.0; }
    void setDecay(double d) { d = clampv(d, 0.0, 1.0); if (d != decayParam) { decayParam = d; guardCeiling = 1.0; } }
    void setDiffusion(double d) { d = clampv(d, 0.0, 10.0); if (d != diffusion) { diffusion = d; coefsDirty = true; } }
    void setTankHighCutPitch(double p);
    void setTankLowCutPitch(double p);
    void setModSpeed(double s) { if (s != modSpeed) { modSpeed = s; lfoDirty = true; } }
    void setModDepth(double d) { modDepth = d; }
    void setModShape(double s);
    void freeze(bool f);

    // --- Bends: raw knob value (see RiftBends.hpp) ---
    // setBend sets a target; with slew > 0 the bend glides there.
    void setBend(int id, float sliderValue);
    // Bend slew time constant in seconds (0 = instant).
    void setSlew(double seconds);
    // Count of times the safety net had to reset the tank (for tests/UI)
    unsigned long safetyResets = 0;
    // Test harness only: lets the stress test push bends past the shipped range.
    bool unclampedForTesting = false;
    double maxLoopAbs = 0.0;   // diagnostics: peak |loop sum| seen
    bool runawayGuard = true;  // context-menu option
    double guardLevel() const { return guardGain; }

private:
    static constexpr double kRefRate = 29761.0;
    static constexpr double kTankBase[8] = {672, 4453, 1800, 3720, 908, 4217, 2656, 3163};
    static constexpr double kTapBase[7]  = {266, 2974, 1913, 1996, 1990, 187, 1066};
    static constexpr double kInBase[4]   = {141, 107, 379, 277};
    static constexpr double kLfoBase[4]  = {0.10, 0.15, 0.12, 0.18};

    enum { LAPF1, LDLY1, LAPF2, LDLY2, RAPF1, RDLY1, RAPF2, RDLY2 };

    double sampleRate = 44100.0;
    double tankRate = 44100.0;
    double srScale = 44100.0 / kRefRate;   // tank scale
    double inScale = 44100.0 / kRefRate;   // input diffuser scale

    // bend values (already converted to multipliers / radians etc.)
    std::array<double, NUM_BENDS> bend;

    // front-panel state
    double timeScale = 1.0, preDelaySec = 0.0;
    double inputLowCut = 13.75, inputHighCut = 14080.0;
    double diffuseInput = 1.0, decayParam = 0.5, diffusion = 10.0;
    double modSpeed = 1.0, modDepth = 0.5;
    double inLowPitch = -1e9, inHighPitch = -1e9, tankLowPitch = -1e9, tankHighPitch = -1e9, modShape = -1.0;
    int bendsMoving = 0;   // bends still gliding toward their targets
    bool frozen = false;
    double fade = 1.0, fadeStep = 1.0 / 44100.0, fadeDir = 1.0;

    // derived
    bool timesDirty = true, coefsDirty = true, lfoDirty = true;
    double lineTime[8] = {};
    double taps[7] = {};
    int64_t tapI[7] = {};   // taps split into whole + fractional samples once per change
    double tapF[7] = {};
    float bendTarget[NUM_BENDS], bendCur[NUM_BENDS];
    double slewCoef = 0.0;
    static constexpr int kSlewBlock = 1;   // 4 was cheaper but stepped delays audibly (clicktest)
    int slewPhase = 0;
    void applyBend(int id, float v);
    void tickSlew();
    double lfoExcursionPerDepth = 16.0;
    double twistC = 1.0, twistS = 0.0;

    // input section
    OnePoleHP inDCL, inDCR;
    OnePoleLP inLPF;
    OnePoleHP inHPF;
    InterpDelay<double> preDelay;
    AllpassFilter<double> inApf[4];

    // tank
    TriSawLFO lfo[4];
    AllpassFilter<double> lApf1, lApf2, rApf1, rApf2;
    InterpDelay<double> lDly1, lDly2, rDly1, rDly2;
    OnePoleLP lHiCut, rHiCut;
    OnePoleHP lLoCut, rLoCut;
    OnePoleHP outDCL, outDCR;
    double leftSum = 0, rightSum = 0;

    // Runaway guard (see process())
    double guardGain = 1.0, guardCeiling = 1.0, inEnv = 0.0, guardEnergy = 0.0, prevGuardEnergy = 0.0, guardPeak = 0.0;
    int guardCount = 0, guardStrikes = 0;
    long quietSamples = 0;
    bool wasQuiet = false;
    double quietRef = 1.0;
    double loopTripSamples = 0.0;
    int kGuardBlock = 2400;
    static constexpr int kGuardStrikes = 4;    // 4 x 50 ms = 200 ms of growth
    double guardInRelease = 0.9999;
    double leftOut = 0, rightOut = 0;

    void allocate();
    void updateTimes();
    void updateCoefs();
    void updateLfos();
    static inline double rail(double x, double level) {
        double a = std::fabs(x);
        if (a <= level) return x;
        double y = level + std::tanh(a - level);   // soft knee, never exceeds level + 1
        return x < 0 ? -y : y;
    }
};

} // namespace rift
