// RiftPrimitives.hpp
// Small DSP building blocks for Rift.
// Derived from Valley Audio's ValleyRackFree (Dale Johnson), GPL-3.0-or-later.
// Changes from the originals: every index/time/gain is range-guarded so that
// bent settings can never read or write outside a buffer.

#pragma once
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace rift {

template <typename T>
inline T clampv(T x, T lo, T hi) { return x < lo ? lo : (x > hi ? hi : x); }

// ---------------------------------------------------------------------------
// Linear-interpolating delay line (from Valley InterpDelay, guarded)
template <typename T = double>
class InterpDelay {
public:
    T input = T(0);
    T output = T(0);

    explicit InterpDelay(int64_t maxLength = 512, double initDelay = 0.0) {
        l = std::max<int64_t>(maxLength, 4);
        buffer.assign((size_t)l, T(0));
        setDelayTime(initDelay);
    }

    inline void process() {
        buffer[(size_t)w] = input;
        int64_t r = w - t;
        if (r < 0) r += l;
        if (++w >= l) w = 0;
        int64_t r2 = r - 1;
        if (r2 < 0) r2 += l;
        output = buffer[(size_t)r] + f * (buffer[(size_t)r2] - buffer[(size_t)r]);
    }

    // Read i samples back from the write head. Out-of-range taps are clamped
    // (the original asserted, which is compiled out in release = memory read
    //  past the buffer = crash).
    inline T tap(int64_t i) const {
        if (i < 0) i = 0;
        if (i >= l) i = l - 1;
        int64_t j = w - i;
        if (j < 0) j += l;
        return buffer[(size_t)j];
    }

    // Fractional tap (linear interpolation) so moving taps glide instead of
    // stepping one whole sample at a time.
    inline T tapf(double d) const {
        if (!(d == d) || d < 0.0) d = 0.0;
        const int64_t i = (int64_t)d;
        const T fr = (T)(d - (double)i);
        const T a = tap(i);
        return fr == T(0) ? a : a + fr * (tap(i + 1) - a);
    }

    // Hot-path fractional tap with the index already clamped to [0, l-2] and
    // the fraction precomputed (see RiftReverb::updateTimes). No checks.
    inline T tapPre(int64_t i, T fr) const {
        int64_t j = w - i;
        if (j < 0) j += l;
        const T a = buffer[(size_t)j];
        if (fr == T(0)) return a;
        int64_t k = j - 1;
        if (k < 0) k += l;
        return a + fr * (buffer[(size_t)k] - a);
    }

    inline void setDelayTime(double d) {
        if (!(d == d)) d = 0.0;              // NaN guard
        d = clampv(d, 0.0, (double)(l - 2));
        t = (int64_t)d;
        f = (T)(d - (double)t);
    }

    void clear() {
        std::fill(buffer.begin(), buffer.end(), T(0));
        input = output = T(0);
    }

    int64_t length() const { return l; }

private:
    std::vector<T> buffer;
    int64_t w = 0, t = 0, l = 512;
    T f = T(0);
};

// ---------------------------------------------------------------------------
// Schroeder allpass (from Valley AllpassFilter). Gain hard-limited to |g|<=0.995
template <typename T = double>
class AllpassFilter {
public:
    AllpassFilter() {}
    AllpassFilter(int64_t maxDelay, double initDelay = 0.0, T g = 0) : delay(maxDelay, initDelay) {
        setGain(g);
    }
    inline T process() {
        inSum = input + delay.output * gain;
        output = delay.output - inSum * gain;
        delay.input = inSum;
        delay.process();
        return output;
    }
    void setGain(T g) { gain = clampv<T>(g, T(-0.995), T(0.995)); }
    void clear() { input = output = inSum = T(0); delay.clear(); }

    T input = T(0), output = T(0);
    InterpDelay<T> delay;
private:
    T gain = T(0), inSum = T(0);
};

// ---------------------------------------------------------------------------
// One-pole filters (from Valley OnePoleFilters), cutoff clamped below Nyquist
class OnePoleLP {
public:
    double input = 0, output = 0;
    void setSampleRate(double sr) { fs = sr; recalc(); }
    void setCutoff(double hz) { if (hz == fc) return; fc = hz; recalc(); }
    inline double process() { z = a * input + z * b; output = z; return z; }
    void clear() { input = output = z = 0; }
private:
    double fs = 44100, fc = 22000, a = 1, b = 0, z = 0;
    void recalc() {
        double c = clampv(fc, 1.0, fs * 0.49);
        b = std::exp(-2.0 * M_PI * c / fs);
        a = 1.0 - b;
    }
};

class OnePoleHP {
public:
    double input = 0, output = 0;
    void setSampleRate(double sr) { fs = sr; recalc(); clear(); }
    void setCutoff(double hz) { if (hz == fc) return; fc = hz; recalc(); }
    inline double process() {
        double y = a0 * input + a1 * x1 + b1 * y1;
        x1 = input; y1 = y; output = y; return y;
    }
    void clear() { input = output = x1 = y1 = 0; }
private:
    double fs = 44100, fc = 10, a0 = 1, a1 = -1, b1 = 0, x1 = 0, y1 = 0;
    void recalc() {
        double c = clampv(fc, 0.1, fs * 0.49);
        b1 = std::exp(-2.0 * M_PI * c / fs);
        a0 = (1.0 + b1) * 0.5;
        a1 = -a0;
    }
};

// ---------------------------------------------------------------------------
// Triangle/saw LFO (from Valley TriSawLFO). Plateau never set this LFO's sample
// rate, so it always runs as if at 44.1 kHz; Rift keeps that quirk so the
// default sound matches Plateau.
class TriSawLFO {
public:
    TriSawLFO() { setRevPoint(0.5); }
    inline double process() {
        if (step > 1.0) { step -= 1.0; rising = true; }
        if (step >= rev) rising = false;
        double out = rising ? step * riseRate : step * fallRate - fallRate;
        step += stepSize;
        return out * 2.0 - 1.0;
    }
    void setFrequency(double hz) {
        if (hz == freq) return;
        freq = hz;
        stepSize = clampv(freq / 44100.0, 0.0, 0.45);
    }
    void setRevPoint(double r) {
        rev = clampv(r, 0.0001, 0.999);
        riseRate = 1.0 / rev;
        fallRate = -1.0 / (1.0 - rev);
    }
private:
    double step = 0, stepSize = 0, freq = -1, rev = 0.5, riseRate = 2, fallRate = -2;
    bool rising = true;
};

// ---------------------------------------------------------------------------
// Linear fade envelope for the Clear button (from Valley LinearEnvelope)
class LinearEnvelope {
public:
    float value = 1.f;
    bool justFinished = false;
    void setSampleRate(float sr) { fs = sr; calc(); }
    void setTime(float t) { time = t; calc(); }
    void setStartEnd(float s, float e) { start = s; end = e; calc(); }
    void trigger() { t = 0.f; running = true; justFinished = false; }
    float process() {
        if (running) { t += dt; value = t * m + start; }
        else justFinished = false;
        if (t >= 1.f && running) { t = 0.f; running = false; justFinished = true; }
        return value;
    }
private:
    float fs = 44100.f, time = 0.004f, start = 0.f, end = 1.f, m = 1.f, dt = 0.f, t = 0.f;
    bool running = false;
    void calc() { m = end - start; dt = 1.f / (time * fs); }
};

// Piecewise tanh from Valley NonLinear.hpp
inline float tanhDrive(float x, float drive) {
    x *= drive;
    if (x < -1.25f) return -1.f;
    if (x < -0.75f) return 1.f - (x * (-2.5f - x) - 0.5625f) - 1.f;
    if (x > 1.25f) return 1.f;
    if (x > 0.75f) return x * (2.5f - x) - 0.5625f;
    return x;
}

} // namespace rift
