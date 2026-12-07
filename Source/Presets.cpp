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

#include "Presets.h"

#include <initializer_list>
#include <utility>

namespace
{
    struct Preset
    {
        const char* name;
        std::initializer_list<std::pair<const char*, double>> values;
    };

    // Modes are 0-based here: 0 = head 1, 4 = head 1 + spring, 8 = heads 2+3 + spring,
    // 11 = spring only. Divisions: 5 = 1/16, 8 = 1/8, 10 = 1/8D, 11 = 1/4.
    const Preset presets[] = {
        { "Init", {} },
        { "Dub Echo", { { "mode", 8 }, { "sync", 1 }, { "division", 5 }, { "intensity", 72 }, { "bass", -4 },
                        { "treble", -2 }, { "wow", 30 }, { "flutter", 25 }, { "drive", 3 }, { "echo", 70 },
                        { "reverb", 30 } } },
        { "Slapback", { { "mode", 0 }, { "sync", 0 }, { "rate", 95 }, { "intensity", 0 }, { "echo", 55 },
                        { "wow", 15 }, { "flutter", 15 } } },
        { "Techno Throw", { { "mode", 4 }, { "sync", 1 }, { "division", 10 }, { "intensity", 60 },
                            { "low_cut", 250 }, { "high_cut", 6000 }, { "stereo_mode", 2 }, { "reverb", 20 },
                            { "echo", 65 } } },
        { "Space Wash", { { "mode", 10 }, { "sync", 0 }, { "rate", 300 }, { "intensity", 65 }, { "reverb", 60 },
                          { "reverb_decay", 80 }, { "chorus_depth", 30 }, { "spread", 40 }, { "wow", 35 } } },
        { "Runaway", { { "mode", 3 }, { "sync", 0 }, { "rate", 180 }, { "intensity", 108 }, { "drive", 6 },
                       { "inertia", 70 }, { "echo", 55 } } },
        { "Wide Tape", { { "mode", 7 }, { "sync", 1 }, { "division", 8 }, { "intensity", 45 }, { "spread", 60 },
                         { "width", 150 } } },
        { "Warped Cassette", { { "mode", 4 }, { "wow", 90 }, { "flutter", 60 }, { "hiss", 50 }, { "treble", -6 },
                               { "chorus_depth", 40 }, { "intensity", 50 } } },
        { "Spring Only", { { "mode", 11 }, { "reverb", 70 }, { "reverb_decay", 60 }, { "echo", 0 } } },
        { "Ping-Pong 1/8", { { "mode", 0 }, { "sync", 1 }, { "division", 8 }, { "intensity", 55 },
                             { "stereo_mode", 2 } } },
        { "Siren Sweep", { { "mode", 8 }, { "intensity", 75 }, { "inertia", 60 }, { "lfo_dest", 1 },
                           { "lfo_shape", 1 }, { "lfo_rate", 0.25f }, { "lfo_amount", 40 } } },
        { "Stereo Drift", { { "mode", 4 }, { "lfo_dest", 8 }, { "lfo_shape", 0 }, { "lfo_rate", 0.3f },
                            { "lfo_amount", 70 } } },
    };
}

int Presets::count()
{
    return (int) (sizeof (presets) / sizeof (presets[0]));
}

juce::String Presets::name (int index)
{
    return presets[juce::jlimit (0, count() - 1, index)].name;
}

void Presets::apply (int index, juce::AudioProcessorValueTreeState& apvts)
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    for (const auto& [id, v] : presets[juce::jlimit (0, count() - 1, index)].values)
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 ((float) v));
}
