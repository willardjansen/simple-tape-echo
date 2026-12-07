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

#include <cmath>
#include <cstdint>

/** Small allocation-free building blocks shared by the engine, the spring and the chorus. */
namespace dsp
{
    constexpr double twoPi = 6.283185307179586;

    inline float dbToGain (float db) noexcept   { return std::pow (10.0f, db / 20.0f); }

    /** One-pole smoother towards a target, with a time constant in seconds. */
    struct Smoother
    {
        float value = 0.0f, coeff = 0.0f;

        void setTime (double seconds, double sampleRate) noexcept
        {
            coeff = seconds <= 0.0 ? 1.0f : (float) (1.0 - std::exp (-1.0 / (seconds * sampleRate)));
        }

        float next (float target) noexcept   { value += (target - value) * coeff; return value; }
        void snap (float v) noexcept         { value = v; }
    };

    /** RBJ biquad, transposed direct form II. */
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1 = 0, z2 = 0;

        float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void reset() noexcept   { z1 = z2 = 0.0f; }

        void set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
        {
            b0 = (float) (nb0 / na0); b1 = (float) (nb1 / na0); b2 = (float) (nb2 / na0);
            a1 = (float) (na1 / na0); a2 = (float) (na2 / na0);
        }

        void setLowPass (double sr, double f, double q = 0.7071) noexcept
        {
            const double w = twoPi * clampFreq (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q);
            set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
        }

        void setHighPass (double sr, double f, double q = 0.7071) noexcept
        {
            const double w = twoPi * clampFreq (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q);
            set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a);
        }

        void setLowShelf (double sr, double f, double db) noexcept
        {
            const double A = std::pow (10.0, db / 40.0), w = twoPi * clampFreq (f, sr) / sr;
            const double c = std::cos (w), s = std::sin (w), a = s / 2.0 * std::sqrt (2.0), k = 2.0 * std::sqrt (A) * a;
            set (A * ((A + 1) - (A - 1) * c + k), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - k),
                 (A + 1) + (A - 1) * c + k, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - k);
        }

        void setHighShelf (double sr, double f, double db) noexcept
        {
            const double A = std::pow (10.0, db / 40.0), w = twoPi * clampFreq (f, sr) / sr;
            const double c = std::cos (w), s = std::sin (w), a = s / 2.0 * std::sqrt (2.0), k = 2.0 * std::sqrt (A) * a;
            set (A * ((A + 1) + (A - 1) * c + k), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - k),
                 (A + 1) - (A - 1) * c + k, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - k);
        }

        void setPeak (double sr, double f, double q, double db) noexcept
        {
            const double A = std::pow (10.0, db / 40.0), w = twoPi * clampFreq (f, sr) / sr;
            const double c = std::cos (w), a = std::sin (w) / (2.0 * q);
            set (1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
        }

        static double clampFreq (double f, double sr) noexcept
        {
            return f < 10.0 ? 10.0 : (f > sr * 0.45 ? sr * 0.45 : f);
        }
    };

    /** DC blocker. */
    struct DcBlock
    {
        float x1 = 0, y1 = 0, r = 0.995f;

        void prepare (double sr) noexcept   { r = (float) std::exp (-twoPi * 10.0 / sr); }
        float process (float x) noexcept    { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
        void reset() noexcept               { x1 = y1 = 0.0f; }
    };

    /** Deterministic white noise in [-1, 1] (xorshift), so tests and block sizes agree. */
    struct Noise
    {
        uint32_t state = 0x9e3779b9u;

        explicit Noise (uint32_t seed = 0x9e3779b9u) noexcept : state (seed ? seed : 1u) {}

        float next() noexcept
        {
            state ^= state << 13; state ^= state >> 17; state ^= state << 5;
            return (float) ((double) state / 2147483647.5 - 1.0);
        }
    };

    /** The record amplifier and tape: soft saturation with a touch of asymmetry. */
    inline float tapeSaturate (float x) noexcept
    {
        constexpr float bias = 0.08f;
        constexpr float offset = 0.0798298f;   // tanh (bias), so silence stays silent
        return std::tanh (x + bias) - offset;
    }

    /** 4-point Hermite interpolation between y1 and y2. */
    inline float hermite (float y0, float y1, float y2, float y3, float t) noexcept
    {
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
}
