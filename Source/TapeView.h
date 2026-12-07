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

#include <juce_gui_basics/juce_gui_basics.h>

/** The tape loop: tape moving at the motor's speed past the erase, record and three
    playback heads (lit when the mode uses them), the spring tank, the record level and
    the current head delays. Driven by the editor's timer through update(). */
class TapeView final : public juce::Component
{
public:
    explicit TapeView (SimpleTapeEchoAudioProcessor&);

    void update();
    void paint (juce::Graphics&) override;

    static const juce::Colour tapeColour;

private:
    SimpleTapeEchoAudioProcessor& processor;
    float travel = 0.0f;         // dash offset along the loop
    float speed = 1.0f, nominal = 1.0f, level = 0.0f;
    int mode = 4;
    bool killed = false;
    double lastTime = 0.0;
};
