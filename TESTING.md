# Rift test results

All numbers come from `test/`, run on the final DSP (`src/dsp`). Audio rate is 48 kHz unless noted. The input is Rack-level: a 5 V burst into Plateau's −20 dB input stage.

## 1. Parity with Plateau (all bends at stock)

This test runs Rift next to the original `ValleyRackFree/src/Plateau/Dattorro.cpp` with the same knob settings.

| Sample rate | Normal settings (3 setups) | Tuned mode, full-scale sweep (resonant, peak ≈ 60) |
|---|---|---|
| 44.1 kHz | −134 … −143 dB | −83 dB |
| 48 kHz | −128 … −131 dB | −85 dB |
| 96 kHz | −126 … −128 dB | −83 dB |

The leftover difference comes from `expf` vs `exp` rounding in the filter coefficients.

Getting to parity meant reproducing three Plateau quirks found along the way:

* The tank caps its own sample rate at 44.1 kHz.
* Valley's one-pole filters skip recomputing their coefficients on a sample-rate change, so the DC blockers stay at 44.1 kHz.
* The tank LFOs assume 44.1 kHz.

## 2. Single-knob sweep, far past the shipped ranges

Each bend was pushed to 29 values across a deliberately extreme range:

* Lengths and rates: −8 … +6 octaves
* Coefficients: ±1.2
* Loop: 0.3 … 1.5
* Split: −1 … 3

Each value ran in 7 contexts:

* default
* everything at max (Size, Decay 0.9999, mod speed, mod depth 16)
* max with Hold
* tuned mode at the smallest size
* max with no diffusion
* max at 192 kHz
* max at 44.1 kHz

That's **6,699 renders**, with **0 NaN/Inf events** and **0 memory errors** (AddressSanitizer + UBSan build).

"Blow-up" here means a peak above 3× the stock peak for that context. "Runaway" means the tail still growing after the input stopped.

| Bend | Where it went wrong | Shipped range |
|---|---|---|
| GLOBAL | ≤ −4 oct (all contexts); ≥ +1 oct (tiny) | −3 … +0.5 oct |
| LOOP | ≥ 1.157 (blow-up), ≥ 1.114 (runaway) | 0.5 … 1.08, with an overdrive rail above 1.0 |
| TK G2 | ≥ +0.943 (tiny) | −0.99 … +0.9 |
| LFO2 | ≥ +1.5 oct (tiny) | −4 … +0.5 oct |
| LFO4 | ≥ +1.0 oct (tiny) | −4 … +0.5 oct |
| EXCUR | ≥ +1.5 oct (tiny) | −4 … +1 oct |
| TWIST | −90° only (tiny). Kept: the guard handles it | full ±180° |
| everything else | nothing, anywhere in the extreme range | see `RiftBends.hpp` |

Full table: `test/sweep_summary.txt`.

## 3. Random "everything bent at once" fuzz (shipped ranges)

This ran **3,000 random full settings** (all 33 bends random), spread over the 7 contexts:

* **NaN/Inf: 0**, crashes: 0.
* Tail still self-oscillating at the end with LOOP ≤ 1: 2 of 3,000. One is in the Decay-0.9999 context, where an endless tail is expected; it holds steady instead of growing.
* LOOP > 1 (overdrive on purpose): 23 of 408 sustain a drone. The worst peak was 30, held by the overdrive rail.
* Peak above 3× stock while input is playing: 2.2 %. These hit Rack's ±10 V clamp, the same way Plateau's tuned mode already does. *Output saturation* softens it.

## 4. Runaway guard never touches stock

The test used 400 random stock knob settings, including Decay 0.9999, tuned mode and 44.1/48/192 kHz, with loud input. **The guard engaged 0 times.**

## 5. Knob motion

Every bend knob was swept end to end in one-second triangles while audio played, in the harshest context: 0 safety resets, and the peak stayed within stock level.

## 6. Impact ranking (panel order)

For each bend, 8 values across its range were rendered in 3 knob setups (default / lush / tight) with 2 signals (noise burst, plucked tones). Impact is the mean absolute dB difference from stock in a 40-band log spectrogram (60 dB window, L and R).

| # | Bend | dB | # | Bend | dB | # | Bend | dB |
|---|---|---|---|---|---|---|---|---|
| 1 | GLOBAL | 11.81 | 12 | L AP1 | 2.77 | 23 | TAP1 | 1.80 |
| 2 | LOOP | 5.00 | 13 | TK G1 | 2.62 | 24 | LFO4 | 1.80 |
| 3 | L DL1 | 3.89 | 14 | IN G2 | 2.10 | 25 | TAP4 | 1.72 |
| 4 | R DL1 | 3.73 | 15 | TAP2 | 2.09 | 26 | LFO2 | 1.63 |
| 5 | TK G2 | 3.47 | 16 | EXCUR | 2.08 | 27 | IN AP4 | 1.61 |
| 6 | R AP2 | 3.39 | 17 | TAP3 | 2.05 | 28 | TAP7 | 1.57 |
| 7 | L DL2 | 3.08 | 18 | IN AP3 | 1.97 | 29 | DC CUT | 1.32 |
| 8 | R DL2 | 2.96 | 19 | TAP5 | 1.93 | 30 | IN G1 | 1.07 |
| 9 | TWIST | 2.90 | 20 | LFO3 | 1.86 | 31 | IN AP1 | 0.90 |
| 10 | L AP2 | 2.88 | 21 | TAP6 | 1.86 | 32 | SPLIT | 0.68 |
| 11 | R AP1 | 2.79 | 22 | LFO1 | 1.80 | 33 | IN AP2 | 0.66 |

The LFO knobs rank low because they are measured at Plateau's default (low) mod depth. With Mod Depth turned up, they move up the list.

## 7. CPU

`test/bench.cpp` drives the DSP the way the module does (knob and CV mapping every sample, bends pushed every 16 samples) at 48 kHz. Median of 6 runs on the build machine, 2.0.15 against 2.0.14:

| Case | 2.0.14 | 2.0.15 |
|---|---|---|
| Typical (bends still) | ~200 ns/sample (~1 % of a core) | ~76 ns/sample (~0.4 %) |
| Worst (all 33 bends moving under CV) | ~625 ns/sample (~3 %) | ~400 ns/sample (~1.9 %) |

The machine is shared, so single runs vary by up to 2x; the ratio is the reliable part.

