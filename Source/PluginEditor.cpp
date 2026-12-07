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

#include "PluginEditor.h"
#include "Presets.h"

namespace
{
    // Functions, not namespace-scope colour objects (see CLAUDE.md).
    juce::Colour background() { return juce::Colour (0xff181d1a); }
    juce::Colour panel()      { return juce::Colour (0xff242c28); }
    juce::Colour accent()     { return juce::Colour (0xff7fd18b); }
    juce::Colour textDim()    { return juce::Colour (0xff9aa8a0); }
    juce::Colour killColour() { return juce::Colour (0xffe8834a); }

    constexpr int knobWidth = 76;
    constexpr int knobHeight = 92;
    constexpr int headerHeight = 24;
}

//==============================================================================
SimpleTapeEchoAudioProcessorEditor::SimpleTapeEchoAudioProcessorEditor (SimpleTapeEchoAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), tapeView (p)
{
    addAndMakeVisible (tapeView);

    for (int i = 0; i < Presets::count(); ++i)
        presetBox.addItem (Presets::name (i), i + 1);
    presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.setTooltip ("Factory presets. Choosing one sets every control.");
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0)
            processor.setCurrentProgram (presetBox.getSelectedId() - 1);
    };
    addAndMakeVisible (presetBox);

    killButton.setClickingTogglesState (true);
    killButton.setColour (juce::TextButton::buttonOnColourId, killColour());
    killButton.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    killButton.setTooltip ("Cuts the tape motor. The tape slows to a stop, so the echoes pitch down and "
                           "die away; switch it back on and the motor spins up again (the backlog "
                           "plays back fast). Automate it for drops.");
    killAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "motor_kill", killButton);
    addAndMakeVisible (killButton);

    // ---------------------------------------------------------------- tape
    addCombo (modeCombo, "mode", "Mode", SimpleTapeEchoAudioProcessor::getModeNames(),
              "Which playback heads you hear, with or without the spring. Head 2 repeats twice as late "
              "as head 1, head 3 three times as late; combining heads gives rhythmic patterns.");
    addToggle (syncToggle, "sync", "Sync", "Locks head 1 to a note length at the host tempo. Heads 2 and "
                                           "3 follow at 2x and 3x (1/16 gives 1/16, 1/8 and 3/16).");
    rate = &addKnob ("rate", "Repeat Rate", "Head 1's delay (the tape speed). Turning it while echoes "
                                            "ring bends their pitch, like the real motor.");
    addCombo (divisionCombo, "division", "Head 1", SimpleTapeEchoAudioProcessor::getDivisionNames(),
              "Head 1's delay as a note length. Heads 2 and 3 are 2x and 3x this.");
    intensity = &addKnob ("intensity", "Intensity", "Feedback: how many repeats. Past about 100% the echo "
                                                    "builds into self-oscillation, held back by tape saturation.");
    inertia = &addKnob ("inertia", "Inertia", "How slowly the motor follows a new Repeat Rate. High values "
                                              "give long pitch sweeps when you change the rate.");

    // ---------------------------------------------------------------- character
    drive = &addKnob ("drive", "Drive", "Input level into the tape. Push it for saturation and compression "
                                        "of the echoes; the dry signal is untouched.");
    wow = &addKnob ("wow", "Wow", "Slow drift of the tape speed: gentle seasick pitch movement.");
    flutter = &addKnob ("flutter", "Flutter", "Fast wobble of the tape speed from the capstan.");
    hiss = &addKnob ("hiss", "Hiss", "Tape noise, recorded with the echoes so it builds up with feedback.");

    // ---------------------------------------------------------------- tone
    bass = &addKnob ("bass", "Bass", "Low shelf on the echoes, inside the feedback loop.");
    treble = &addKnob ("treble", "Treble", "High shelf on the echoes, inside the feedback loop. Darker "
                                           "repeats get darker with every pass.");
    lowCut = &addKnob ("low_cut", "Low Cut", "Filters the low end out of what goes into the unit, so the "
                                             "echoes don't muddy the kick and bass.");
    highCut = &addKnob ("high_cut", "High Cut", "Filters the top out of what goes into the unit.");

    // ---------------------------------------------------------------- spring + chorus
    decay = &addKnob ("reverb_decay", "Decay", "How long the spring tank rings.");
    chorusDepth = &addKnob ("chorus_depth", "Chorus", "Stereo bucket-brigade style chorus on the echoes. 0% is off.");
    chorusRate = &addKnob ("chorus_rate", "Rate", "Speed of the chorus sweep.");

    // ---------------------------------------------------------------- stereo
    addCombo (stereoCombo, "stereo_mode", "Stereo", SimpleTapeEchoAudioProcessor::getStereoNames(),
              "Mono: one tape. Stereo: a tape per side. Ping-Pong: the repeats bounce left and right. "
              "Mid/Side: separate tapes for the centre and the sides.");
    spread = &addKnob ("spread", "Spread", "Runs the second tape slower (Stereo and Mid/Side), so the right "
                                           "or side echoes land later: wide, independent tape loops.");
    width = &addKnob ("width", "Width", "Stereo width of the echoes and spring. 0% mono, 200% extra wide.");

    // ---------------------------------------------------------------- LFO
    addCombo (lfoShapeCombo, "lfo_shape", "Shape", SimpleTapeEchoAudioProcessor::getLfoShapeNames(),
              "LFO waveform.");
    addCombo (lfoDestCombo, "lfo_dest", "Target", SimpleTapeEchoAudioProcessor::getLfoDestNames(),
              "What the LFO moves. Repeat Rate gives pitch-bending tape sweeps.");
    addToggle (lfoSyncToggle, "lfo_sync", "Sync", "Locks the LFO to the host tempo.");
    lfoRate = &addKnob ("lfo_rate", "Rate", "LFO speed.");
    addCombo (lfoDivisionCombo, "lfo_division", "Length", SimpleTapeEchoAudioProcessor::getLfoDivisionNames(),
              "One LFO cycle as a note length.");
    lfoAmount = &addKnob ("lfo_amount", "Amount", "How far the LFO moves its target. Negative inverts it.");

    // ---------------------------------------------------------------- mix
    dry = &addKnob ("dry", "Dry", "Level of the original signal. Use 0% on a send/return track.");
    echo = &addKnob ("echo", "Echo", "Level of the echoes.");
    reverb = &addKnob ("reverb", "Spring", "Level of the spring reverb (in modes 5-12).");
    output = &addKnob ("output", "Output", "Output level.");

    setSize (1040, 590);
    timerCallback();
    startTimerHz (30);
}

