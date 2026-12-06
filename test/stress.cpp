// stress.cpp — push every bend far past its shipped range, in several harsh
// contexts, and record where things break (NaN/Inf, blow-ups, runaway
// self-oscillation, memory errors via -fsanitize=address,undefined).
//
// Usage: ./stress sweep  > sweep.csv
//        ./stress fuzz N > fuzz.csv
//        ./stress motion   (drags every slider end-to-end while playing)
#include "../src/dsp/RiftDSP.hpp"
#include "plateau_map.hpp"
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include <string>

using namespace rift;

struct Ctx { const char* name; Knobs k; double sr; bool freezeAfterBurst; };

static std::vector<Ctx> contexts() {
    std::vector<Ctx> c;
    Knobs d;                         c.push_back({"default", d, 48000, false});
    Knobs mx; mx.size = 1.f; mx.decay = 0.9999f; mx.modSpeed = 1.f; mx.modDepth = 16.f;
                                     c.push_back({"max", mx, 48000, false});
    Knobs fz = mx;                   c.push_back({"freeze", fz, 48000, true});
    Knobs tn; tn.size = 0.f; tn.tuned = true; tn.decay = 0.99f; tn.modDepth = 16.f; tn.modSpeed = 1.f;
                                     c.push_back({"tiny", tn, 48000, false});
    Knobs nd = mx; nd.diffusion = 0.f; nd.diffuseInput = false;
                                     c.push_back({"nodiff", nd, 48000, false});
    c.push_back({"max192k", mx, 192000, false});
    c.push_back({"max44k", mx, 44100, false});
    return c;
}

static bool gUnclamped = false;

struct Result { double peak, rmsEarly, rmsLate; unsigned long resets; };

// Render: 250 ms noise burst at Rack level (5 V * -20 dB = 0.5), then silence.
// For freeze contexts, freeze engages after the burst.
static Result render(const Ctx& ctx, const std::vector<std::pair<int, float>>& bends,
                     double seconds = 6.0, unsigned seed = 7) {
    RiftReverb r;
    r.setSampleRate(ctx.sr);
    r.unclampedForTesting = gUnclamped;
    for (auto& b : bends) r.setBend(b.first, b.second);
    Knobs k = ctx.k;
    Mapped m = mapKnobs(k);
    k.freeze = false;
    applyRift(r, m, k);
    std::mt19937 rng(seed); std::uniform_real_distribution<double> u(-1, 1);
    const long N = (long)(seconds * ctx.sr), burst = (long)(0.25 * ctx.sr);
    Result res{0, 0, 0, 0};
    double eE = 0, eL = 0; long nE = 0, nL = 0;
    for (long n = 0; n < N; ++n) {
        if (n == burst && ctx.freezeAfterBurst) r.freeze(true);
        double x = n < burst ? u(rng) * 0.5 : 0.0;
        r.process(x, x);
        double l = r.outL(), rr = r.outR();
        double a = std::max(std::fabs(l), std::fabs(rr));
        if (a > res.peak || !(a == a)) res.peak = a;
        double e = 0.5 * (l * l + rr * rr);
        if (n >= burst && n < burst + (long)(0.75 * ctx.sr)) { eE += e; nE++; }
        if (n >= N - (long)(1.0 * ctx.sr)) { eL += e; nL++; }
    }
    res.rmsEarly = std::sqrt(eE / std::max(1L, nE));
    res.rmsLate = std::sqrt(eL / std::max(1L, nL));
    res.resets = r.safetyResets;
    return res;
}

// Wide test ranges (well past the shipped ranges)
static void wideRange(int id, float& lo, float& hi) {
    const BendSpec& s = kBends[id];
    switch (s.kind) {
        case OCT:   lo = -8.f; hi = 6.f; break;
        case DEG:   lo = -180.f; hi = 180.f; break;
        case LOGHZ: lo = -3.f; hi = 14.f; break;
        default:
            if (id == B_LOOP_GAIN) { lo = 0.3f; hi = 1.5f; }
            else if (id == B_DECAY_SPLIT) { lo = -1.f; hi = 3.f; }
            else { lo = -1.2f; hi = 1.2f; }
    }
}

