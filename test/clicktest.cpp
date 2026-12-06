// clicktest: simulate turning each bend knob by hand (Rack updates knob values
// at UI frame rate, ~60 Hz) while a long tail rings, and measure the clicks:
// peak of the high-passed output (2nd difference) during the turn, relative to
// the same measure with the knob still. Usage: clicktest [slewSeconds]
#include "../src/dsp/RiftDSP.hpp"
#include "plateau_map.hpp"
#include <cstdio>
#include <random>
#include <vector>
#include <algorithm>
using namespace rift;
static double run(int id, bool turn, double slew) {
    const double sr = 48000;
    RiftReverb r; r.setSampleRate(sr);
#ifdef HAS_SLEW
    r.setSlew(slew);
#endif
    Knobs k; k.size = 0.7f; k.decay = 0.85f; Mapped m = mapKnobs(k); applyRift(r, m, k);
    std::mt19937 rng(1); std::normal_distribution<double> g(0, 0.15);
    const BendSpec& s = kBends[id];
    // a slow, deliberate turn: 25% of the knob's range over 1.5 s
    const float from = s.defV, to = s.defV + 0.25f * (s.maxV - s.defV > 0 ? s.maxV - s.defV : s.minV - s.defV);
    const long N = (long)(sr * 3.0), t0 = (long)(sr * 1.0), t1 = (long)(sr * 2.5);
    double y1 = 0, y2 = 0, worst = 0;
    float knob = from;
    for (long n = 0; n < N; ++n) {
        if (turn && n >= t0 && n % 800 == 0) {           // UI frame
            double f = std::min(1.0, (double)(n - t0) / (t1 - t0));
            knob = from + (to - from) * (float)f;
        }
        if ((n & 15) == 0) r.setBend(id, knob);         // module pushes every 16 samples
        double x = 0.3 * std::sin(2 * M_PI * 220.0 * n / sr) + 0.2 * std::sin(2 * M_PI * 331.0 * n / sr); (void)g;  // smooth tones: clicks stand out
        r.process(x, x);
        double y = r.outL();
        double d2 = y - 2 * y1 + y2; y2 = y1; y1 = y;
        if (n >= t0) worst = std::max(worst, std::fabs(d2));
    }
    return worst;
}
int main(int argc, char** argv) {
    double slew = argc > 1 ? atof(argv[1]) : 0.0;
    std::vector<std::pair<double, int>> res;
    for (int id = 0; id < NUM_BENDS; ++id) {
        double still = run(id, false, slew), turned = run(id, true, slew);
        res.push_back({turned / still, id});
    }
    std::sort(res.rbegin(), res.rend());
    int bad = 0;
    for (auto& p : res) if (p.first > 1.5) ++bad;
    printf("slew %.3f s: %d of %d knobs click (HF peak > 1.5x the still-knob level). Worst:", slew, bad, NUM_BENDS);
    for (int i = 0; i < 8; ++i) printf(" %s %.1fx", kBends[res[i].second].label, res[i].first);
    printf("\n");
}
