# Working in this repo

A JUCE 9 VST3/CLAP audio effect: a three-head tape echo with spring reverb. Read
`README.md` for the model and `SPEC.md` for the plan and what is done.

## Build and test

```powershell
.\build.ps1          # configure if needed, build Release, run tests, install
.\build.ps1 -SkipInstall
```

CMake is **not on PATH**. Use `C:\Program Files\CMake\bin\cmake.exe` if invoking it
directly. Generator `Visual Studio 17 2022 -A x64`.

**Run `TapeEchoTest.exe` after every change to the engine or processor.** A clean
compile is not evidence the echo is right. `TapeEchoTest.exe --snapshot out.png`
renders the editor for layout checks.

Installing fails while a host has the plugin open. Ask for the host to be closed rather
than retrying.

Releases follow the other Simple plugins: bump `project(... VERSION ...)`, write
`RELEASE_NOTES.md` (the workflow reads it), tag `v*` and push the tag.

## Conventions

- JUCE house style: `juce::` qualified, no `using namespace`, Allman braces, space before
  the argument paren, 4 spaces.
- Keep `juce_recommended_warning_flags` clean.
- Audio-thread code allocates nothing. Only `prepare` allocates (the tape buffers are
  10 s per channel, plus a double per sample for positions).
- No namespace-scope objects initialised from another file's statics (colours are
  functions returning literals). `--snapshot` can't catch that; check in a host.
- Tests set every setting they depend on explicitly (see `clean()` in the harness).

## Invariants: do not "simplify" these away

- **The tape is position-based.** Don't replace `TapeLoop` with a variable-delay line:
  speed changes must pitch-shift what is already on the tape, and a stopped motor must
  freeze the tape. `testRateChangeBendsPitch` and `testMotorKill` pin this.
- **Dry only is exact.** Echo and spring at 0% pass the input bit-exactly
  (`testDryOnlyIsTransparent`); everything wet-only sits on the wet path.
- **Everything is per sample**, and filter coefficients refresh on a global sample
  counter, so output is independent of block size (`testBlockSizeIndependence`).
- **Feedback goes through the record amp's saturation**; that is what keeps 120%
  intensity bounded. Don't add a hard clip or a limiter instead.
- Choice lists (mode, division, stereo, LFO shape/length/target) are stored by index in
  users' projects: add items only at the end. Parameter IDs are stored too: never
  rename them. Never change the `CLAP_ID` or `PLUGIN_CODE` (Stec).