SimpleTapeEchoAudioProcessorEditor::Knob& SimpleTapeEchoAudioProcessorEditor::addKnob (
    const juce::String& paramId, const juce::String& caption, const juce::String& tooltip)
{
    auto knob = std::make_unique<Knob>();

    knob->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    knob->slider.setColour (juce::Slider::rotarySliderFillColourId, accent());
    knob->slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff3c4842));
    knob->slider.setColour (juce::Slider::thumbColourId, accent().brighter (0.4f));
    knob->slider.setTooltip (tooltip);
    addAndMakeVisible (knob->slider);

    knob->caption.setText (caption, juce::dontSendNotification);
    knob->caption.setJustificationType (juce::Justification::centred);
    knob->caption.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (knob->caption);

    knob->attachment = std::make_unique<SliderAttachment> (processor.apvts, paramId, knob->slider);

    if (auto* param = processor.apvts.getParameter (paramId))
        knob->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    knobs.push_back (std::move (knob));
    return *knobs.back();
}

void SimpleTapeEchoAudioProcessorEditor::addCombo (Combo& combo, const juce::String& paramId,
                                                   const juce::String& caption,
                                                   const juce::StringArray& items, const juce::String& tooltip)
{
    combo.box.addItemList (items, 1);
    combo.box.setTooltip (tooltip);
    addAndMakeVisible (combo.box);

    combo.caption.setText (caption, juce::dontSendNotification);
    combo.caption.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (combo.caption);

    combo.attachment = std::make_unique<ComboAttachment> (processor.apvts, paramId, combo.box);
}

void SimpleTapeEchoAudioProcessorEditor::addToggle (Toggle& toggle, const juce::String& paramId,
                                                    const juce::String& text, const juce::String& tooltip)
{
    toggle.button.setButtonText (text);
    toggle.button.setTooltip (tooltip);
    addAndMakeVisible (toggle.button);
    toggle.attachment = std::make_unique<ButtonAttachment> (processor.apvts, paramId, toggle.button);
}

void SimpleTapeEchoAudioProcessorEditor::placeKnob (Knob& knob, juce::Rectangle<int> area)
{
    knob.caption.setBounds (area.removeFromTop (16));
    knob.slider.setBounds (area);
}

void SimpleTapeEchoAudioProcessorEditor::placeCombo (Combo& combo, juce::Rectangle<int> area)
{
    combo.caption.setBounds (area.removeFromTop (18));
    combo.box.setBounds (area.removeFromTop (24));
}

//==============================================================================
void SimpleTapeEchoAudioProcessorEditor::timerCallback()
{
    tapeView.update();

    // Rate knob or note length, depending on Sync; same for the LFO.
    const bool sync = processor.apvts.getRawParameterValue ("sync")->load() > 0.5f;
    rate->slider.setVisible (! sync);
    rate->caption.setVisible (! sync);
    divisionCombo.box.setVisible (sync);
    divisionCombo.caption.setVisible (sync);

    const bool lfoSync = processor.apvts.getRawParameterValue ("lfo_sync")->load() > 0.5f;
    lfoRate->slider.setVisible (! lfoSync);
    lfoRate->caption.setVisible (! lfoSync);
    lfoDivisionCombo.box.setVisible (lfoSync);
    lfoDivisionCombo.caption.setVisible (lfoSync);

    if (presetBox.getSelectedId() != processor.getCurrentProgram() + 1)
        presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
}

void SimpleTapeEchoAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background());

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.drawText ("Simple Tape Echo", 16, 10, 220, 26, juce::Justification::centredLeft);

    auto drawPanel = [&g] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (panel());
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (accent());
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (title, r.removeFromTop (headerHeight).reduced (10, 0), juce::Justification::centredLeft);
    };

    drawPanel (tapePanel, "TAPE");
    drawPanel (characterPanel, "CHARACTER");
    drawPanel (tonePanel, "TONE");
    drawPanel (springPanel, "SPRING & CHORUS");
    drawPanel (stereoPanel, "STEREO");
    drawPanel (lfoPanel, "LFO");
    drawPanel (mixPanel, "MIX");
}

void SimpleTapeEchoAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    constexpr int gap = 10;

    auto header = area.removeFromTop (30);
    header.removeFromLeft (230);
    presetBox.setBounds (header.removeFromLeft (220).reduced (0, 3));
    killButton.setBounds (header.removeFromRight (130).reduced (0, 2));
    area.removeFromTop (8);

    // ---------------------------------------------------------------- top: tape + controls
    auto top = area.removeFromTop (230);
    tapeView.setBounds (top.removeFromLeft (560));
    top.removeFromLeft (gap);
    tapePanel = top;
    {
        auto inner = tapePanel.reduced (10, 0);
        inner.removeFromTop (headerHeight);

        auto modeRow = inner.removeFromTop (46);
        placeCombo (modeCombo, modeRow.removeFromLeft (250));
        modeRow.removeFromLeft (14);
        syncToggle.button.setBounds (modeRow.withTrimmedTop (18).withHeight (24));

        inner.removeFromTop (10);
        auto knobRow = inner.removeFromTop (knobHeight);
        auto rateCell = knobRow.removeFromLeft (knobWidth + 30);
        placeKnob (*rate, rateCell.withSizeKeepingCentre (knobWidth, knobHeight));
        placeCombo (divisionCombo, rateCell.withSizeKeepingCentre (knobWidth + 20, 46));
        placeKnob (*intensity, knobRow.removeFromLeft (knobWidth + 20).withSizeKeepingCentre (knobWidth, knobHeight));
        placeKnob (*inertia, knobRow.removeFromLeft (knobWidth + 20).withSizeKeepingCentre (knobWidth, knobHeight));
    }

    // ---------------------------------------------------------------- rows of panels
    const auto panelHeight = headerHeight + knobHeight + 12;
    auto placeRow = [] (juce::Rectangle<int> inner, std::initializer_list<Knob*> row)
    {
        for (auto* k : row)
            placeKnob (*k, inner.removeFromLeft (knobWidth).withHeight (knobHeight));
    };

    area.removeFromTop (gap);
    auto rowB = area.removeFromTop (panelHeight);
    characterPanel = rowB.removeFromLeft (4 * knobWidth + 20);
    rowB.removeFromLeft (gap);
    tonePanel = rowB.removeFromLeft (4 * knobWidth + 20);
    rowB.removeFromLeft (gap);
    springPanel = rowB;

    placeRow (characterPanel.reduced (10, 0).withTrimmedTop (headerHeight), { drive, wow, flutter, hiss });
    placeRow (tonePanel.reduced (10, 0).withTrimmedTop (headerHeight), { bass, treble, lowCut, highCut });
    placeRow (springPanel.reduced (10, 0).withTrimmedTop (headerHeight), { decay, chorusDepth, chorusRate });

    area.removeFromTop (gap);
    auto rowC = area.removeFromTop (panelHeight);
    stereoPanel = rowC.removeFromLeft (110 + 2 * knobWidth + 30);
    rowC.removeFromLeft (gap);
    mixPanel = rowC.removeFromRight (4 * knobWidth + 20);
    rowC.removeFromRight (gap);
    lfoPanel = rowC;

    {
        auto inner = stereoPanel.reduced (10, 0).withTrimmedTop (headerHeight);
        placeCombo (stereoCombo, inner.removeFromLeft (110).withTrimmedTop (16).reduced (0, 0));
        inner.removeFromLeft (10);
        placeRow (inner, { spread, width });
    }

    {
        auto inner = lfoPanel.reduced (10, 0).withTrimmedTop (headerHeight);
        auto combos = inner.removeFromLeft (130);
        placeCombo (lfoShapeCombo, combos.removeFromTop (46));
        placeCombo (lfoDestCombo, combos.removeFromTop (46));
        inner.removeFromLeft (10);

        auto syncCell = inner.removeFromLeft (64);
        lfoSyncToggle.button.setBounds (syncCell.withTrimmedTop (34).withHeight (24));

        auto rateCell = inner.removeFromLeft (knobWidth + 20);
        placeKnob (*lfoRate, rateCell.withSizeKeepingCentre (knobWidth, knobHeight));
        placeCombo (lfoDivisionCombo, rateCell.withSizeKeepingCentre (knobWidth + 16, 46));
        placeKnob (*lfoAmount, inner.removeFromLeft (knobWidth).withHeight (knobHeight));
    }

    placeRow (mixPanel.reduced (10, 0).withTrimmedTop (headerHeight), { dry, echo, reverb, output });
}
