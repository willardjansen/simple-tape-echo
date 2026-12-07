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

#include "TapeView.h"

const juce::Colour TapeView::tapeColour { 0xff6b4a2f };

namespace
{
    // Not namespace-scope copies of other files' statics (see CLAUDE.md): literals only.
    juce::Colour accent()    { return juce::Colour (0xff7fd18b); }
    juce::Colour dim()       { return juce::Colour (0xff4a5550); }
    juce::Colour textDim()   { return juce::Colour (0xff9aa8a0); }
    juce::Colour warning()   { return juce::Colour (0xffe8834a); }

    juce::String formatDelay (double seconds)
    {
        if (! std::isfinite (seconds) || seconds > 60.0)
            return "--";
        return seconds < 1.0 ? juce::String (juce::roundToInt (seconds * 1000.0)) + " ms"
                             : juce::String (seconds, 2) + " s";
    }
}

TapeView::TapeView (SimpleTapeEchoAudioProcessor& p) : processor (p)
{
    setOpaque (false);
}

void TapeView::update()
{
    const auto& engine = processor.getEngine();
    const auto now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const auto dt = lastTime > 0.0 ? juce::jlimit (0.0, 0.2, now - lastTime) : 0.0;
    lastTime = now;

    speed = engine.getSpeed (0);
    nominal = engine.getNominalSpeed (0);
    level = engine.getRecordLevel();
    mode = (int) processor.apvts.getRawParameterValue ("mode")->load();
    killed = processor.apvts.getRawParameterValue ("motor_kill")->load() > 0.5f;

    // The drawn tape moves at the real tape speed (speed 1 = head 1 at 100 ms).
    travel = std::fmod (travel + (float) (dt * 60.0 * speed), 1000.0f);
    repaint();
}

void TapeView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff222a26));
    g.fillRoundedRectangle (area, 6.0f);

    auto inner = area.reduced (14.0f);
    auto info = inner.removeFromBottom (40.0f);
    auto springArea = inner.removeFromRight (90.0f);
    inner.removeFromRight (10.0f);

    // ---------------------------------------------------------------- tape loop
    const auto loop = inner.reduced (6.0f, 10.0f);
    juce::Path path;
    path.addRoundedRectangle (loop, loop.getHeight() * 0.5f);

    g.setColour (tapeColour.darker (0.5f));
    g.strokePath (path, juce::PathStrokeType (9.0f));

    // Moving marks on the tape, so its speed (and a stopping motor) can be seen.
    {
        const float length = path.getLength();
        const float spacing = 18.0f;
        const float offset = std::fmod (travel, spacing);
        g.setColour (tapeColour.brighter (0.35f));

        for (float d = offset; d < length; d += spacing)
        {
            const auto p = path.getPointAlongPath (d);
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (p));
        }
    }

    // ---------------------------------------------------------------- heads
    const auto& m = TapeEchoEngine::mode (mode);
    const float headY = loop.getBottom();
    const float left = loop.getX() + loop.getHeight() * 0.5f;
    const float span = loop.getWidth() - loop.getHeight();

    struct Head { const char* label; float x; bool lit; juce::Colour colour; };
    const Head heads[] = {
        { "E", left + span * 0.02f, true, dim() },
        { "R", left + span * 0.18f, true, juce::Colour (0xffd05050).withMultipliedBrightness (0.6f + 0.4f * juce::jlimit (0.0f, 1.0f, level)) },
        { "1", left + span * 0.42f, m.heads[0], accent() },
        { "2", left + span * 0.66f, m.heads[1], accent() },
        { "3", left + span * 0.90f, m.heads[2], accent() },
    };

    for (const auto& h : heads)
    {
        const auto r = juce::Rectangle<float> (26.0f, 22.0f).withCentre ({ h.x, headY });
        g.setColour (juce::Colour (0xff1a1f1c));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (h.lit ? h.colour : dim());
        g.drawRoundedRectangle (r, 4.0f, 1.6f);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (h.label, r, juce::Justification::centred);
    }

    // ---------------------------------------------------------------- spring tank
    {
        auto tank = springArea.reduced (4.0f, 16.0f);
        g.setColour (m.reverb ? accent().withAlpha (0.9f) : dim());
        g.drawRoundedRectangle (tank, 5.0f, 1.4f);

        for (int s = 0; s < 2; ++s)
        {
            juce::Path coil;
            const float y = tank.getY() + tank.getHeight() * (0.35f + 0.3f * (float) s);
            coil.startNewSubPath (tank.getX() + 8.0f, y);
            for (float x = tank.getX() + 8.0f; x < tank.getRight() - 8.0f; x += 2.0f)
                coil.lineTo (x, y + 5.0f * std::sin ((x - tank.getX()) * 0.9f));
            g.strokePath (coil, juce::PathStrokeType (1.2f));
        }

        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("SPRING", tank.withTrimmedTop (tank.getHeight() - 16.0f), juce::Justification::centred);
    }

    // ---------------------------------------------------------------- readout
    const auto& engine = processor.getEngine();
    juce::String delays;
    for (int h = 0; h < TapeLoop::numHeads; ++h)
    {
        if (h > 0) delays << "   ";
        delays << (h + 1) << ": " << formatDelay (engine.getHeadDelaySeconds (0, h));
    }

    g.setFont (juce::FontOptions (13.0f));
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.drawText (delays, info.removeFromTop (20.0f), juce::Justification::centredLeft);

    juce::String speedText;
    if (killed)
        speedText = speed < 0.01f ? "MOTOR OFF" : "Motor stopping...";
    else if (nominal > 0.0f && speed < 0.95f * nominal)
        speedText = "Motor spinning up...";
    else
        speedText = "Tape speed " + juce::String (speed / juce::jmax (0.0001f, nominal), 2) + "x";

    g.setColour (killed ? warning() : textDim());
    g.drawText (speedText, info.removeFromTop (18.0f), juce::Justification::centredLeft);

    // Record level, top left.
    auto meter = juce::Rectangle<float> (area.getX() + 14.0f, area.getY() + 8.0f, 90.0f, 5.0f);
    g.setColour (dim());
    g.fillRoundedRectangle (meter, 2.0f);
    g.setColour (level > 0.9f ? warning() : accent());
    g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, level)), 2.0f);
}
