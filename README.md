# Simple Tape Echo

A free VST3/CLAP tape echo in the style of the mid-70s three-head units: a loop of tape
running past a record head and three playback heads, a 12-position mode selector, a
spring reverb tank, and a motor whose speed *is* the repeat rate, so turning the rate
bends the pitch of the echoes already on the tape. Plus the things the hardware never
had: host sync, stereo modes, a chorus, an LFO, and a Motor Kill switch.

The design and what's left to do are in [SPEC.md](SPEC.md).

## How it works

```
input ─> low/high cut ─> drive ─> record amp ─> [ tape loop ] ─> heads 1, 2, 3 ─┐
                                      ▲                                          │
                                      └── intensity ── bass/treble ── tape loss ─┤
                                                                                 ▼
               dry ───────────────────────────────────────────> mix <── chorus ── echo
               input + some echo ──> spring tank ─────────────>  ▲
                                                                 └── width, output
```

**The tape.** The tape is modelled by position, not as a delay line with a delay
time. Every sample is recorded with the tape position it was written at, and each head
reads whatever passes under it. Head 2 sits twice as far from the record head as head
1, head 3 three times, so they repeat at 1x, 2x and 3x the delay. Because the motor
moves the tape, a speed change behaves like the real thing: echoes already on the tape
speed up or slow down and their pitch follows, and the new delay settles in as the
motor gets there (**Inertia**).

**Repeat Rate / Sync.** Free: head 1's delay in ms (20 ms to 1.5 s). Sync: head 1 as a
note length at the host tempo, so 1/16 gives 1/16, 1/8 and 3/16 on the three heads.

**Mode.** 1–4 echo only (head 1, 2, 3, heads 2+3), 5–11 echo and spring (each head,
1+2, 2+3, 1+3, all three), 12 spring only.

**Intensity** is the feedback. Every pass goes through tape loss (darker the slower
the tape runs), the **Bass** and **Treble** controls and the record amp's saturation,
so repeats darken and soften. Past about 100% it builds into self-oscillation, held
back by the tape.

**Character.** **Drive** pushes the input into the tape for saturation (the dry signal
stays clean). **Wow** and **Flutter** wobble the motor slowly and quickly. **Hiss** is
tape noise, recorded with the echoes, so it builds up with feedback like the real
thing. **Low Cut** and **High Cut** filter what goes into the unit.

**Motor Kill** cuts the motor: the tape slows to a stop, the echoes pitch down and die
away, and when you switch it back on the motor spins up again (and the backlog plays
back fast). Automate it for drops.

**Spring.** The tank hears the input and some of the echoes. A delay loop with a
cascade of stretched allpass filters inside it gives the chirpy, drippy spring sound.
**Decay** sets how long it rings, **Spring** under Mix its level.

**Stereo.** **Mono**: one tape. **Stereo**: a tape per side. **Ping-Pong**: the repeats
alternate left and right. **Mid/Side**: separate tapes for the centre and the sides.
**Spread** runs the second tape slower in Stereo and Mid/Side, so the right (or side)
echoes land later: independent, super-wide tape loops. **Width** sets the width of the
echoes and spring.

**Chorus** is a bucket-brigade style stereo chorus on the echoes. 0% is off.

**LFO** with six shapes, free or synced, moving one of: Repeat Rate (tape sweeps),
Intensity, Echo Level, Reverb Level, Bass, Treble, Width, Pan, Drive, Chorus or Wow.

The display shows the tape moving at the motor's speed, the heads the mode uses, the
spring, the record level and each head's current delay.

## Presets

Init, Dub Echo, Slapback, Techno Throw, Space Wash, Runaway, Wide Tape, Warped
Cassette, Spring Only, Ping-Pong 1/8, Siren Sweep, Stereo Drift.

## Build

See [CLAUDE.md](CLAUDE.md). `.\build.ps1` builds, runs the test harness and installs.

---

Free and open source under the GNU AGPLv3. Not affiliated with, or a copy of, any
hardware maker's product; "tape echo" describes the kind of device it imitates.
