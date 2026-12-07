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

#include <array>
#include <vector>

/** One channel of a two-spring tank.

    Each spring is a delay loop with a cascade of stretched allpass filters inside it
    (H(z) = (a + z^-K) / (1 + a z^-K)). The cascade smears each pass into the
    descending "chirp" a spring makes, and because it sits inside the loop every
    reflection chirps again: the drippy, boingy tail. Band-limited on the way in and in
    the loop, like the transducers of a real tank. */
class SpringReverb
{
public:
    /** `variant` (0 or 1) picks slightly different spring lengths, for the two channels. */
    void prepare (double sampleRate, int variant);
    void reset() noexcept;

    /** decay in 0..1. */
    float process (float input, float decay) noexcept;

private:
    struct StretchedAllpass
    {
        static constexpr int maxK = 16;
        float a = 0.6f;
        int k = 2;
        std::array<float, maxK> x {}, y {};
        int index = 0;

        float process (float in) noexcept
        {
            const int back = (index - k + maxK) % maxK;
            const float out = a * in + x[(size_t) back] - a * y[(size_t) back];
            x[(size_t) index] = in;
            y[(size_t) index] = out;
            index = (index + 1) % maxK;
            return out;
        }

        void reset() noexcept   { x.fill (0.0f); y.fill (0.0f); index = 0; }
    };

    struct Spring
    {
        static constexpr int numAllpasses = 18;
        std::array<StretchedAllpass, numAllpasses> chirp;
        std::vector<float> loop;
        int length = 1, write = 0;
        dsp::Biquad damping;
        float gainScale = 1.0f;
    };

    std::array<Spring, 2> springs;
    dsp::Biquad inLow, inHigh, outHigh;
};
