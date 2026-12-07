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

#include "TapeEchoEngine.h"

#include <algorithm>
#include <cmath>
#include <limits>

//==============================================================================
void TapeLoop::prepare (double sampleRate, double maxSeconds, double referenceSeconds)
{
    size = (int) std::ceil (maxSeconds * sampleRate) + 8;
    reference = referenceSeconds * sampleRate;
    audio.assign ((size_t) size, 0.0f);
    position.assign ((size_t) size, 0.0);
    reset();
}

void TapeLoop::reset() noexcept
{
    // As if the tape had been running silently at speed 1 for the whole buffer.
    std::fill (audio.begin(), audio.end(), 0.0f);

    for (int k = 0; k < size; ++k)
        position[(size_t) k] = (double) (k - size);

    written = size;
    tapePosition = -1.0;

    for (int h = 0; h < numHeads; ++h)
        readIndex[(size_t) h] = std::max<int64_t> (2, (int64_t) size - 1 - (int64_t) std::ceil (headDistance (h)));
}

float TapeLoop::readAt (int64_t& index, double target) const noexcept
{
    const int64_t newest = written - 1;
    const int64_t oldest = written - size + 2;

    if (index < oldest)
        index = oldest;

    // Positions only ever grow, so each head's read point only moves forward.
    while (index + 1 <= newest && position[(size_t) ((index + 1) % size)] <= target)
        ++index;

    const double p0 = position[(size_t) (index % size)];

    if (target < p0 || index + 1 > newest)
        return 0.0f;   // further back than the tape holds

    const double p1 = position[(size_t) ((index + 1) % size)];
    const auto t = (float) (p1 > p0 ? (target - p0) / (p1 - p0) : 0.0);

    const auto at = [this] (int64_t k) { return audio[(size_t) (k % size)]; };
    const float y3 = index + 2 <= newest ? at (index + 2) : at (index + 1);

    return dsp::hermite (at (index - 1), at (index), at (index + 1), y3, std::clamp (t, 0.0f, 1.0f));
}

void TapeLoop::read (std::array<float, numHeads>& heads) noexcept
{
    for (int h = 0; h < numHeads; ++h)
        heads[(size_t) h] = readAt (readIndex[(size_t) h], tapePosition - headDistance (h));
}

void TapeLoop::write (float input, float speed) noexcept
{
    tapePosition += std::max (0.0f, speed);
    const auto k = (size_t) (written % size);
    audio[k] = input;
    position[k] = tapePosition;
    ++written;
}

//==============================================================================
const TapeEchoEngine::Mode& TapeEchoEngine::mode (int index) noexcept
{
    static const Mode modes[numModes] = {
        { { true,  false, false }, false },   //  1  head 1
        { { false, true,  false }, false },   //  2  head 2
        { { false, false, true  }, false },   //  3  head 3
        { { false, true,  true  }, false },   //  4  heads 2+3
        { { true,  false, false }, true  },   //  5  head 1 + spring
        { { false, true,  false }, true  },   //  6  head 2 + spring
        { { false, false, true  }, true  },   //  7  head 3 + spring
        { { true,  true,  false }, true  },   //  8  heads 1+2 + spring
        { { false, true,  true  }, true  },   //  9  heads 2+3 + spring
        { { true,  false, true  }, true  },   // 10  heads 1+3 + spring
        { { true,  true,  true  }, true  },   // 11  all heads + spring
        { { false, false, false }, true  },   // 12  spring only
    };
    return modes[std::clamp (index, 0, numModes - 1)];
}

bool TapeEchoEngine::modeHasEcho (int index) noexcept
{
    const auto& m = mode (index);
    return m.heads[0] || m.heads[1] || m.heads[2];
}

double TapeEchoEngine::getHeadDelaySeconds (int tape, int h) const noexcept
{
    const auto speed = (double) getSpeed (tape);
    return speed < 1.0e-4 ? std::numeric_limits<double>::infinity() : referenceSeconds * (h + 1) / speed;
}

