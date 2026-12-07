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

#include "TapeEchoEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

//==============================================================================
/** A three-head tape echo in the style of the mid-70s units: a tape loop with a
    record head and three playback heads, a 12-position mode selector, an integrated
    spring tank, and a motor whose speed sets the repeat rate (so turning it bends the
    pitch of the echoes already on the tape).

    Signal flow: input -> low/high cut -> drive -> tape (record, three heads, tape loss,
    bass/treble, feedback through the record amp) -> chorus -> width -> mix with the
    dry signal and the spring. */
class SimpleTapeEchoAudioProcessor final : public juce::AudioProcessor
{
public:
    static juce::StringArray getModeNames();
    static juce::StringArray getDivisionNames();
    static double divisionBeats (int index) noexcept;
    static juce::StringArray getStereoNames()    { return { "Mono", "Stereo", "Ping-Pong", "Mid/Side" }; }
    static juce::StringArray getLfoShapeNames()  { return { "Sine", "Triangle", "Square", "Saw", "Sample & Hold", "Smooth Random" }; }
    static juce::StringArray getLfoDivisionNames();
    static double lfoDivisionBeats (int index) noexcept;
    static juce::StringArray getLfoDestNames();

    //==============================================================================
    SimpleTapeEchoAudioProcessor();
    ~SimpleTapeEchoAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                            { return true; }

    const juce::String getName() const override                { return JucePlugin_Name; }
    bool acceptsMidi() const override                          { return false; }
    bool producesMidi() const override                         { return false; }
    bool isMidiEffect() const override                         { return false; }
    double getTailLengthSeconds() const override               { return TapeEchoEngine::maxTapeSeconds; }

    int getNumPrograms() override;
    int getCurrentProgram() override                           { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==============================================================================
    /** The engine settings for the current parameter values and tempo. */
    TapeEchoEngine::Settings readSettings (double bpm) const;

    TapeEchoEngine& getEngine() noexcept                      { return engine; }
    double getLastBpm() const noexcept                        { return lastBpm.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    float value (const char* id) const;

    TapeEchoEngine engine;
    juce::AudioBuffer<float> monoScratch;
    std::atomic<double> lastBpm { 120.0 };
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleTapeEchoAudioProcessor)
};
