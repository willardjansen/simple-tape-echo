## Simple Tape Echo 0.1.1

The first macOS build. The plugin itself is unchanged from 0.1.0, so on Windows there is no
need to update.

- **macOS download**, VST3 and CLAP, universal (Apple Silicon and Intel), for macOS 11 or later.
  It is not notarised, so you need to clear the quarantine flag once: see `INSTALL.md`.

## Simple Tape Echo 0.1.0

The first release: a free three-head tape echo with a spring reverb, in the style of the
mid-70s units, plus the things the hardware never had.

- **A real tape loop.** The repeat rate is the motor speed, so turning it bends the pitch
  of echoes already on the tape. **Inertia** sets how slowly the motor follows.
- **12-position Mode.** Heads at 1x, 2x and 3x the delay, alone or combined, with or
  without the spring, or spring only.
- **Sync** to the host tempo, or free from 20 ms to 1.5 s.
- **Intensity** up to 120%: self-oscillation, held back by tape saturation.
- **Motor Kill.** The tape winds down to a stop and spins back up. Automate it for drops.
- **Character.** Drive into the tape, Wow, Flutter and Hiss that builds up with feedback.
- **Tone.** Bass and Treble inside the feedback loop, Low Cut and High Cut on the input.
- **Stereo.** Mono, Stereo, Ping-Pong or Mid/Side, Spread for independent wide tapes,
  and Width.
- **Chorus** on the echoes and an **LFO** with 6 shapes and 11 targets (Repeat Rate gives
  tape sweeps).
- **12 presets**, from Dub Echo and Slapback to Siren Sweep and Stereo Drift.

**Windows and macOS** (universal), VST3 and CLAP. The macOS build has not been
tested in a DAW yet. **Tested in Bitwig on Windows** (CLAP). Cubase and Ableton
Live should work but are untested. See `INSTALL.md` in the download.