//==============================================================================
void TapeEchoEngine::prepare (double newSampleRate, int)
{
    sampleRate = newSampleRate;

    for (size_t c = 0; c < channels.size(); ++c)
    {
        auto& ch = channels[c];
        ch.tape.prepare (sampleRate, maxTapeSeconds, referenceSeconds);
        ch.spring.prepare (sampleRate, (int) c);
        ch.chorusLine.assign ((size_t) std::ceil (0.05 * sampleRate) + 4, 0.0f);
        ch.chorusTone.setLowPass (sampleRate, 7000.0);
        ch.lossHigh.setHighPass (sampleRate, 45.0, 0.6);
        ch.dc.prepare (sampleRate);
        ch.noise = dsp::Noise (c == 0 ? 0x2545f491u : 0x9e3779b1u);
    }

    for (auto* s : { &sIntensity, &sEcho, &sReverb, &sDry, &sWidth, &sOutput, &sChorus, &sReverbGate })
        s->setTime (0.02, sampleRate);

    for (auto* s : { &sDrive, &sWow, &sFlutter, &sHiss, &sDecay })
        s->setTime (0.05, sampleRate);

    for (auto* s : { &sBass, &sTreble, &sLowCut, &sHighCut, &sSpread })
        s->setTime (0.08, sampleRate);

    sLfoOut.setTime (0.002, sampleRate);
    reset();
}

void TapeEchoEngine::reset() noexcept
{
    for (auto& ch : channels)
    {
        ch.tape.reset();
        ch.speed = 1.0f;
        ch.echoOut = 0.0f;

        for (auto* f : { &ch.loss, &ch.lossHigh, &ch.bass, &ch.treble, &ch.lowCut, &ch.highCut, &ch.chorusTone })
            f->reset();

        ch.dc.reset();
        ch.spring.reset();
        std::fill (ch.chorusLine.begin(), ch.chorusLine.end(), 0.0f);
        ch.chorusWrite = 0;
        ch.wowPhase = ch.flutterPhase = ch.flutterPhase2 = 0.0;
    }

    lfoPhase = chorusPhase = 0.0;
    lfoHeld = lfoFrom = lfoTo = 0.0f;
    sampleCounter = 0;
    lastBass = lastTreble = 1e9f;
    lastLowCut = lastHighCut = -1.0f;
    recordPeak = 0.0f;
    snapNext = true;
}

//==============================================================================
float TapeEchoEngine::lfoTick() noexcept
{
    // Called once per sample with the rate already in lfoPhase's increment (see process).
    const auto p = (float) lfoPhase;

    switch (lfoLastShape)
    {
        case sine:         return std::sin ((float) dsp::twoPi * p);
        case triangle:     return 1.0f - 4.0f * std::abs (p - 0.5f);
        case square:       return p < 0.5f ? 1.0f : -1.0f;
        case sawDown:      return 1.0f - 2.0f * p;
        case sampleHold:   return lfoHeld;
        case smoothRandom:
        {
            const float s = p * p * (3.0f - 2.0f * p);
            return lfoFrom + (lfoTo - lfoFrom) * s;
        }
        default:           return 0.0f;
    }
}

float TapeEchoEngine::chorus (Channel& ch, float x, float depth, double phase) noexcept
{
    const int size = (int) ch.chorusLine.size();
    ch.chorusLine[(size_t) ch.chorusWrite] = x;

    // A triangle sweep, like a BBD clocked by a triangle oscillator.
    const auto p = (float) (phase - std::floor (phase));
    const float tri = 1.0f - 2.0f * std::abs (p - 0.5f);   // 0..1
    const double delaySamples = (0.006 + 0.0065 * tri) * sampleRate;

    double readPos = ch.chorusWrite - delaySamples;
    while (readPos < 0.0)
        readPos += size;

    const int i0 = (int) readPos;
    const auto t = (float) (readPos - i0);
    const float a = ch.chorusLine[(size_t) (i0 % size)];
    const float b = ch.chorusLine[(size_t) ((i0 + 1) % size)];
    const float wet = ch.chorusTone.process (a + (b - a) * t);

    ch.chorusWrite = (ch.chorusWrite + 1) % size;
    return x * (1.0f - 0.5f * depth) + wet * 0.5f * depth;
}

