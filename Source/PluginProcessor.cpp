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

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

namespace
{
    using Attributes = juce::AudioParameterFloatAttributes;

    juce::String signedDb (float v, int)    { return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB"; }
    juce::String percent (float v, int)     { return juce::String (juce::roundToInt (v)) + "%"; }
    juce::String signedPercent (float v, int) { return (v > 0.4f ? "+" : "") + juce::String (juce::roundToInt (v)) + "%"; }

    juce::String milliseconds (float v, int)
    {
        return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000.0f, 2) + " s";
    }

    juce::String hertz (float v, int)
    {
        return v < 1000.0f ? juce::String (v, v < 10.0f ? 2 : 0) + " Hz"
                           : juce::String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz";
    }

    juce::String lowCutText (float v, int m)   { return v <= 20.5f ? juce::String ("Off") : hertz (v, m); }
    juce::String highCutText (float v, int m)  { return v >= 19900.0f ? juce::String ("Off") : hertz (v, m); }

    juce::NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        juce::NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }

    std::unique_ptr<juce::AudioParameterFloat> floatParam (const char* id, const char* name,
                                                           juce::NormalisableRange<float> range, float def,
                                                           juce::String (*text) (float, int))
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def,
                                                            Attributes().withStringFromValueFunction (text));
    }

    std::unique_ptr<juce::AudioParameterChoice> choiceParam (const char* id, const char* name,
                                                             const juce::StringArray& items, int def)
    {
        return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def);
    }

    std::unique_ptr<juce::AudioParameterBool> boolParam (const char* id, const char* name, bool def)
    {
        return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def);
    }
}

//==============================================================================
juce::StringArray SimpleTapeEchoAudioProcessor::getModeNames()
{
    return { "1  Head 1", "2  Head 2", "3  Head 3", "4  Heads 2+3",
             "5  Head 1 + Spring", "6  Head 2 + Spring", "7  Head 3 + Spring", "8  Heads 1+2 + Spring",
             "9  Heads 2+3 + Spring", "10  Heads 1+3 + Spring", "11  All Heads + Spring", "12  Spring Only" };
}

// Stored by index in users' projects: add new divisions only at the end.
juce::StringArray SimpleTapeEchoAudioProcessor::getDivisionNames()
{
    return { "1/64", "1/32T", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D",
             "1/8", "1/4T", "1/8D", "1/4", "1/2T", "1/4D", "1/2" };
}

double SimpleTapeEchoAudioProcessor::divisionBeats (int index) noexcept
{
    static constexpr double beats[] = { 0.0625, 1.0 / 12.0, 0.125, 1.0 / 6.0, 0.1875, 0.25, 1.0 / 3.0, 0.375,
                                        0.5, 2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0 };
    return beats[juce::jlimit (0, 14, index)];
}

