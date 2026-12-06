// RiftBends.hpp
// The table of every "hidden" constant in Plateau's Dattorro algorithm that
// Rift exposes as a slider. Shared by the VCV module and the offline test
// harness, so the tested limits are exactly the shipped limits.
//
// Kinds:
//   OCT  : slider value is in octaves; effective multiplier = 2^value (default 0 = stock)
//   LIN  : slider value used directly
//   DEG  : slider value in degrees
//   LOGHZ: slider value is log2(Hz)
#pragma once
#include <cmath>

namespace rift {

enum BendKind { OCT, LIN, DEG, LOGHZ };

enum BendId {
    // Tank delay/allpass lengths (stock values in samples @ 29761 Hz)
    B_L_APF1, B_L_DLY1, B_L_APF2, B_L_DLY2,
    B_R_APF1, B_R_DLY1, B_R_APF2, B_R_DLY2,
    // Output tap positions (shared L/R, mirrored like the original)
    B_TAP1, B_TAP2, B_TAP3, B_TAP4, B_TAP5, B_TAP6, B_TAP7,
    // Input diffuser allpass lengths
    B_IN_APF1, B_IN_APF2, B_IN_APF3, B_IN_APF4,
    // Allpass coefficients
    B_TANK_APF1_G, B_TANK_APF2_G, B_IN_DIFF1, B_IN_DIFF2,
    // LFOs
    B_LFO1_RATE, B_LFO2_RATE, B_LFO3_RATE, B_LFO4_RATE, B_LFO_EXCURSION,
    // Global / structural
    B_REF_RATE,      // Dattorro reference sample rate (scales every length at once)
    B_TWIST,         // rotation of the figure-8 cross feedback
    B_DECAY_SPLIT,   // where in the loop the decay gain is applied
    B_LOOP_GAIN,     // multiplier on the loop gain (with a soft rail inside the loop)
    B_DC_CUT,        // output DC-blocker cutoff
    NUM_BENDS
};

struct BendSpec {
    const char* name;     // full name for tooltip
    const char* label;    // short label for the panel
    BendKind kind;
    float minV, maxV, defV;
    double stock;         // the original constant (for reference/doc)
};

// Ranges below are the SAFE ranges found by test/stress.cpp. See TESTING.md.
static const BendSpec kBends[NUM_BENDS] = {
    {"Tank L allpass 1 length",  "L AP1",  OCT, -4.f, 2.f, 0.f, 672},
    {"Tank L delay 1 length",    "L DL1",  OCT, -4.f, 2.f, 0.f, 4453},
    {"Tank L allpass 2 length",  "L AP2",  OCT, -4.f, 2.f, 0.f, 1800},
    {"Tank L delay 2 length",    "L DL2",  OCT, -4.f, 2.f, 0.f, 3720},
    {"Tank R allpass 1 length",  "R AP1",  OCT, -4.f, 2.f, 0.f, 908},
    {"Tank R delay 1 length",    "R DL1",  OCT, -4.f, 2.f, 0.f, 4217},
    {"Tank R allpass 2 length",  "R AP2",  OCT, -4.f, 2.f, 0.f, 2656},
    {"Tank R delay 2 length",    "R DL2",  OCT, -4.f, 2.f, 0.f, 3163},

    {"Output tap 1 position",    "TAP1",   OCT, -4.f, 2.f, 0.f, 266},
    {"Output tap 2 position",    "TAP2",   OCT, -4.f, 2.f, 0.f, 2974},
    {"Output tap 3 position",    "TAP3",   OCT, -4.f, 2.f, 0.f, 1913},
    {"Output tap 4 position",    "TAP4",   OCT, -4.f, 2.f, 0.f, 1996},
    {"Output tap 5 position",    "TAP5",   OCT, -4.f, 2.f, 0.f, 1990},
    {"Output tap 6 position",    "TAP6",   OCT, -4.f, 2.f, 0.f, 187},
    {"Output tap 7 position",    "TAP7",   OCT, -4.f, 2.f, 0.f, 1066},

    {"Input diffuser 1 length",  "IN AP1", OCT, -4.f, 3.f, 0.f, 141},
    {"Input diffuser 2 length",  "IN AP2", OCT, -4.f, 3.f, 0.f, 107},
    {"Input diffuser 3 length",  "IN AP3", OCT, -4.f, 3.f, 0.f, 379},
    {"Input diffuser 4 length",  "IN AP4", OCT, -4.f, 3.f, 0.f, 277},

    {"Tank allpass 1 coefficient", "TK G1", LIN, -0.99f, 0.99f, -0.7f, -0.7},
    {"Tank allpass 2 coefficient", "TK G2", LIN, -0.99f, 0.9f,  0.7f,  0.7},
    {"Input diffusion 1 coefficient", "IN G1", LIN, -0.99f, 0.99f, 0.75f, 0.75},
    {"Input diffusion 2 coefficient", "IN G2", LIN, -0.99f, 0.99f, 0.625f, 0.625},

    {"LFO 1 rate", "LFO1", OCT, -4.f, 6.f, 0.f, 0.10},
    {"LFO 2 rate", "LFO2", OCT, -4.f, 0.5f, 0.f, 0.15},
    {"LFO 3 rate", "LFO3", OCT, -4.f, 6.f, 0.f, 0.12},
    {"LFO 4 rate", "LFO4", OCT, -4.f, 0.5f, 0.f, 0.18},
    {"LFO max excursion", "EXCUR", OCT, -4.f, 1.f, 0.f, 16},

    {"Reference rate (global time)", "GLOBAL", OCT, -3.f, 0.5f, 0.f, 29761},
    {"Loop twist", "TWIST", DEG, -180.f, 180.f, 0.f, 0},
    {"Decay split", "SPLIT", LIN, 0.f, 2.f, 1.f, 1},
    {"Loop gain", "LOOP", LIN, 0.5f, 1.08f, 1.f, 1},
    {"Output DC cut", "DC CUT", LOGHZ, 0.f, 10.f, 4.321928f, 20},
};

inline double bendValue(int id, float v) {
    const BendSpec& s = kBends[id];
    switch (s.kind) {
        case OCT:   return std::pow(2.0, (double)v);
        case DEG:   return (double)v * M_PI / 180.0;
        case LOGHZ: return std::pow(2.0, (double)v);
        default:    return (double)v;
    }
}

} // namespace rift
