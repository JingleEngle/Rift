# Rift

**Rift is a circuit-bent Valley Plateau for VCV Rack 2.**

The left 12 HP is Plateau with every control, CV input and context-menu option it has, mapped the same way. The right 29 HP gives you a knob, an attenuverter and a CV input for each of the 33 constants hard-coded into Plateau's Dattorro plate algorithm. The bend knobs are ordered by how much each one changes the sound. That order was measured, not guessed.

With every bend knob at its default (or BEND AMOUNT at 0 %), Rift sounds the same as Plateau. Tests show the difference is more than 125 dB below the signal (see `TESTING.md`).

## The bend knobs

The knobs are ranked by impact, which is the average change in a 40-band spectrogram compared with stock Plateau. It's averaged over three knob setups and two test signals.

| Tier | Rank | Knob | What it is | Stock value | Range |
|---|---|---|---|---|---|
| DEEP | 1 | GLOBAL | Dattorro reference sample rate. Scales every delay, tap, diffuser and the LFO swing at once | 29761 Hz | ×⅛ … ×1.41 |
| | 2 | LOOP | Gain of the figure-8 feedback. Above 1.0 it self-oscillates into a soft rail | 1.0 | 0.5 … 1.08 |
| | 3 | L DL1 | Tank left delay 1 length | 4453 smp | ×1/16 … ×4 |
| | 4 | R DL1 | Tank right delay 1 length | 4217 | ×1/16 … ×4 |
| | 5 | TK G2 | Tank allpass 2 coefficient. Negative values flip the sign | +0.7 | −0.99 … +0.9 |
| MID | 6–17 | R AP2, L DL2, R DL2, TWIST, L AP2, R AP1, L AP1, TK G1, IN G2, TAP2, EXCUR, TAP3 | Remaining tank lengths; TWIST (rotation of the L/R cross-feed, 0° = Plateau); allpass coefficients; output taps; LFO swing | | |
| SHALLOW | 18–33 | IN AP3, TAP5, LFO3, TAP6, LFO1, TAP1, LFO4, TAP4, LFO2, IN AP4, TAP7, DC CUT, IN G1, IN AP1, SPLIT, IN AP2 | Input-diffuser lengths, LFO rates, the other taps, output DC-blocker cutoff, decay split (where in the loop the decay is applied) | | |

Every knob's tooltip shows its rank and the stock Plateau value. Double-click a knob to send it back to stock.

* **Per-bend CV:** ±10 V × the attenuverter sweeps a knob's whole range. CV is clamped to the same tested limits as the knob, so modulation can't push a bend into an unsafe value. Tested with every bend swept by CV at 5, 50 and 500 Hz: no NaN and no blow-ups.
* **BEND AMOUNT** (plus its CV input, 0–10 V added to the knob) fades all 33 bends together between stock Plateau (0 %) and your bent settings (100 %). Patch an LFO or envelope into it to move in and out of the bend.
* **STOCK** resets all bends.
* **SLEW** sets one glide time for all 33 bend knobs and their CV, from 1 ms to 2 s (default 50 ms). Turning a delay-length or tap knob without slew jumps the read point and clicks. In the click test, a hand-speed turn produced spikes up to 390× the normal high-frequency level with no slew; with 30–100 ms of slew no knob clicked. What's left is the pitch bend you'd expect from a moving delay. Slew also smooths RANDOM jumps and fast CV. The output taps now move fractionally too, which is still bit-exact at stock.
* **RANDOM** rolls new values for all 33 bend knobs (only the bends, never the Plateau controls). Values stay inside the tested limits.
* **GUARD** lights up when the runaway guard is holding down a self-oscillation (see below).
* Right-click menu: *Randomize bends only* (stays inside the tested limits), *Runaway guard* on/off, and Plateau's own options (pre-delay CV sensitivity, input sensitivity, output saturation).

## What's done to keep it from blowing up

Changing Plateau's constants directly can crash Rack or kill the audio in several ways. Rift handles each one:

