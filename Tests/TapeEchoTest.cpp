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

/*
    Headless harness: drives the engine directly for the DSP, and the processor for
    parameters, presets and state. Run TapeEchoTest; exit code 0 == pass.
    `TapeEchoTest --snapshot out.png` renders the editor for layout checks.

    Unless a test says otherwise: 48 kHz, and the "clean" settings below (no wow,
    flutter, hiss, chorus or inertia; echo only, no dry).
*/

#include "../Source/PluginProcessor.h"
#include "../Source/Presets.h"
#include "../Source/TapeEchoEngine.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <cmath>
#include <iostream>
#include <vector>

namespace
{

constexpr double sr = 48000.0;
int failures = 0;

void check (bool condition, const juce::String& what)
{
    std::cout << (condition ? "  [ok]   " : "  [FAIL] ") << what << std::endl;
    if (! condition)
        ++failures;
}

void section (const char* name)   { std::cout << std::endl << name << std::endl; }

struct Stereo
{
    std::vector<float> l, r;
    explicit Stereo (int n = 0) : l ((size_t) n, 0.0f), r ((size_t) n, 0.0f) {}
    int size() const { return (int) l.size(); }
};

TapeEchoEngine::Settings clean (int mode = 0, double delay = 0.2)
{
    TapeEchoEngine::Settings s;
    s.mode = mode;
    s.delaySeconds = delay;
    s.intensity = 0.0f;
    s.wow = s.flutter = s.hiss = 0.0f;
    s.inertia = 0.0f;
    s.chorusDepth = 0.0f;
    s.spread = 0.0f;
    s.stereoMode = TapeEchoEngine::stereo;
    s.echoLevel = 1.0f;
    s.reverbLevel = 0.0f;
    s.dryLevel = 0.0f;
    return s;
}

/** Runs `input` through a fresh engine in blocks; `change` may alter settings per block. */
template <typename Change>
Stereo run (const Stereo& input, TapeEchoEngine::Settings s, int block, Change change)
{
    TapeEchoEngine engine;
    engine.prepare (sr, block);
    Stereo out = input;

    for (int pos = 0; pos < out.size(); pos += block)
    {
        const int n = std::min (block, out.size() - pos);
        change (s, pos);
        engine.process (out.l.data() + pos, out.r.data() + pos, n, s);
    }
    return out;
}

Stereo run (const Stereo& input, const TapeEchoEngine::Settings& s, int block = 512)
{
    return run (input, s, block, [] (TapeEchoEngine::Settings&, int) {});
}

Stereo impulse (int length, int at = 100)
{
    Stereo s (length);
    s.l[(size_t) at] = s.r[(size_t) at] = 1.0f;
    return s;
}

Stereo sine (int length, double hz, float level = 0.5f)
{
    Stereo s (length);
    for (int i = 0; i < length; ++i)
        s.l[(size_t) i] = s.r[(size_t) i] = level * (float) std::sin (dsp::twoPi * hz * i / sr);
    return s;
}

int peakIndex (const std::vector<float>& x, int from, int to)
{
    int best = from;
    for (int i = from; i < to; ++i)
        if (std::abs (x[(size_t) i]) > std::abs (x[(size_t) best]))
            best = i;
    return best;
}

float peak (const std::vector<float>& x, int from, int to)
{
    float p = 0.0f;
    for (int i = std::max (0, from); i < std::min ((int) x.size(), to); ++i)
        p = std::max (p, std::abs (x[(size_t) i]));
    return p;
}

float rms (const std::vector<float>& x, int from, int to)
{
    double sum = 0.0;
    for (int i = from; i < to; ++i)
        sum += (double) x[(size_t) i] * x[(size_t) i];
    return (float) std::sqrt (sum / std::max (1, to - from));
}

/** Frequency from rising zero crossings in [from, to). */
double frequency (const std::vector<float>& x, int from, int to)
{
    int first = -1, last = -1, count = 0;
    for (int i = from + 1; i < to; ++i)
        if (x[(size_t) i - 1] < 0.0f && x[(size_t) i] >= 0.0f)
        {
            if (first < 0) first = i;
            last = i;
            ++count;
        }
    return count < 2 ? 0.0 : (count - 1) * sr / (last - first);
}

//==============================================================================
void testDryOnlyIsTransparent()
{
    section ("Dry only is transparent");
    auto s = clean();
    s.dryLevel = 1.0f;
    s.echoLevel = 0.0f;
    s.wow = 0.5f; s.hiss = 0.5f; s.chorusDepth = 0.5f;   // wet-only effects

    const auto in = sine ((int) sr, 220.0);
    const auto out = run (in, s);
    float diff = 0.0f;
    for (int i = 0; i < in.size(); ++i)
        diff = std::max ({ diff, std::abs (out.l[(size_t) i] - in.l[(size_t) i]), std::abs (out.r[(size_t) i] - in.r[(size_t) i]) });
    check (diff < 1.0e-6f, "echo and spring at 0%: output equals input (max diff " + juce::String (diff) + ")");
}

void testHeadTimes()
{
    section ("Heads repeat at 1x, 2x and 3x the delay");
    const double delay = 0.2;
    const auto in = impulse ((int) (sr * 1.0));

    for (int h = 0; h < 3; ++h)
    {
        const auto out = run (in, clean (h, delay));
        const int expected = 100 + (int) std::lround (delay * sr * (h + 1));
        const int found = peakIndex (out.l, 200, out.size());
        check (std::abs (found - expected) < 24, "head " + juce::String (h + 1) + " echo at "
               + juce::String (found - 100) + " samples (expected " + juce::String (expected - 100) + ")");
    }

    // A one-sample click comes back softened by tape loss, so compare with one head's echo.
    const float single = peak (run (in, clean (0, delay)).l, 200, (int) sr);
    const auto out = run (in, clean (3, delay));   // heads 2+3
    check (peak (out.l, 100 + 9600 - 50, 100 + 9600 + 50) < 0.01f * single, "mode 4 (heads 2+3) has no head 1 echo");
    check (peak (out.l, 100 + 19200 - 50, 100 + 19200 + 50) > 0.5f * single && peak (out.l, 100 + 28800 - 50, 100 + 28800 + 50) > 0.5f * single,
           "mode 4 has head 2 and head 3 echoes");
}

void testSync()
{
    section ("Sync resolves note lengths at the host tempo");
    SimpleTapeEchoAudioProcessor p;
    p.apvts.getParameter ("sync")->setValueNotifyingHost (1.0f);
    auto* division = p.apvts.getParameter ("division");
    division->setValueNotifyingHost (division->convertTo0to1 (8.0f));   // 1/8
    check (std::abs (p.readSettings (120.0).delaySeconds - 0.25) < 1.0e-9, "1/8 at 120 BPM = 250 ms");
    division->setValueNotifyingHost (division->convertTo0to1 (5.0f));   // 1/16
    check (std::abs (p.readSettings (128.0).delaySeconds - 60.0 / 128.0 / 4.0) < 1.0e-9, "1/16 at 128 BPM");
}

void testFeedback()
{
    section ("Feedback decays, and self-oscillation stays bounded");
    auto s = clean (0, 0.1);
    s.intensity = 0.6f;
    const auto out = run (impulse ((int) sr * 2), s);
    const float first = peak (out.l, 100 + 4800 - 60, 100 + 4800 + 60);
    const float third = peak (out.l, 100 + 14400 - 60, 100 + 14400 + 60);
    check (first > 0.1f && third < first * 0.6f && third > 0.01f, "repeats get quieter (" + juce::String (first, 3)
           + " -> " + juce::String (third, 3) + ")");

    s.intensity = 1.2f;
    s.driveDb = 12.0f;
    s.bassDb = 12.0f;
    Stereo burst (int (sr * 6));
    dsp::Noise noise;
    for (int i = 0; i < 4800; ++i)
        burst.l[(size_t) i] = burst.r[(size_t) i] = noise.next();
    const auto osc = run (burst, s);
    bool finite = true;
    for (auto v : osc.l) finite = finite && std::isfinite (v);
    const float late = peak (osc.l, (int) sr * 5, (int) sr * 6);
    check (finite && late < 3.0f, "120% intensity with boosts: finite, peak " + juce::String (late, 2));
    check (late > 0.05f, "and it does keep building (self-oscillation)");
}

void testRateChangeBendsPitch()
{
    section ("Changing the rate bends the pitch of echoes on the tape");
    auto s = clean (0, 0.3);
    s.inertia = 0.5f;
    const int change = (int) sr;
    const auto in = sine ((int) sr * 5, 1000.0);
    const auto out = run (in, s, 256, [&] (TapeEchoEngine::Settings& st, int pos)
    {
        st.delaySeconds = pos >= change ? 0.6 : 0.3;
    });

    const double before = frequency (out.l, (int) (0.6 * sr), (int) (0.95 * sr));
    const double during = frequency (out.l, change + (int) (0.05 * sr), change + (int) (0.35 * sr));
    const double after = frequency (out.l, (int) (4.3 * sr), (int) (4.9 * sr));
    check (std::abs (before - 1000.0) < 5.0, "steady: " + juce::String (before, 1) + " Hz");
    check (during < 900.0, "slowing the tape pitches echoes down: " + juce::String (during, 1) + " Hz");
    check (std::abs (after - 1000.0) < 10.0, "settled again: " + juce::String (after, 1) + " Hz");
}

void testMotorKill()
{
    section ("Motor Kill stops the tape, and it spins up again");
    auto s = clean (0, 0.15);
    s.intensity = 0.3f;
    const auto in = sine ((int) sr * 7, 500.0, 0.3f);
    const auto out = run (in, s, 512, [] (TapeEchoEngine::Settings& st, int pos)
    {
        st.motorKill = pos >= (int) (2 * sr) && pos < (int) (4 * sr);
    });

    const float running = rms (out.l, (int) (1.5 * sr), (int) (2.0 * sr));
    const float stopped = rms (out.l, (int) (3.5 * sr), (int) (4.0 * sr));
    const float again = rms (out.l, (int) (6.3 * sr), (int) (7.0 * sr));
    check (stopped < running * 0.05f, "stopped tape is silent (" + juce::String (stopped, 4) + " vs " + juce::String (running, 4) + ")");
    check (again > running * 0.5f, "echoes return after the motor restarts (" + juce::String (again, 4) + ")");

    bool finite = true;
    for (auto v : out.l) finite = finite && std::isfinite (v);
    check (finite, "no NaNs through stop and restart");
}

void testStereoModes()
{
    section ("Ping-pong and spread");
    auto s = clean (0, 0.1);
    s.stereoMode = TapeEchoEngine::pingPong;
    s.intensity = 0.7f;
    const auto pp = run (impulse ((int) sr), s);
    const int d = 4800;
    check (peak (pp.l, 100 + d - 40, 100 + d + 40) > 0.1f && peak (pp.r, 100 + d - 40, 100 + d + 40) < 0.001f,
           "first repeat on the left only");
    check (peak (pp.r, 100 + 2 * d - 60, 100 + 2 * d + 60) > 0.03f && peak (pp.l, 100 + 2 * d - 60, 100 + 2 * d + 60) < 0.001f,
           "second repeat on the right only");

    s = clean (0, 0.2);
    s.spread = 1.0f;
    const auto wide = run (impulse ((int) sr), s);
    const int left = peakIndex (wide.l, 200, wide.size()) - 100;
    const int right = peakIndex (wide.r, 200, wide.size()) - 100;
    check (std::abs (left - 9600) < 24 && std::abs (right - 14400) < 30,
           "spread 100%: right tape 1.5x slower (" + juce::String (left) + " / " + juce::String (right) + ")");
}

void testSpring()
{
    section ("Spring tank rings and dies away");
    auto s = clean (11);   // spring only
    s.reverbLevel = 1.0f;
    s.reverbDecay = 0.5f;
    const auto out = run (impulse ((int) sr * 4), s);
    const float tail = rms (out.l, (int) (0.05 * sr), (int) (0.5 * sr));
    const float end = rms (out.l, (int) (3.5 * sr), (int) (4.0 * sr));
    check (tail > 1.0e-3f, "rings after the hit (" + juce::String (tail, 5) + ")");
    check (end < tail * 0.01f, "and decays (" + juce::String (end, 6) + ")");
    check (peak (out.l, 0, (int) sr * 4) < 1.0f, "no echo in spring-only mode, level sane");
}

void testBlockSizeIndependence()
{
    section ("Block size doesn't change the result");
    auto s = clean (10, 0.12);
    s.intensity = 0.7f; s.wow = 0.6f; s.flutter = 0.6f; s.hiss = 0.5f; s.chorusDepth = 0.5f;
    s.reverbLevel = 0.5f; s.inertia = 0.3f; s.bassDb = 3.0f; s.trebleDb = -4.0f; s.lowCutHz = 120.0f;
    s.lfoDest = TapeEchoEngine::destRate; s.lfoAmount = 0.5f; s.lfoRateHz = 1.3f; s.lfoShape = TapeEchoEngine::smoothRandom;
    s.dryLevel = 1.0f;

    Stereo in ((int) sr * 2);
    dsp::Noise noise (7);
    for (int i = 0; i < in.size(); ++i)
        in.l[(size_t) i] = in.r[(size_t) i] = (i % 12000 < 2000) ? 0.4f * noise.next() : 0.0f;

    const auto a = run (in, s, 512);
    const auto b = run (in, s, 37);
    float diff = 0.0f;
    for (int i = 0; i < in.size(); ++i)
        diff = std::max ({ diff, std::abs (a.l[(size_t) i] - b.l[(size_t) i]), std::abs (a.r[(size_t) i] - b.r[(size_t) i]) });
    check (diff < 1.0e-5f, "512 vs 37 samples per block (max diff " + juce::String (diff) + ")");
}

void testExtremes()
{
    section ("Extreme settings stay finite");
    TapeEchoEngine::Settings s;
    s.mode = 10; s.delaySeconds = 0.02; s.intensity = 1.2f; s.driveDb = 24.0f; s.bassDb = 12.0f; s.trebleDb = 12.0f;
    s.wow = s.flutter = s.hiss = 1.0f; s.reverbDecay = 1.0f; s.reverbLevel = 1.0f; s.echoLevel = 1.0f;
    s.chorusDepth = 1.0f; s.chorusRateHz = 5.0f; s.width = 2.0f; s.spread = 1.0f; s.stereoMode = TapeEchoEngine::midSide;
    s.lfoDest = TapeEchoEngine::destRate; s.lfoAmount = 1.0f; s.lfoRateHz = 20.0f; s.lfoShape = TapeEchoEngine::square;

    Stereo in ((int) sr * 3);
    dsp::Noise noise (3);
    for (int i = 0; i < in.size(); ++i) { in.l[(size_t) i] = noise.next(); in.r[(size_t) i] = noise.next(); }

    const auto out = run (in, s);
    bool finite = true;
    float p = 0.0f;
    for (int i = 0; i < out.size(); ++i)
    {
        finite = finite && std::isfinite (out.l[(size_t) i]) && std::isfinite (out.r[(size_t) i]);
        p = std::max ({ p, std::abs (out.l[(size_t) i]), std::abs (out.r[(size_t) i]) });
    }
    check (finite && p < 12.0f, "everything maxed: finite, peak " + juce::String (p, 2));

    s.delaySeconds = 1.5; s.lfoAmount = -1.0f; s.lfoRateHz = 0.02f;
    const auto slow = run (in, s);
    bool finite2 = true;
    for (auto v : slow.l) finite2 = finite2 && std::isfinite (v);
    check (finite2, "longest delay with the rate LFO at its slowest: finite");
}

//==============================================================================
void testPresetsAndState()
{
    section ("Presets and state");
    SimpleTapeEchoAudioProcessor p;
    p.setRateAndBufferSizeDetails (sr, 512);
    p.prepareToPlay (sr, 512);

    bool allOk = true;
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        p.setCurrentProgram (i);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        for (int b = 0; b < 40; ++b)
        {
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < 512; ++k)
                    buffer.setSample (c, k, 0.3f * (float) std::sin (k * 0.05 + c));
            p.processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < 512; ++k)
                    allOk = allOk && std::isfinite (buffer.getSample (c, k)) && std::abs (buffer.getSample (c, k)) < 8.0f;
        }
    }
    check (allOk, juce::String (p.getNumPrograms()) + " presets all process cleanly");

    p.setCurrentProgram (1);
    check (std::abs (p.apvts.getRawParameterValue ("intensity")->load() - 72.0f) < 0.2f, "Dub Echo sets intensity 72%");
    check ((int) p.apvts.getRawParameterValue ("mode")->load() == 8, "Dub Echo uses mode 9 (heads 2+3 + spring)");

    p.apvts.getParameter ("wow")->setValueNotifyingHost (0.77f);
    juce::MemoryBlock state;
    p.getStateInformation (state);

    SimpleTapeEchoAudioProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    check (std::abs (q.apvts.getParameter ("wow")->getValue() - 0.77f) < 1.0e-4f, "state round-trips");
    check (q.getCurrentProgram() == 1, "and remembers the preset");

    p.setCurrentProgram (0);
    check (p.apvts.getRawParameterValue ("motor_kill")->load() < 0.5f, "Init leaves the motor running");
}