juce::StringArray SimpleTapeEchoAudioProcessor::getLfoDivisionNames()
{
    return { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16" };
}

double SimpleTapeEchoAudioProcessor::lfoDivisionBeats (int index) noexcept
{
    static constexpr double beats[] = { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25 };
    return beats[juce::jlimit (0, 6, index)];
}

// Order matches TapeEchoEngine::LfoDest.
juce::StringArray SimpleTapeEchoAudioProcessor::getLfoDestNames()
{
    return { "Off", "Repeat Rate", "Intensity", "Echo Level", "Reverb Level", "Bass", "Treble",
             "Width", "Pan", "Drive", "Chorus", "Wow" };
}

juce::AudioProcessorValueTreeState::ParameterLayout SimpleTapeEchoAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // ---------------------------------------------------------------- tape
    layout.add (choiceParam ("mode", "Mode", getModeNames(), 4));
    layout.add (boolParam ("sync", "Sync", true));
    layout.add (floatParam ("rate", "Repeat Rate", skewed (20.0f, 1500.0f, 200.0f), 250.0f, milliseconds));
    layout.add (choiceParam ("division", "Division", getDivisionNames(), 8));
    layout.add (floatParam ("intensity", "Intensity", { 0.0f, 120.0f, 0.1f }, 45.0f, percent));
    layout.add (floatParam ("inertia", "Motor Inertia", { 0.0f, 100.0f, 0.1f }, 40.0f, percent));
    layout.add (boolParam ("motor_kill", "Motor Kill", false));

    // ---------------------------------------------------------------- character
    layout.add (floatParam ("drive", "Drive", { -12.0f, 24.0f, 0.1f }, 0.0f, signedDb));
    layout.add (floatParam ("wow", "Wow", { 0.0f, 100.0f, 0.1f }, 25.0f, percent));
    layout.add (floatParam ("flutter", "Flutter", { 0.0f, 100.0f, 0.1f }, 20.0f, percent));
    layout.add (floatParam ("hiss", "Hiss", { 0.0f, 100.0f, 0.1f }, 10.0f, percent));

    // ---------------------------------------------------------------- tone
    layout.add (floatParam ("bass", "Bass", { -12.0f, 12.0f, 0.1f }, 0.0f, signedDb));
    layout.add (floatParam ("treble", "Treble", { -12.0f, 12.0f, 0.1f }, 0.0f, signedDb));
    layout.add (floatParam ("low_cut", "Low Cut", skewed (20.0f, 1000.0f, 150.0f), 20.0f, lowCutText));
    layout.add (floatParam ("high_cut", "High Cut", skewed (1000.0f, 20000.0f, 5000.0f), 20000.0f, highCutText));

    // ---------------------------------------------------------------- spring, stereo, chorus
    layout.add (floatParam ("reverb_decay", "Spring Decay", { 0.0f, 100.0f, 0.1f }, 50.0f, percent));
    layout.add (choiceParam ("stereo_mode", "Stereo Mode", getStereoNames(), 1));
    layout.add (floatParam ("spread", "Spread", { 0.0f, 100.0f, 0.1f }, 20.0f, percent));
    layout.add (floatParam ("width", "Width", { 0.0f, 200.0f, 0.1f }, 100.0f, percent));
    layout.add (floatParam ("chorus_depth", "Chorus", { 0.0f, 100.0f, 0.1f }, 0.0f, percent));
    layout.add (floatParam ("chorus_rate", "Chorus Rate", skewed (0.1f, 5.0f, 0.8f), 0.6f, hertz));

    // ---------------------------------------------------------------- LFO
    layout.add (choiceParam ("lfo_shape", "LFO Shape", getLfoShapeNames(), 0));
    layout.add (boolParam ("lfo_sync", "LFO Sync", false));
    layout.add (floatParam ("lfo_rate", "LFO Rate", skewed (0.02f, 20.0f, 1.0f), 0.5f, hertz));
    layout.add (choiceParam ("lfo_division", "LFO Division", getLfoDivisionNames(), 2));
    layout.add (choiceParam ("lfo_dest", "LFO Target", getLfoDestNames(), 0));
    layout.add (floatParam ("lfo_amount", "LFO Amount", { -100.0f, 100.0f, 0.1f }, 0.0f, signedPercent));

    // ---------------------------------------------------------------- mix
    layout.add (floatParam ("dry", "Dry", { 0.0f, 100.0f, 0.1f }, 100.0f, percent));
    layout.add (floatParam ("echo", "Echo Level", { 0.0f, 100.0f, 0.1f }, 60.0f, percent));
    layout.add (floatParam ("reverb", "Reverb Level", { 0.0f, 100.0f, 0.1f }, 30.0f, percent));
    layout.add (floatParam ("output", "Output", { -24.0f, 12.0f, 0.1f }, 0.0f, signedDb));

    return layout;
}

//==============================================================================
SimpleTapeEchoAudioProcessor::SimpleTapeEchoAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

float SimpleTapeEchoAudioProcessor::value (const char* id) const
{
    return apvts.getRawParameterValue (id)->load();
}

bool SimpleTapeEchoAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void SimpleTapeEchoAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    monoScratch.setSize (1, samplesPerBlock);
}

