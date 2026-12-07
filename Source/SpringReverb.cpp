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

#include "SpringReverb.h"

#include <algorithm>
#include <cmath>

void SpringReverb::prepare (double sampleRate, int variant)
{
    // Spring transit times, a little different per channel so the tank is stereo.
    const double lengthsMs[2][2] = { { 33.7, 47.3 }, { 37.1, 51.9 } };
    const double scale = sampleRate / 48000.0;

    for (size_t s = 0; s < springs.size(); ++s)
    {
        auto& spring = springs[s];
        spring.length = std::max (1, (int) std::lround (lengthsMs[variant & 1][s] * 0.001 * sampleRate));
        spring.loop.assign ((size_t) spring.length, 0.0f);
        spring.damping.setLowPass (sampleRate, s == 0 ? 4200.0 : 3600.0, 0.6);
        spring.gainScale = s == 0 ? 1.0f : 0.85f;

        // Larger K = longer, lower chirp. Scaled with the sample rate so it sounds the same.
        const int k = std::clamp ((int) std::lround ((s == 0 ? 2.0 : 3.0) * scale), 1, StretchedAllpass::maxK - 1);

        for (auto& ap : spring.chirp)
        {
            ap.k = k;
            ap.a = s == 0 ? 0.62f : 0.58f;
        }
    }

    inLow.setLowPass (sampleRate, 5500.0);
    inHigh.setHighPass (sampleRate, 180.0);
    outHigh.setHighPass (sampleRate, 120.0);
    reset();
}

void SpringReverb::reset() noexcept
{
    for (auto& spring : springs)
    {
        std::fill (spring.loop.begin(), spring.loop.end(), 0.0f);
        spring.write = 0;
        spring.damping.reset();

        for (auto& ap : spring.chirp)
            ap.reset();
    }

    inLow.reset();
    inHigh.reset();
    outHigh.reset();
}

float SpringReverb::process (float input, float decay) noexcept
{
    const float x = inHigh.process (inLow.process (input));
    const float feedback = 0.5f + 0.42f * std::clamp (decay, 0.0f, 1.0f);

    float out = 0.0f;

    for (auto& spring : springs)
    {
        const float returned = spring.damping.process (spring.loop[(size_t) spring.write]);
        float u = x * spring.gainScale + feedback * returned;

        for (auto& ap : spring.chirp)
            u = ap.process (u);

        // Soft limit inside the loop: a kicked spring tank crashes, it doesn't explode.
        u = std::tanh (u);

        spring.loop[(size_t) spring.write] = u;
        spring.write = (spring.write + 1) % spring.length;
        out += returned;
    }

    return outHigh.process (out * 0.7f);
}
