# Simple Tape Echo: spec

## 1. Why

Asked for on 2026-12-07: a three-head tape echo with spring, like the classic mid-70s
units, after looking at Arturia Delay TAPE-201 and a hardware-modelled tape echo plugin.
He already owns Soundtoys EchoBoy, UVI Tape Delay, Air-G Echoes, FabFilter Timeless 3
and Live 12's Echo; none of them works like the original: three heads with the mode
selector, a spring in the box, and a motor whose speed bends the echoes on the tape.
v0.1 scope he chose: core tape echo, stereo modes, Motor Kill + inertia, chorus + LFO.

Naming: our own ("Simple Tape Echo"); no Roland/Arturia names, panel or branding.

## 2. Signal flow

```
input ─> low/high cut ─> drive ─> record amp (tanh, slight bias) ─> tape ─> heads
                                     ▲                                       │
                                     └─ intensity ─ dc ─ treble ─ bass ─ loss ─┘ (sum of
                                                                               active heads)
echo ─> chorus ─┐
spring ─────────┼─> width ─> + dry ─> output
                │
spring input = send + 0.35 * echo (modes 5-12)
```

## 3. Done (v0.1)

- [x] Position-based tape loop (`TapeLoop`): per-sample tape position stored with each
      recorded sample; heads at 1x/2x/3x of a reference distance read by inverse lookup
      with Hermite interpolation. Speed changes pitch-shift recorded echoes; a stopped
      tape freezes the read point; head output falls with speed (silent when stopped).
- [x] 12 modes, Repeat Rate (20 ms – 1.5 s) or Sync (1/64 – 1/2), Intensity 0–120%
      with self-oscillation bounded by the record amp, Inertia (motor time constant
      8 ms – 1.5 s), Motor Kill (≥ 350 ms motor time constant, spin-up after).
- [x] Tape loss low-pass following speed, 45 Hz high-pass and DC block in the loop,
      Bass (150 Hz shelf) and Treble (2.8 kHz shelf) in the loop.
- [x] Drive with partial make-up gain; Low Cut / High Cut on the send.
- [x] Wow (two slow sines) and Flutter (6.3 + 11.1 Hz), different per tape; Hiss
      recorded into the loop.
- [x] Spring tank: two springs per channel, 18 stretched allpasses inside each loop,
      tanh in the loop, band-limited in and out.
- [x] Stereo modes Mono / Stereo / Ping-Pong / Mid-Side, Spread (second tape up to
      1.5x slower), Width.
- [x] Chorus: triangle-swept 6–12.5 ms delay, 7 kHz tone, 0% exactly bypassed.
- [x] LFO: Sine, Triangle, Square, Saw, S&H, Smooth Random; free or synced; 11 targets.
- [x] Everything per sample and smoothed; filter coefficients refreshed every 16
      samples on a global counter (block-size independent).
- [x] 12 factory presets, state save/load, mono and mono-to-stereo buses.
- [x] Editor with the animated tape loop, head lights, spring, record meter, delays.
- [x] Test harness (`TapeEchoTest`): transparency, head timing, sync, feedback,
      pitch bend on rate change, Motor Kill, ping-pong, spread, spring, block size,
      extremes, presets, state, mono bus; `--snapshot` for the editor.

## 4. Open questions / to check in a DAW

- Does the spring sound springy enough? It's a simplified model; tune `SpringReverb`
  (allpass count, coefficient, K) by ear.
- Is the default Hiss (10%) audible enough to feel like tape without being annoying?
- Motor Kill spin-down time (≥ 350 ms constant) — fast enough for drops?
- Wow/Flutter depth ranges at 100%.

## 5. Later

- Tape age / head wear (extra high loss, dropouts), motor "kick" at start-up.
- Input VU meter, per-head level/pan, reverse heads.
- MIDI note to trigger Motor Kill / spin-up (like Simple Stutter's Brake).
- Resizable editor.
- macOS build (CI ready, commented out until tried on a Mac).
