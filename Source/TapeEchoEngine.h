/*
    Simple Tape Echo -- a three-head tape echo with spring reverb.
    Copyright (C) 2026 Willard Jansen

    This program is free software: you can redistribute it and/or modify it under the
    terms of the GNU Affero General Public License as published by the Free Software
    Foundation, either version 3 of the License, or (at your option) any later version.

    This program is distributed in the hope that it will be useful, but WITHOUT ANY
    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
    PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.

    You should have received a copy of the GNU Affero General Public License along with
    this program. If not, see <https://www.gnu.org/licenses/>.
*/

#pragma once

#include "DspHelpers.h"
#include "SpringReverb.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

//==============================================================================
/** One loop of tape with a record head and three playback heads.

    The tape is modelled by position, not as a delay line with a variable time: every
    recorded sample is stored with the tape position it was written at, and each head
    reads whatever passes under it, a fixed distance further along. Changing the speed
    therefore does what a motor does: echoes already on the tape speed up or slow down
    (pitch goes with them), and new delay times follow. Stopping the motor stops the
    tape, so the heads go quiet and pitch down to nothing.

    Positions are in "tape units": one unit per sample at speed 1. */
class TapeLoop
{
public:
    static constexpr int numHeads = 3;

    void prepare (double sampleRate, double maxSeconds, double referenceSeconds);
    void reset() noexcept;

    /** What the three heads pick up from the tape as it is now. */
    void read (std::array<float, numHeads>& heads) noexcept;

    /** Records `input` at the record head, then moves the tape on by `speed`. */
    void write (float input, float speed) noexcept;

    /** Distance from the record head to head h (0-based) in tape units. */
    double headDistance (int h) const noexcept   { return reference * (h + 1); }

private:
    float readAt (int64_t& index, double target) const noexcept;

    std::vector<float> audio;
    std::vector<double> position;
    int size = 0;
    int64_t written = 0;          // samples recorded so far (absolute)
    double tapePosition = 0.0;
    double reference = 4800.0;    // head 1's distance
    std::array<int64_t, numHeads> readIndex {};
};

//==============================================================================
/** The whole unit: input stage, tape loops, feedback path, spring tank, chorus, LFO
    and the stereo modes. Every control is smoothed per sample, so the result does not
    depend on the host's block size. */
class TapeEchoEngine
{
public:
    static constexpr int numModes = 12;
    static constexpr int numStereoModes = 4;

    enum StereoMode { mono = 0, stereo, pingPong, midSide };
    enum LfoShape { sine = 0, triangle, square, sawDown, sampleHold, smoothRandom };
    enum LfoDest
    {
        destOff = 0, destRate, destIntensity, destEchoLevel, destReverbLevel, destBass, destTreble,
        destWidth, destPan, destDrive, destChorus, destWow
    };

    struct Mode
    {
        bool heads[TapeLoop::numHeads];
        bool reverb;
    };

    /** The 12 positions of the mode selector: 1-4 echo only, 5-11 echo and spring,
        12 spring only. */
    static const Mode& mode (int index) noexcept;
    static bool modeHasEcho (int index) noexcept;

    struct Settings
    {
        int mode = 4;                 // 0..11
        double delaySeconds = 0.25;   // head 1, already resolved from Rate or Sync
        float intensity = 0.45f;      // 0..1.2, feedback
        float driveDb = 0.0f;         // input drive into the tape
        float bassDb = 0.0f, trebleDb = 0.0f;
        float lowCutHz = 20.0f, highCutHz = 20000.0f;   // on the send into the unit
        float echoLevel = 0.6f, reverbLevel = 0.3f, dryLevel = 1.0f;
        float reverbDecay = 0.5f;     // 0..1
        float wow = 0.25f, flutter = 0.2f, hiss = 0.1f;   // 0..1
        float inertia = 0.4f;         // 0..1
        bool motorKill = false;
        int stereoMode = stereo;
        float spread = 0.2f;          // 0..1, second tape runs slower
        float width = 1.0f;           // 0..2 on the wet signal
        float chorusDepth = 0.0f;     // 0..1, 0 = off
        float chorusRateHz = 0.6f;
        int lfoShape = sine;
        float lfoRateHz = 0.5f;
        int lfoDest = destOff;
        float lfoAmount = 0.0f;       // -1..1
        float outputDb = 0.0f;
    };

    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;

    /** Processes a stereo buffer in place. */
    void process (float* left, float* right, int numSamples, const Settings&) noexcept;

    //==============================================================================
    // For the editor.
    double getSampleRate() const noexcept                 { return sampleRate; }
    float getSpeed (int tape) const noexcept              { return meterSpeed[(size_t) tape].load(); }
    float getNominalSpeed (int tape) const noexcept       { return meterNominal[(size_t) tape].load(); }
    float getRecordLevel() const noexcept                 { return meterRecord.load(); }
    float getLfoValue() const noexcept                    { return meterLfo.load(); }

    /** Delay of head h (0-based) at the tape's current speed, in seconds. */
    double getHeadDelaySeconds (int tape, int h) const noexcept;

    /** The tape speed that gives head 1 a delay of `seconds`. */
    double speedForDelay (double seconds) const noexcept  { return referenceSeconds / seconds; }

    static constexpr double referenceSeconds = 0.1;       // head 1 at speed 1
    static constexpr double maxTapeSeconds = 10.0;

private:
    struct Channel
    {
        TapeLoop tape;
        float speed = 1.0f;
        float echoOut = 0.0f;      // last echo sample, feeds back
        dsp::Biquad loss, lossHigh, bass, treble, lowCut, highCut;
        dsp::DcBlock dc;
        SpringReverb spring;
        std::vector<float> chorusLine;
        int chorusWrite = 0;
        dsp::Biquad chorusTone;
        double wowPhase = 0.0, flutterPhase = 0.0, flutterPhase2 = 0.0;
        float wowWalk = 0.0f;
        dsp::Noise noise;
    };

    float lfoTick() noexcept;
    float chorus (Channel&, float x, float depth, double phase) noexcept;
    void updateFilters (const Settings&, float bassDb, float trebleDb, float lowCut, float highCut) noexcept;

    double sampleRate = 48000.0;
    std::array<Channel, 2> channels;

    // Smoothed controls.
    dsp::Smoother sIntensity, sEcho, sReverb, sDry, sDrive, sWidth, sOutput, sChorus,
                  sWow, sFlutter, sHiss, sBass, sTreble, sLowCut, sHighCut, sSpread, sDecay;

    double lfoPhase = 0.0, chorusPhase = 0.0;
    float lfoHeld = 0.0f, lfoFrom = 0.0f, lfoTo = 0.0f;
    int lfoLastShape = -1;
    dsp::Noise lfoNoise { 0x1234567u }, wowNoise { 0x7654321u };
    int64_t sampleCounter = 0;
    float lastBass = 1e9f, lastTreble = 1e9f, lastLowCut = -1.0f, lastHighCut = -1.0f;
    float recordPeak = 0.0f;
    bool snapNext = true;
    dsp::Smoother sReverbGate, sLfoOut;

    std::array<std::atomic<float>, 2> meterSpeed {}, meterNominal {};
    std::atomic<float> meterRecord { 0.0f }, meterLfo { 0.0f };
};