void testMonoBus()
{
    section ("Mono track");
    SimpleTapeEchoAudioProcessor p;
    juce::AudioProcessor::BusesLayout mono;
    mono.inputBuses.add (juce::AudioChannelSet::mono());
    mono.outputBuses.add (juce::AudioChannelSet::mono());
    check (p.setBusesLayout (mono), "mono in / mono out accepted");
    p.setRateAndBufferSizeDetails (sr, 256);
    p.prepareToPlay (sr, 256);

    juce::AudioBuffer<float> buffer (1, 256);
    juce::MidiBuffer midi;
    bool ok = true;
    for (int b = 0; b < 100; ++b)
    {
        for (int k = 0; k < 256; ++k)
            buffer.setSample (0, k, b == 0 && k == 0 ? 1.0f : 0.0f);
        p.processBlock (buffer, midi);
        for (int k = 0; k < 256; ++k)
            ok = ok && std::isfinite (buffer.getSample (0, k));
    }
    check (ok, "processes without the second channel");
}

//==============================================================================
int snapshot (const juce::File& file)
{
    SimpleTapeEchoAudioProcessor p;
    p.setRateAndBufferSizeDetails (sr, 512);
    p.prepareToPlay (sr, 512);
    p.setCurrentProgram (1);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 60; ++b)
    {
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 512; ++k)
                buffer.setSample (c, k, 0.4f * (float) std::sin ((b * 512 + k) * 0.03));
        p.processBlock (buffer, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat png;
    return png.writeImageToStream (image, out) ? 0 : 1;
}

} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    if (argc == 3 && juce::String (argv[1]) == "--snapshot")
        return snapshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));

    testDryOnlyIsTransparent();
    testHeadTimes();
    testSync();
    testFeedback();
    testRateChangeBendsPitch();
    testMotorKill();
    testStereoModes();
    testSpring();
    testBlockSizeIndependence();
    testExtremes();
    testPresetsAndState();
    testMonoBus();

    std::cout << std::endl << (failures == 0 ? "All tests passed." : juce::String (failures) + " test(s) FAILED.")
              << std::endl;
    return failures == 0 ? 0 : 1;
}
