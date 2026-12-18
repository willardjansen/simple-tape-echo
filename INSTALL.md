# Simple Tape Echo: installing and use

A three-head tape echo with spring reverb, Motor Kill, stereo modes, chorus and LFO.

---

## Install

### Windows

Unzip and put `Simple Tape Echo.vst3` in:

```
C:\Program Files\Common Files\VST3\
```

For **Bitwig** (and Reaper, Studio One and other CLAP hosts), you can use
`Simple Tape Echo.clap` instead. Put it in:

```
C:\Program Files\Common Files\CLAP\
```

Then rescan plugins in your DAW.

### macOS

The build is universal (Apple Silicon and Intel) and needs macOS 11 or later. It has not
been tested in a DAW on macOS yet. Unzip and put `Simple Tape Echo.vst3` in:

```
/Library/Audio/Plug-Ins/VST3/
```

For CLAP hosts, put `Simple Tape Echo.clap` in:

```
/Library/Audio/Plug-Ins/CLAP/
```

To install for your user only, use the same folders under `~/Library/Audio/Plug-Ins/`.

The build is not signed with a Developer ID or notarised, so macOS blocks a downloaded
copy and your DAW may report it as broken. Clear the quarantine flag once, in Terminal:

```
xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Simple Tape Echo.vst3"
xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/CLAP/Simple Tape Echo.clap"
```

Then rescan plugins in your DAW.

---

## Basic use

**As an insert** on a synth, vocal or drum track: start from a preset, keep **Dry** at
100% and set **Echo** and **Spring** to taste.

**On a send/return (FX) track** (the classic dub way): set **Dry** to 0%, send the
tracks you want to throw into it, and ride the send, **Intensity** and **Repeat Rate**.

- **Cubase** (untested): add it to an FX track (*Project > Add Track > Effect*), then use
  the sends of your audio/instrument tracks.
- **Ableton Live** (untested): put it on a Return track and use the Send knobs.
- **Bitwig** (tested): use the CLAP on an FX track.

**Tricks**

- Turn **Repeat Rate** (Sync off) while echoes ring: they bend in pitch. Raise
  **Inertia** for slower, longer sweeps.
- Push **Intensity** past 100% for self-oscillation; pull it back before it gets out
  of hand. **Treble** down keeps it dubby.
- Automate **Motor Kill** at the end of a phrase: the echoes wind down like a tape
  machine switched off.

---

## Controls

| Control | What it does |
| --- | --- |
| **Mode** | Which playback heads you hear (1x, 2x, 3x the delay), with or without the spring. 12 is spring only. |
| **Sync** | Head 1 as a note length at the host tempo (heads 2 and 3 at 2x and 3x). |
| **Repeat Rate** | Head 1's delay when Sync is off: the tape speed. Changing it bends echoes. |
| **Intensity** | Feedback. Past ~100% it self-oscillates. |
| **Inertia** | How slowly the motor follows a new rate. |
| **Motor Kill** | Stops the tape motor; switch off to spin it up again. |
| **Drive** | Input level into the tape: saturation. The dry signal is untouched. |
| **Wow / Flutter** | Slow and fast tape speed wobble. |
| **Hiss** | Tape noise, which builds up with feedback. |
| **Bass / Treble** | Shelves on the echoes, inside the feedback loop. |
| **Low Cut / High Cut** | Filters on what goes into the unit. |
| **Decay** | How long the spring rings. |
| **Chorus / Rate** | Stereo chorus on the echoes. 0% is off. |
| **Stereo** | Mono, Stereo, Ping-Pong or Mid/Side. |
| **Spread** | Second tape runs slower (Stereo, Mid/Side): wider, independent echoes. |
| **Width** | Stereo width of the echoes and spring. |
| **LFO** | Shape, Target, Sync, Rate or Length, Amount (negative inverts). |
| **Dry / Echo / Spring / Output** | Levels. |

---

Free and open source under the GNU AGPLv3.
