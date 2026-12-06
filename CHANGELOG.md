# Changelog

## 2.0.15
- Performance: about 2.5x less CPU in normal use and about 1.5x less with every bend under CV (test/bench.cpp: roughly 200 → 76 ns per sample typical, 625 → 400 ns worst case, on the build machine). Sound is unchanged: Plateau parity, stress, guard and click tests give the same results as before.
  - The DSP's per-sample setters now do work only when their value changes (no more recomputing every delay length, filter cutoff, LFO and allpass gain 48,000 times a second).
  - The bend-glide loop is skipped entirely once nothing is gliding.
  - Output taps are split into whole and fractional samples once per change, so each of the 14 taps is a plain buffer read.
  - exp2 instead of pow for octave bends; pre-delay CV and the SLEW knob only call pow/exp when they change or are patched.

## 2.0.14
- Plateau section re-arranged to follow Plateau's own panel: DRY | WET, IN LO | IN HI, then SIZE · DIFFUSION · DECAY together, VERB LO | VERB HI, then SPEED · SHAPE · DEPTH. Paired controls sit in wide cells with the attenuverter and jack beside the knob; the damping labels are back to "VERB LO CUT" / "VERB HI CUT".

## 2.0.13
- plugin.json now points at the GitHub repo (source, plugin, manual and changelog URLs), as the VCV Library requires.
- First GitHub release.

## 2.0.12
- Removed the shading: the panel is now the transparent layout placed directly on the photo (no cell tint, no header band).

## 2.0.11
- Photo background (rift canyon, res/background.jpg, 2460 × 1520) drawn behind the panel.
- Panel SVG no longer has a solid fill; cells are a 55% dark tint so the photo shows through and the controls stay readable; a light dark band sits behind the header.

## 2.0.10
- Header 1.2 mm taller for more breathing room; RIFT (now 7 mm em) is centred between the top frame line and the header base line. Ornaments, wordmark and HP badge follow its centre.
- Controls below the header moved down to make room (bend rows 0.3 mm shorter, Plateau rows 0.3 mm closer).

## 2.0.9
- Header contents centred between the top frame line and the header base line, with a slightly smaller title for more room above and below.

## 2.0.8
- Title a little smaller and lower, leaving about 1.4 mm between RIFT and the top frame line; ornaments re-centred on it.

## 2.0.7
- Header lowered 0.9 mm (title, ornaments, wordmark and HP badge together) so the title clears the top frame line.

## 2.0.6
- Renamed from Trench to Rift everywhere: plugin slug, module slug, model, classes, namespace, source files, panel art and docs. Rack sees this as a new plugin, so remove the old Trench .vcvplugin, and patches saved with Trench need the module re-added as Rift.

## 2.0.5
- Header rift ornaments moved down 0.6 mm for clear space under the top frame line.

## 2.0.5
- Header rift ornaments moved down 0.6 mm for clearance below the top border.

## 2.0.4
- New header ornament unique to Rift: a stepped rift cross-section (terraced walls, teal strata, copper drop at the floor) on both sides of the title, replacing the borrowed bridge ornament.
- Header ornaments, wordmark and HP badge now share the title's vertical centre (they sat high before).
- Header frame corners are terraced steps instead of chamfers.

## 2.0.3
- JingleEngle branding: copper frame, header with the JINGLEENGLE wordmark, RIFT title and 41 HP badge.
- Light steel panel; every label is white text with a dark outline, baked into the SVG as paths (no runtime font).
- Ornamentation: chamfered cells with corner brackets, tier-coloured cell borders, knob tick rays, dashed diamond links between each attenuverter and its jack, diamonds on row/section joins, copper rings around the screws.
- Small layout nudges to make room for the header.

## 2.0.2
- Panel font is now Audiowide (SIL OFL, bundled in res/fonts) at one consistent label size, larger than before.
- Labels shortened so they fit (rank numbers dropped from labels: the order shows rank, and each tooltip still gives it).
- Bottom row: LATCH and TUNED labels moved under their buttons; tier legend reads DEEP · MID · SHALLOW.

## 2.0.1
- Knobs use Rack's standard drag modifiers again (Ctrl = fine, Ctrl+Shift = finer, Shift = faster).
- Bend SLEW knob (1 ms – 2 s, default 50 ms) glides all bends and their CV to stop knob-turn clicks.
- Output taps move fractionally (still bit-exact with Plateau at stock).
- RANDOM button: randomizes the 33 bend knobs within safe limits.
- CV input + attenuverter on every bend knob (panel now 41 HP).

## 2.0.0
- First build: Plateau port plus 33 bend knobs ranked by impact, runaway guard, tested limits.