1. **Output taps past the end of a buffer.** Valley's delay lines check this with `assert`, which is switched off in release builds. That means an out-of-bounds memory read, which crashes Rack. Rift clamps every tap.
2. **Delay lengths longer than the buffer.** Each tank line gets a fixed 2.5 s buffer when the sample rate is set, and every bent length is clamped inside it. Nothing reallocates on the audio thread.
3. **Allpass coefficients at ±1.** These go to infinity. The coefficients are hard-limited to ±0.995, and the knob ranges stop well short of that.
4. **NaN/Inf getting out.** If the tank ever produces a non-finite value it is cleared instantly. The module also zeroes any non-finite output before the ±10 V clamp. Across about 10,000 test renders this never happened.
5. **Parametric runaway.** Some combinations make the tank grow on its own even with LOOP below 1.0. Examples: short lines plus fast LFOs, or coefficients near 1. The *runaway guard* watches loop energy after the input goes quiet. If it keeps climbing, the guard pulls the loop gain down and remembers the safe level for those settings.
   * It never acts on stock settings: 0 of 400 random stock patches.
   * It stays out of the way in Hold/Freeze and when LOOP is above 1, where sustain is the whole point.
6. **Knob ranges cut back where tests found runaway.** TK G2 stops at +0.9, LFO2/LFO4 at +½ octave, EXCUR at +1 octave, and GLOBAL at +½ octave.

What's still possible, on purpose: about 2 % of fully random bend settings ring loud enough while signal is going in to hit the ±10 V output clamp. Plateau's tuned mode already does this when stock. Turn on *Output saturation* if you'd like soft clipping instead.

## Plateau quirks Rift keeps

These quirks are copied on purpose so Rift matches Plateau at default:

* The tank always runs as if at 44.1 kHz above that rate. Plateau's tank caps its own sample rate.
* The tank damping filters, the 20 Hz DC blockers and the modulation LFOs use 44.1 kHz coefficients whatever the engine rate.
* The output taps scale with sample rate but not with Size.

## Building

Same as any Rack 2 plugin (and the same as Fractolian):

```
# MSYS2 MinGW 64-bit shell on Windows, or a terminal on Mac/Linux
export RACK_DIR=/path/to/Rack-SDK
make install          # builds and copies into your Rack plugins folder
```

`make dist` makes the distributable `.vcvplugin`.

## Tests

`test/` holds the offline harness. It doesn't need Rack.

| File | What it does |
|---|---|
| `parity.cpp` | Bit-level comparison against the original Valley `Dattorro.cpp` (point it at a ValleyRackFree checkout) |
| `stress.cpp` | `sweep` pushes each bend far past its range in 7 harsh contexts; `fuzz N` tries random full settings; `motion` drags every knob end to end while audio plays; `cvmotion` sweeps every bend by CV at 5/50/500 Hz; `clicktest.cpp [slew]` measures knob-turn clicks |
| `guardstock.cpp` | Proves the runaway guard never touches stock behaviour |
| `impact.py` + `capi.cpp` | The impact ranking that sets the panel order. It writes `impact.json`, and `src/RiftRank.hpp` is generated from it |
| `tools/make_panel.py` | Generates `res/Rift.svg` (artwork + outlined, stroked labels) |
| `tools/preview.py` | Renders a layout preview of the panel (`docs/panel_preview.png`) |

If you change a range or the DSP, re-run `impact.py` and regenerate `RiftRank.hpp`. The panel will re-sort itself.

## Background

`res/background.jpg` (2460 × 1520, i.e. 4× the 615 × 380 px panel) is drawn under the SVG by a small widget in `Rift.cpp`, because Rack's SVG renderer ignores embedded images. To change it, replace the file with another image of the same 615 : 380 shape. `THEME=light` or `THEME=dark` with `tools/make_panel.py` gives a solid panel instead.

## Font

Panel text uses **Audiowide** by Astigmatic, under the SIL Open Font License 1.1 (`tools/fonts/Audiowide-OFL.txt`). `tools/make_panel.py` converts every label to outlined paths in `res/Rift.svg`, so the plugin doesn't ship or load the font. To regenerate the panel: `pip install fonttools`, then `python3 tools/make_panel.py`.

## Licence

GPL-3.0-or-later, the same as ValleyRackFree. Plateau and the Valley DSP building blocks are © Dale Johnson / Valley Audio Soft. The algorithm is from Jon Dattorro, *Effect Design Part 1* (J. Audio Eng. Soc., 1997). Rift uses its own panel and the standard Rack components, and none of Valley's artwork.
