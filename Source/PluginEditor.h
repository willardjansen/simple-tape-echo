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

#include "PluginProcessor.h"
#include "TapeView.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <vector>

//==============================================================================
class SimpleTapeEchoAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                                 private juce::Timer
{
public:
    explicit SimpleTapeEchoAudioProcessorEditor (SimpleTapeEchoAudioProcessor&);
    ~SimpleTapeEchoAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label caption;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct Combo
    {
        juce::ComboBox box;
        juce::Label caption;
        std::unique_ptr<ComboAttachment> attachment;
    };

    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<ButtonAttachment> attachment;
    };

    Knob& addKnob (const juce::String& paramId, const juce::String& caption, const juce::String& tooltip);
    void addCombo (Combo&, const juce::String& paramId, const juce::String& caption,
                   const juce::StringArray& items, const juce::String& tooltip);
    void addToggle (Toggle&, const juce::String& paramId, const juce::String& text, const juce::String& tooltip);

    static void placeKnob (Knob&, juce::Rectangle<int>);
    static void placeCombo (Combo&, juce::Rectangle<int>);

    void timerCallback() override;

    SimpleTapeEchoAudioProcessor& processor;
    TapeView tapeView;

    juce::ComboBox presetBox;
    juce::TextButton killButton { "MOTOR KILL" };
    std::unique_ptr<ButtonAttachment> killAttachment;

    Combo modeCombo, divisionCombo, stereoCombo, lfoShapeCombo, lfoDestCombo, lfoDivisionCombo;
    Toggle syncToggle, lfoSyncToggle;

    Knob *rate = nullptr, *intensity = nullptr, *inertia = nullptr;
    Knob *drive = nullptr, *wow = nullptr, *flutter = nullptr, *hiss = nullptr;
    Knob *bass = nullptr, *treble = nullptr, *lowCut = nullptr, *highCut = nullptr;
    Knob *decay = nullptr, *chorusDepth = nullptr, *chorusRate = nullptr;
    Knob *spread = nullptr, *width = nullptr;
    Knob *lfoRate = nullptr, *lfoAmount = nullptr;
    Knob *dry = nullptr, *echo = nullptr, *reverb = nullptr, *output = nullptr;

    std::vector<std::unique_ptr<Knob>> knobs;

    juce::Rectangle<int> tapePanel, characterPanel, tonePanel, springPanel, stereoPanel, lfoPanel, mixPanel;

    juce::TooltipWindow tooltips { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleTapeEchoAudioProcessorEditor)
};