void SimpleTapeEchoAudioProcessor::reset()
{
    engine.reset();
}

TapeEchoEngine::Settings SimpleTapeEchoAudioProcessor::readSettings (double bpm) const
{
    TapeEchoEngine::Settings s;
    s.mode = (int) value ("mode");

    const bool sync = value ("sync") > 0.5f;
    s.delaySeconds = sync ? divisionBeats ((int) value ("division")) * 60.0 / bpm
                          : (double) value ("rate") / 1000.0;

    s.intensity = value ("intensity") / 100.0f;
    s.inertia = value ("inertia") / 100.0f;
    s.motorKill = value ("motor_kill") > 0.5f;
    s.driveDb = value ("drive");
    s.wow = value ("wow") / 100.0f;
    s.flutter = value ("flutter") / 100.0f;
    s.hiss = value ("hiss") / 100.0f;
    s.bassDb = value ("bass");
    s.trebleDb = value ("treble");
    s.lowCutHz = value ("low_cut");
    s.highCutHz = value ("high_cut");
    s.reverbDecay = value ("reverb_decay") / 100.0f;
    s.stereoMode = (int) value ("stereo_mode");
    s.spread = value ("spread") / 100.0f;
    s.width = value ("width") / 100.0f;
    s.chorusDepth = value ("chorus_depth") / 100.0f;
    s.chorusRateHz = value ("chorus_rate");
    s.lfoShape = (int) value ("lfo_shape");
    s.lfoRateHz = value ("lfo_sync") > 0.5f ? (float) (bpm / 60.0 / lfoDivisionBeats ((int) value ("lfo_division")))
                                            : value ("lfo_rate");
    s.lfoDest = (int) value ("lfo_dest");
    s.lfoAmount = value ("lfo_amount") / 100.0f;
    s.dryLevel = value ("dry") / 100.0f;
    s.echoLevel = value ("echo") / 100.0f;
    s.reverbLevel = value ("reverb") / 100.0f;
    s.outputDb = value ("output");
    return s;
}

void SimpleTapeEchoAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    double bpm = lastBpm.load();
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
            if (auto hostBpm = position->getBpm())
                if (*hostBpm > 10.0)
                    bpm = *hostBpm;
    lastBpm.store (bpm);

    const auto settings = readSettings (bpm);
    const int n = buffer.getNumSamples();

    if (buffer.getNumChannels() >= 2)
    {
        // Mono in, stereo out: the second channel arrives empty.
        if (getTotalNumInputChannels() == 1)
            buffer.copyFrom (1, 0, buffer, 0, 0, n);

        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n, settings);
    }
    else if (buffer.getNumChannels() == 1)
    {
        // Mono track: run the stereo engine and fold back down.
        if (monoScratch.getNumSamples() < n)
            monoScratch.setSize (1, n, false, false, true);

        auto* mono = buffer.getWritePointer (0);
        auto* other = monoScratch.getWritePointer (0);
        juce::FloatVectorOperations::copy (other, mono, n);
        engine.process (mono, other, n, settings);
        juce::FloatVectorOperations::add (mono, other, n);
        juce::FloatVectorOperations::multiply (mono, 0.5f, n);
    }
}

//==============================================================================
int SimpleTapeEchoAudioProcessor::getNumPrograms()                   { return Presets::count(); }
const juce::String SimpleTapeEchoAudioProcessor::getProgramName (int i) { return Presets::name (i); }

void SimpleTapeEchoAudioProcessor::setCurrentProgram (int index)
{
    currentPreset = juce::jlimit (0, Presets::count() - 1, index);
    Presets::apply (currentPreset, apvts);
}

void SimpleTapeEchoAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void SimpleTapeEchoAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, Presets::count() - 1, (int) state.getProperty ("preset", 0));
            apvts.replaceState (state);
        }
}

juce::AudioProcessorEditor* SimpleTapeEchoAudioProcessor::createEditor()
{
    return new SimpleTapeEchoAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimpleTapeEchoAudioProcessor();
}
