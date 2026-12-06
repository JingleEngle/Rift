// Parity: stock Valley Dattorro vs Rift with every bend at default.
#include "Plateau/Dattorro.hpp"
#include "../src/dsp/RiftDSP.hpp"
#include "plateau_map.hpp"
#include <cstdio>
#include <random>

int main() {
    const double sr = SR;
    Dattorro valley(192000, 16, 4.0);
    valley.setSampleRate(sr);
    rift::RiftReverb tr;
    tr.setSampleRate(sr);

    Knobs settings[4];
    settings[1].size = 0.9f; settings[1].decay = 0.95f; settings[1].modSpeed = 0.6f; settings[1].modDepth = 8.f;
    settings[2].size = 0.2f; settings[2].diffusion = 4.f; settings[2].revHigh = 3.f; settings[2].revLow = 6.f; settings[2].preDelay = 0.1f;

    settings[3].tuned = true; settings[3].size = 0.41f; settings[3].decay = 0.99f; settings[3].diffusion = 9.1f; settings[3].revLow = 4.6f; settings[3].revHigh = 8.8f;
    for (int s = 0; s < 4; ++s) {
        valley.clear(); tr.clear();
        Mapped m = mapKnobs(settings[s]);
        std::mt19937 rng(1); std::uniform_real_distribution<double> u(-1, 1);
        double maxDiff = 0, maxAmp = 0;
        for (int n = 0; n < (int)(sr * 4); ++n) {
            applyValley(valley, m, settings[s]);
            applyRift(tr, m, settings[s]);
            double x = s == 3 ? (n < sr * 2 ? std::sin(2 * M_PI * (50 + n * 0.01) * n / sr) : 0.0)  // full-scale sweep
                             : ((n < sr * 0.3) ? u(rng) * 0.5 : 0.0);  // 300 ms noise burst
            valley.process(x, x);
            tr.process(x, x);
            maxDiff = std::max(maxDiff, std::fabs(valley.getLeftOutput() - tr.outL()));
            maxDiff = std::max(maxDiff, std::fabs(valley.getRightOutput() - tr.outR()));
            maxAmp = std::max(maxAmp, std::fabs(valley.getLeftOutput()));
        }
        printf("setting %d: peak %.4f  max |valley - rift| = %.3g  (%.1f dB below peak)\n",
               s, maxAmp, maxDiff, 20 * std::log10(maxDiff / maxAmp + 1e-30));
    }
}