void TapeEchoEngine::updateFilters (const Settings&, float bassDb, float trebleDb, float lowCut, float highCut) noexcept
{
    if (std::abs (bassDb - lastBass) > 0.01f || std::abs (trebleDb - lastTreble) > 0.01f)
    {
        for (auto& ch : channels)
        {
            ch.bass.setLowShelf (sampleRate, 150.0, bassDb);
            ch.treble.setHighShelf (sampleRate, 2800.0, trebleDb);
        }
        lastBass = bassDb;
        lastTreble = trebleDb;
    }

    if (std::abs (lowCut - lastLowCut) > 0.05f)
    {
        for (auto& ch : channels)
        {
            if (lowCut <= 20.5f)
                ch.lowCut.set (1, 0, 0, 1, 0, 0);
            else
                ch.lowCut.setHighPass (sampleRate, lowCut);
        }
        lastLowCut = lowCut;
    }

    if (std::abs (highCut - lastHighCut) > 1.0f)
    {
        for (auto& ch : channels)
        {
            if (highCut >= 19900.0f)
                ch.highCut.set (1, 0, 0, 1, 0, 0);
            else
                ch.highCut.setLowPass (sampleRate, highCut);
        }
        lastHighCut = highCut;
    }
}

//==============================================================================
void TapeEchoEngine::process (float* left, float* right, int numSamples, const Settings& s) noexcept
{
    const auto& m = mode (s.mode);
    const bool echoOn = modeHasEcho (s.mode);
    const int activeHeads = (int) m.heads[0] + (int) m.heads[1] + (int) m.heads[2];
    const float headScale = activeHeads <= 1 ? 1.0f : (activeHeads == 2 ? 0.75f : 0.62f);
    const int numTapes = s.stereoMode == mono ? 1 : 2;

    if (snapNext)
    {
        sIntensity.snap (s.intensity); sEcho.snap (s.echoLevel); sReverb.snap (s.reverbLevel);
        sDry.snap (s.dryLevel); sDrive.snap (s.driveDb); sWidth.snap (s.width); sOutput.snap (s.outputDb);
        sChorus.snap (s.chorusDepth); sWow.snap (s.wow); sFlutter.snap (s.flutter); sHiss.snap (s.hiss);
        sBass.snap (s.bassDb); sTreble.snap (s.trebleDb); sLowCut.snap (s.lowCutHz); sHighCut.snap (s.highCutHz);
        sSpread.snap (s.spread); sDecay.snap (s.reverbDecay); sReverbGate.snap (m.reverb ? 1.0f : 0.0f);
        sLfoOut.snap (0.0f);

        const auto nominal = (float) speedForDelay (std::clamp (s.delaySeconds, 0.02, 1.5));
        channels[0].speed = s.motorKill ? 0.0f : nominal;
        channels[1].speed = s.motorKill ? 0.0f : nominal / (1.0f + 0.5f * s.spread);
        snapNext = false;
    }

    // Motor inertia: how quickly the tape follows a new speed.
    const double tau = 0.008 + 1.5 * (double) s.inertia * (double) s.inertia;
    const auto followCoeff = (float) (1.0 - std::exp (-1.0 / (tau * sampleRate)));
    const auto motorCoeff  = (float) (1.0 - std::exp (-1.0 / (std::max (tau, 0.35) * sampleRate)));

    if (s.lfoShape != lfoLastShape)
        lfoLastShape = s.lfoShape;

    const double lfoIncrement = std::max (0.0, (double) s.lfoRateHz) / sampleRate;
    const double chorusIncrement = std::max (0.0, (double) s.chorusRateHz) / sampleRate;

    for (int i = 0; i < numSamples; ++i)
    {
        // ------------------------------------------------------------ LFO
        lfoPhase += lfoIncrement;
        if (lfoPhase >= 1.0)
        {
            lfoPhase -= std::floor (lfoPhase);
            lfoHeld = lfoNoise.next();
            lfoFrom = lfoTo;
            lfoTo = lfoNoise.next();
        }

        const float lfo = sLfoOut.next (s.lfoDest == destOff ? 0.0f : lfoTick() * std::clamp (s.lfoAmount, -1.0f, 1.0f));
        const auto modFor = [&] (int dest) { return s.lfoDest == dest ? lfo : 0.0f; };

        // ------------------------------------------------------------ controls
        const float intensity = std::clamp (sIntensity.next (s.intensity) + 0.6f * modFor (destIntensity), 0.0f, 1.25f);
        const float driveGain = dsp::dbToGain (sDrive.next (s.driveDb) + 12.0f * modFor (destDrive));
        const float echoLevel = std::clamp (sEcho.next (s.echoLevel) * (1.0f + modFor (destEchoLevel)), 0.0f, 1.5f);
        const float reverbLevel = std::clamp (sReverb.next (s.reverbLevel) * (1.0f + modFor (destReverbLevel)), 0.0f, 1.5f);
        const float dry = sDry.next (s.dryLevel);
        const float width = std::clamp (sWidth.next (s.width) + modFor (destWidth), 0.0f, 2.0f);
        const float outGain = dsp::dbToGain (sOutput.next (s.outputDb));
        const float chorusDepth = std::clamp (sChorus.next (s.chorusDepth) + modFor (destChorus), 0.0f, 1.0f);
        const float wow = std::clamp (sWow.next (s.wow) + modFor (destWow), 0.0f, 1.0f);
        const float flutter = sFlutter.next (s.flutter);
        const float hiss = sHiss.next (s.hiss);
        const float spread = sSpread.next (s.spread);
        const float decay = sDecay.next (s.reverbDecay);
        const float reverbGate = sReverbGate.next (m.reverb ? 1.0f : 0.0f);
        const float bassDb = sBass.next (s.bassDb) + 12.0f * modFor (destBass);
        const float trebleDb = sTreble.next (s.trebleDb) + 12.0f * modFor (destTreble);
        const float lowCut = sLowCut.next (s.lowCutHz);
        const float highCut = sHighCut.next (s.highCutHz);

        // Filter coefficients every 16 samples, counted globally so the block size
        // doesn't change the result.
        const bool refresh = (sampleCounter & 15) == 0;
        if (refresh)
            updateFilters (s, bassDb, trebleDb, lowCut, highCut);

        // ------------------------------------------------------------ input
        const float inL = left[i], inR = right[i];
        const float sendL = channels[0].highCut.process (channels[0].lowCut.process (inL)) * driveGain;
        const float sendR = channels[1].highCut.process (channels[1].lowCut.process (inR)) * driveGain;
        const float sendMid = 0.5f * (sendL + sendR);

        float tapeIn[2] = { 0.0f, 0.0f };
        switch (s.stereoMode)
        {
            case mono:     tapeIn[0] = sendMid; break;
            case pingPong: tapeIn[0] = sendMid; break;
            case midSide:  tapeIn[0] = sendMid; tapeIn[1] = 0.5f * (sendL - sendR); break;
            default:       tapeIn[0] = sendL; tapeIn[1] = sendR; break;
        }

        // ------------------------------------------------------------ tape speed
        const double delay = std::clamp (s.delaySeconds * std::pow (2.0, 0.5 * (double) modFor (destRate)), 0.02, 1.5);
        const auto nominal = (float) speedForDelay (delay);

        float echo[2] = { 0.0f, 0.0f };

        for (int c = 0; c < numTapes; ++c)
        {
            auto& ch = channels[(size_t) c];
            const bool slowerTape = c == 1 && (s.stereoMode == stereo || s.stereoMode == midSide);
            const float nominalC = slowerTape ? nominal / (1.0f + 0.5f * spread) : nominal;

            // Wow (slow drift) and flutter (fast capstan wobble), a little different per tape.
            ch.wowPhase += (0.6 + 0.07 * c) / sampleRate;
            ch.flutterPhase += (6.3 + 0.4 * c) / sampleRate;
            ch.flutterPhase2 += 11.1 / sampleRate;
            const auto w = (float) (0.65 * std::sin (dsp::twoPi * ch.wowPhase) + 0.35 * std::sin (dsp::twoPi * ch.wowPhase * 0.617 + c));
            const auto f = (float) (0.7 * std::sin (dsp::twoPi * ch.flutterPhase) + 0.3 * std::sin (dsp::twoPi * ch.flutterPhase2));
            const float wobble = 1.0f + wow * 0.008f * w + flutter * 0.0025f * f;

            const float target = s.motorKill ? 0.0f : nominalC * wobble;
            const bool motorWork = s.motorKill || ch.speed < 0.5f * nominalC;
            ch.speed = std::max (0.0f, ch.speed + (target - ch.speed) * (motorWork ? motorCoeff : followCoeff));

            if (refresh)
                ch.loss.setLowPass (sampleRate, std::min (12000.0, 1800.0 + 5000.0 * std::sqrt ((double) ch.speed)), 0.6);

            std::array<float, TapeLoop::numHeads> heads {};
            ch.tape.read (heads);

            float sum = 0.0f;
            for (int h = 0; h < TapeLoop::numHeads; ++h)
                if (m.heads[h])
                    sum += heads[(size_t) h];

            // A playback head's output falls with tape speed, so a stopping tape fades out.
            const float headGain = std::clamp (ch.speed / (0.3f * nominalC), 0.0f, 1.0f);

            float e = sum * headScale * headGain;
            e = ch.lossHigh.process (ch.loss.process (e));
            e = ch.treble.process (ch.bass.process (e));
            ch.echoOut = echoOn ? ch.dc.process (e) : 0.0f;
            echo[c] = ch.echoOut;
        }

        // ------------------------------------------------------------ record
        for (int c = 0; c < numTapes; ++c)
        {
            auto& ch = channels[(size_t) c];
            const float feedback = s.stereoMode == pingPong ? channels[(size_t) (1 - c)].echoOut : ch.echoOut;
            const float hissNoise = ch.noise.next() * 0.003f * hiss * hiss;
            const float record = dsp::tapeSaturate (tapeIn[c] + intensity * feedback + hissNoise);
            recordPeak = std::max (recordPeak, std::abs (record));
            ch.tape.write (record, ch.speed);
        }

        // ------------------------------------------------------------ back to L/R
        float echoL, echoR;
        switch (s.stereoMode)
        {
            case mono:    echoL = echoR = echo[0]; break;
            case midSide: echoL = echo[0] + echo[1]; echoR = echo[0] - echo[1]; break;
            default:      echoL = echo[0]; echoR = echo[1]; break;
        }

        echoL = chorus (channels[0], echoL, chorusDepth, chorusPhase);
        echoR = chorus (channels[1], echoR, chorusDepth, chorusPhase + 0.25);
        chorusPhase += chorusIncrement;
        if (chorusPhase >= 1.0)
            chorusPhase -= 1.0;

        // The spring hears the input and some of the echoes, as on the hardware.
        const float springInL = m.reverb ? sendL + 0.35f * echoL : 0.0f;
        const float springInR = m.reverb ? sendR + 0.35f * echoR : 0.0f;
        const float revL = channels[0].spring.process (springInL, decay) * reverbGate;
        const float revR = channels[1].spring.process (springInR, decay) * reverbGate;

        // Hotter drive into the tape shouldn't simply make the effect louder.
        const float makeup = driveGain > 1.0f ? 1.0f / std::sqrt (driveGain) : 1.0f;

        float wetL = echoL * echoLevel * makeup + revL * reverbLevel;
        float wetR = echoR * echoLevel * makeup + revR * reverbLevel;

        if (s.lfoDest == destPan)
        {
            wetL *= std::min (1.0f, 1.0f - lfo);
            wetR *= std::min (1.0f, 1.0f + lfo);
        }

        const float mid = 0.5f * (wetL + wetR);
        const float side = 0.5f * (wetL - wetR) * width;

        left[i] = (dry * inL + mid + side) * outGain;
        right[i] = (dry * inR + mid - side) * outGain;

        ++sampleCounter;
    }

    // ---------------------------------------------------------------- meters
    for (int c = 0; c < 2; ++c)
    {
        const bool slowerTape = c == 1 && (s.stereoMode == stereo || s.stereoMode == midSide);
        const auto nominal = (float) speedForDelay (std::clamp (s.delaySeconds, 0.02, 1.5));
        meterSpeed[(size_t) c].store (c < numTapes ? channels[(size_t) c].speed : channels[0].speed);
        meterNominal[(size_t) c].store (slowerTape ? nominal / (1.0f + 0.5f * s.spread) : nominal);
    }

    meterRecord.store (recordPeak);
    recordPeak *= std::pow (0.5f, (float) numSamples / (float) (0.15 * sampleRate));
    meterLfo.store (s.lfoDest == destOff ? 0.0f : lfoTick() * s.lfoAmount);
}