int main(int argc, char** argv) {
    std::string mode = argc > 1 ? argv[1] : "sweep";
    auto ctxs = contexts();

    if (mode == "sweep") {
        gUnclamped = true;
        printf("bend,value,context,peak,rms_early,rms_late,resets\n");
        Knobs dummy;
        for (int id = 0; id < NUM_BENDS; ++id) {
            float lo, hi; wideRange(id, lo, hi);
            const int steps = 29;
            for (int s = 0; s < steps; ++s) {
                float v = lo + (hi - lo) * s / (steps - 1);
                for (auto& c : ctxs) {
                    Result r = render(c, {{id, v}}, 5.0);
                    printf("%s,%.4f,%s,%.4g,%.4g,%.4g,%lu\n", kBends[id].label, v, c.name,
                           r.peak, r.rmsEarly, r.rmsLate, r.resets);
                }
            }
            fflush(stdout);
        }
    } else if (mode == "fuzz") {
        // Random settings inside the SHIPPED ranges only.
        int n = argc > 2 ? atoi(argv[2]) : 500;
        std::mt19937 rng(argc > 3 ? atoi(argv[3]) : 1234);
        printf("trial,context,peak,rms_early,rms_late,resets");
        for (int id = 0; id < NUM_BENDS; ++id) printf(",%s", kBends[id].label);
        printf("\n");
        for (int t = 0; t < n; ++t) {
            std::vector<std::pair<int, float>> b;
            for (int id = 0; id < NUM_BENDS; ++id) {
                std::uniform_real_distribution<float> u(kBends[id].minV, kBends[id].maxV);
                b.push_back({id, u(rng)});
            }
            const Ctx& c = ctxs[t % ctxs.size()];
            Result r = render(c, b, 3.0, t);
            printf("%d,%s,%.4g,%.4g,%.4g,%lu", t, c.name, r.peak, r.rmsEarly, r.rmsLate, r.resets);
            for (auto& x : b) printf(",%.4f", x.second);
            printf("\n");
            if (r.resets || r.peak > 12) {
                fprintf(stderr, "trial %d (%s) peak %.3g resets %lu:", t, c.name, r.peak, r.resets);
                for (auto& x : b) fprintf(stderr, " %s=%.3f", kBends[x.first].label, x.second);
                fprintf(stderr, "\n");
            }
        }
    } else if (mode == "cvmotion") {
        // CV-rate abuse: every bend driven by a full-range triangle at 5, 50
        // and 500 Hz, updated every 16 samples exactly like the module does.
        const Ctx& c = ctxs[1];
        for (double hz : {5.0, 50.0, 500.0}) {
            unsigned long resets = 0; double peak = 0;
            for (int id = 0; id < NUM_BENDS; ++id) {
                RiftReverb r; r.setSampleRate(c.sr);
                Knobs k = c.k; Mapped m = mapKnobs(k); applyRift(r, m, k);
                std::mt19937 rng(id); std::uniform_real_distribution<double> u(-1, 1);
                const long N = (long)(c.sr * 3);
                for (long n = 0; n < N; ++n) {
                    if ((n & 15) == 0) {
                        double ph = std::fabs(std::fmod(n * hz / c.sr * 2.0, 2.0) - 1.0);
                        r.setBend(id, kBends[id].minV + (kBends[id].maxV - kBends[id].minV) * (float)ph);
                    }
                    double x = (n % 12000 < 2000) ? u(rng) * 0.5 : 0.0;
                    r.process(x, x);
                    peak = std::max(peak, std::max(std::fabs(r.outL()), std::fabs(r.outR())));
                }
                resets += r.safetyResets;
            }
            printf("all bends CV-swept at %5.0f Hz: worst peak %.2f, NaN resets %lu\n", hz, peak, resets);
        }
    } else if (mode == "motion") {
        // Drag each slider across its full shipped range repeatedly while
        // audio runs, in the harshest context.
        const Ctx& c = ctxs[1];
        for (int id = 0; id < NUM_BENDS; ++id) {
            RiftReverb r; r.setSampleRate(c.sr);
            Knobs k = c.k; Mapped m = mapKnobs(k); applyRift(r, m, k);
            std::mt19937 rng(id); std::uniform_real_distribution<double> u(-1, 1);
            double peak = 0;
            const long N = (long)(c.sr * 4);
            for (long n = 0; n < N; ++n) {
                double ph = std::fabs(std::fmod(n / (c.sr * 0.5), 2.0) - 1.0); // triangle, 1 s period
                r.setBend(id, kBends[id].minV + (kBends[id].maxV - kBends[id].minV) * (float)ph);
                double x = (n % 12000 < 2000) ? u(rng) * 0.5 : 0.0;
                r.process(x, x);
                peak = std::max(peak, std::max(std::fabs(r.outL()), std::fabs(r.outR())));
            }
            printf("%-7s motion peak %.3f resets %lu\n", kBends[id].label, peak, r.safetyResets);
        }
    }
    return 0;
}
