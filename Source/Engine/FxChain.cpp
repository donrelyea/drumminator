#include "Engine/FxChain.h"

#include <cmath>

namespace drumminator {

float dbToGain (float db)
{
    return std::pow (10.f, db / 20.f);
}

float gainToDb (float gain)
{
    return 20.f * std::log10 (juce::jmax (1.0e-6f, gain));
}

void FxChain::prepare (double sr, int blockSize)
{
    sampleRate = sr > 0.0 ? sr : 44100.0;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, blockSize), 1 };
    const float freqs[10] = { 31.f, 63.f, 125.f, 250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f, 16000.f };
    for (int i = 0; i < 10; ++i)
    {
        eqL[i].prepare (spec);
        eqR[i].prepare (spec);
        eqL[i].coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sampleRate, freqs[i], 1.1f, 1.0f);
        eqR[i].coefficients = eqL[i].coefficients;
    }
    roomBuf.setSize (2, juce::jmax (64, (int) (sampleRate * 0.09)));
    roomBuf.clear();
    roomPos = 0;
}

void FxChain::process (juce::AudioBuffer<float>& buffer, const FxParams& params)
{
    const int n = buffer.getNumSamples();
    const int chans = buffer.getNumChannels();
    auto* l = buffer.getWritePointer (0);
    auto* r = chans > 1 ? buffer.getWritePointer (1) : l;

    if (! params.masterBypass)
    {
        if (params.driveOn)
        {
            const float amt = 1.f + params.drive * 4.f;
            for (int i = 0; i < n; ++i)
            {
                l[i] = std::tanh (l[i] * amt) / std::tanh (amt);
                r[i] = std::tanh (r[i] * amt) / std::tanh (amt);
            }
        }

        if (params.distOn)
        {
            const float clip = juce::jmap (params.dist, 1.0f, 0.25f);
            for (int i = 0; i < n; ++i)
            {
                const float dl = juce::jlimit (-clip, clip, l[i] * (1.f + params.dist * 3.f));
                const float dr = juce::jlimit (-clip, clip, r[i] * (1.f + params.dist * 3.f));
                l[i] = l[i] * (1.f - params.distMix) + dl * params.distMix;
                r[i] = r[i] * (1.f - params.distMix) + dr * params.distMix;
            }
        }

        if (params.punchOn)
        {
            const float thresh = 0.35f;
            const float ratio = 1.f + params.punch * 5.f;
            for (int i = 0; i < n; ++i)
            {
                const float peak = juce::jmax (std::abs (l[i]), std::abs (r[i]));
                env = peak > env ? peak : env * 0.995f;
                float g = 1.f;
                if (env > thresh)
                    g = (thresh + (env - thresh) / ratio) / juce::jmax (1.0e-5f, env);
                l[i] *= g * (1.f + params.punch * 0.25f);
                r[i] *= g * (1.f + params.punch * 0.25f);
            }
        }

        if (params.roomOn && roomBuf.getNumSamples() > 8)
        {
            const int delay = roomBuf.getNumSamples();
            for (int i = 0; i < n; ++i)
            {
                const float wetL = roomBuf.getSample (0, roomPos);
                const float wetR = roomBuf.getSample (1, roomPos);
                roomBuf.setSample (0, roomPos, l[i] + wetR * 0.28f);
                roomBuf.setSample (1, roomPos, r[i] + wetL * 0.28f);
                l[i] += wetL * params.room * 0.45f;
                r[i] += wetR * params.room * 0.45f;
                roomPos = (roomPos + 1) % delay;
            }
        }

        if (params.eqOn)
        {
            const float freqs[10] = { 31.f, 63.f, 125.f, 250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f, 16000.f };
            for (int b = 0; b < 10; ++b)
            {
                const float gain = dbToGain (params.eq[static_cast<size_t> (b)] * 12.f);
                eqL[b].coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sampleRate, freqs[b], 1.1f, gain);
                eqR[b].coefficients = eqL[b].coefficients;
                float peak = 0.f;
                for (int i = 0; i < n; ++i)
                {
                    l[i] = eqL[b].processSample (l[i]);
                    r[i] = eqR[b].processSample (r[i]);
                    peak = juce::jmax (peak, std::abs (l[i]), std::abs (r[i]));
                }
                bandPeaks[static_cast<size_t> (b)] = peak;
            }
        }
    }

    // Brickwall limiter always runs, even when Master FX are bypassed.
    const float ceiling = dbToGain (juce::jlimit (-12.f, 0.f, params.limiterCeilingDb));
    float maxOver = 1.f;
    outPeak = 0.f;
    for (int i = 0; i < n; ++i)
    {
        float peak = juce::jmax (std::abs (l[i]), std::abs (r[i]));
        float g = 1.f;
        if (peak > ceiling)
        {
            g = ceiling / peak;
            maxOver = juce::jmax (maxOver, peak / juce::jmax (1.0e-6f, ceiling));
        }
        l[i] = juce::jlimit (-ceiling, ceiling, l[i] * g);
        if (chans > 1)
            r[i] = juce::jlimit (-ceiling, ceiling, r[i] * g);
        outPeak = juce::jmax (outPeak, std::abs (l[i]), std::abs (r[i]));
        if (! std::isfinite (l[i]) || ! std::isfinite (r[i]))
        {
            l[i] = 0.f;
            r[i] = 0.f;
        }
    }
    grDb = maxOver > 1.001f ? gainToDb (maxOver) : 0.f;
}

} // namespace drumminator
