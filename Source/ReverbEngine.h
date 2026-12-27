#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

// Motor propio: pre-delay -> reflexiones tempranas -> difusion -> FDN de 8 lineas.
namespace veb
{
constexpr int kLines = 8, kModes = 6, kTaps = 8, kStages = 4;

struct Mode
{
    const char* name;
    float lineMs[kLines];   // longitudes de la cola
    float tapMs[kTaps];     // reflexiones tempranas
    float diffusion;        // densidad base
    float earlyGain, lateGain;
};

inline const Mode& getMode (int i)
{
    static const Mode modes[kModes] = {
        { "Room",      { 11.3f, 13.7f, 16.1f, 18.9f, 21.7f, 24.1f, 27.3f, 29.9f },
                       { 3.1f, 5.3f, 8.9f, 11.7f, 14.9f, 19.1f, 23.3f, 29.3f }, 0.62f, 0.90f, 0.85f },
        { "Chamber",   { 19.1f, 22.7f, 26.3f, 30.1f, 33.7f, 37.9f, 41.3f, 45.7f },
                       { 5.9f, 9.7f, 13.1f, 17.9f, 22.3f, 28.1f, 34.7f, 41.9f }, 0.70f, 0.70f, 0.95f },
        { "Hall",      { 36.7f, 41.9f, 47.3f, 53.9f, 59.3f, 67.1f, 73.7f, 82.9f },
                       { 11.9f, 17.3f, 23.9f, 31.1f, 39.7f, 47.3f, 58.1f, 71.3f }, 0.68f, 0.55f, 1.00f },
        { "Cathedral", { 61.3f, 69.7f, 77.9f, 86.3f, 95.9f, 104.3f, 113.9f, 127.1f },
                       { 19.7f, 29.9f, 41.3f, 53.9f, 67.1f, 81.7f, 97.3f, 113.9f }, 0.72f, 0.40f, 1.00f },
        { "Plate",     { 14.9f, 17.9f, 22.1f, 25.7f, 31.3f, 35.9f, 39.7f, 44.3f },
                       { 1.3f, 2.9f, 4.1f, 6.7f, 8.3f, 10.9f, 13.7f, 17.3f }, 0.76f, 0.30f, 1.05f },
        { "Ambience",  { 8.3f, 10.1f, 12.7f, 14.3f, 17.1f, 19.3f, 21.9f, 23.9f },
                       { 2.3f, 4.7f, 7.1f, 9.7f, 13.3f, 17.9f, 21.1f, 26.9f }, 0.66f, 1.10f, 0.60f }
    };
    return modes[juce::jlimit (0, kModes - 1, i)];
}

struct Delay
{
    std::vector<float> buf;
    int mask = 0, pos = 0;

    void prepare (int maxSamples)
    {
        int size = juce::nextPowerOfTwo (maxSamples + 8);
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        pos = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) { buf[(size_t) pos] = x; pos = (pos + 1) & mask; }
    float at (int d) const { return buf[(size_t) ((pos - d) & mask)]; }   // d >= 1
    float read (float d) const                                            // Hermite, d >= 2
    {
        const int i = (int) d;
        const float f = d - (float) i;
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
};

struct Params
{
    int mode = 2;
    float mix = 0.3f, preDelayMs = 20.0f, decay = 2.4f, size = 0.6f, damping = 0.45f,
          diffusion = 0.75f, mod = 0.25f, early = 0.5f, lowCut = 80.0f, highCut = 12000.0f, width = 1.0f;
    bool freeze = false, bypass = false;
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;
        const auto ms = [this] (float v) { return (int) std::ceil (v * 0.001f * (float) sr); };

        for (auto& d : pre)   d.prepare (ms (260.0f));
        for (auto& d : early) d.prepare (ms (200.0f));
        for (auto& d : lines) d.prepare (ms (220.0f));
        for (auto& ch : diff) for (auto& d : ch) d.prepare (ms (20.0f));

        juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, maxBlock), 2 };
        hp.prepare (spec);
        lp.prepare (spec);
        hp.setType (juce::dsp::StateVariableTPTFilterType::highpass);
        lp.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        smoothCoef = 1.0f - std::exp (-1.0f / (0.06f * (float) sr));
        first = true;
        reset();
    }

    void reset()
    {
        for (auto& d : pre)   d.clear();
        for (auto& d : early) d.clear();
        for (auto& d : lines) d.clear();
        for (auto& ch : diff) for (auto& d : ch) d.clear();
        damp.fill (0.0f);
        hp.reset();
        lp.reset();
    }

    void process (float* left, float* right, int numSamples, const Params& p)
    {
        const auto& m = getMode (p.mode);
        const float fs = (float) sr;
        const float msToSmp = 0.001f * fs;
        const float scale = 0.45f + 1.1f * p.size;              // 0.45x .. 1.55x
        const bool frozen = p.freeze;

        Targets t;
        t.pre = juce::jmax (1.0f, p.preDelayMs * msToSmp);
        for (int i = 0; i < kLines; ++i)
        {
            float len = m.lineMs[i] * scale * msToSmp;
            if (frozen) len = std::round (len);                 // sin interpolacion = sin perdidas
            t.len[(size_t) i] = len;
            t.gain[(size_t) i] = frozen ? 1.0f : std::pow (10.0f, -3.0f * len / (juce::jmax (0.1f, p.decay) * fs));
        }
        for (int i = 0; i < kTaps; ++i)
            t.tap[(size_t) i] = juce::jmax (2.0f, m.tapMs[i] * scale * msToSmp);

        const float dampHz = 18000.0f * std::pow (0.06f, p.damping);   // 18 kHz .. ~1 kHz
        t.dampCoef = frozen ? 1.0f : 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (dampHz, 0.45f * fs) / fs);
        t.diff = m.diffusion * p.diffusion;
        t.modDepth = frozen ? 0.0f : p.mod * 0.0009f * fs;      // hasta 0.9 ms
        t.inGain = frozen ? 0.0f : 1.0f;
        t.early = p.early * m.earlyGain;
        // Compensacion para que las colas largas no saturen
        t.late = m.lateGain * 0.55f / std::sqrt (1.0f + 0.25f * juce::jmin (p.decay, 20.0f));
        t.width = p.width;
        t.dry = p.bypass ? 1.0f : std::cos (p.mix * juce::MathConstants<float>::halfPi);
        t.wet = p.bypass ? 0.0f : std::sin (p.mix * juce::MathConstants<float>::halfPi);

        if (first) { s = t; first = false; }

        hp.setCutoffFrequency (juce::jlimit (20.0f, 0.45f * fs, p.lowCut));
        lp.setCutoffFrequency (juce::jlimit (20.0f, 0.45f * fs, p.highCut));

        static constexpr float diffMs[2][kStages] = { { 4.77f, 3.59f, 12.73f, 9.31f }, { 5.13f, 3.97f, 11.87f, 8.71f } };
        static constexpr float lfoHz[kLines] = { 0.31f, 0.43f, 0.57f, 0.69f, 0.83f, 0.97f, 1.13f, 1.29f };

        for (int n = 0; n < numSamples; ++n)
        {
            smooth (t);
            const float inL = left[n];
            const float inR = right != nullptr ? right[n] : inL;

            pre[0].push (inL * s.inGain);
            pre[1].push (inR * s.inGain);
            float x[2];
            for (int c = 0; c < 2; ++c)
            {
                const float d = s.pre + 1.0f;
                x[c] = d < 2.0f ? pre[c].at (1) : pre[c].read (d);
                early[c].push (x[c]);
            }

            float er[2] = { 0.0f, 0.0f };
            for (int i = 0; i < kTaps; ++i)
            {
                const float g = std::pow (0.82f, (float) i) * ((i & 1) ? -0.42f : 0.42f);
                er[i & 1]       += g * early[0].read (s.tap[(size_t) i]);
                er[(i + 1) & 1] += g * early[1].read (s.tap[(size_t) i] * 1.07f);
            }

            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < kStages; ++k)
                {
                    auto& d = diff[c][k];
                    const int len = juce::jmax (1, (int) (diffMs[c][k] * msToSmp));
                    const float delayed = d.at (len);
                    const float v = x[c] + s.diff * delayed;
                    d.push (v);
                    x[c] = delayed - s.diff * v;
                }

            std::array<float, kLines> y;
            float sum = 0.0f;
            for (size_t i = 0; i < kLines; ++i)
            {
                phase[i] += lfoHz[i] / fs;
                if (phase[i] >= 1.0f) phase[i] -= 1.0f;
                const float lfo = std::sin (juce::MathConstants<float>::twoPi * phase[i]);
                const float len = juce::jmax (2.0f, s.len[i] + s.modDepth * lfo);
                float v = lines[i].read (len);
                damp[i] += s.dampCoef * (v - damp[i]);
                y[i] = damp[i] * s.gain[i];
                sum += y[i];
            }

            const float house = sum * (2.0f / (float) kLines);   // matriz Householder (ortogonal)
            for (size_t i = 0; i < kLines; ++i)
            {
                const float in = x[i & 1] * ((i & 2) ? -0.5f : 0.5f);
                lines[i].push (y[i] - house + in);
            }

            float lateL = y[0] - y[2] + y[4] - y[6] + 0.5f * (y[1] - y[5]);
            float lateR = y[1] - y[3] + y[5] - y[7] + 0.5f * (y[2] - y[6]);

            float wetL = er[0] * s.early + lateL * s.late;
            float wetR = er[1] * s.early + lateR * s.late;
            wetL = lp.processSample (0, hp.processSample (0, wetL));
            wetR = lp.processSample (1, hp.processSample (1, wetR));

            const float mid = 0.5f * (wetL + wetR);
            const float side = 0.5f * (wetL - wetR) * s.width;
            wetL = mid + side;
            wetR = mid - side;

            if (right != nullptr)
            {
                left[n]  = inL * s.dry + wetL * s.wet;
                right[n] = inR * s.dry + wetR * s.wet;
            }
            else
                left[n] = inL * s.dry + mid * s.wet;
        }
        hp.snapToZero();
        lp.snapToZero();
    }

private:
    struct Targets
    {
        float pre = 1, dampCoef = 1, diff = 0, modDepth = 0, inGain = 1, early = 0, late = 0, width = 1, dry = 1, wet = 0;
        std::array<float, kLines> len {}, gain {};
        std::array<float, kTaps> tap {};
    };

    void smooth (const Targets& t)
    {
        const auto go = [this] (float& v, float target) { v += smoothCoef * (target - v); };
        go (s.pre, t.pre);       go (s.dampCoef, t.dampCoef); go (s.diff, t.diff);
        go (s.modDepth, t.modDepth); go (s.inGain, t.inGain); go (s.early, t.early);
        go (s.late, t.late);     go (s.width, t.width);       go (s.dry, t.dry);
        go (s.wet, t.wet);
        for (size_t i = 0; i < kLines; ++i)
        {
            go (s.len[i], t.len[i]);
            go (s.gain[i], t.gain[i]);
            if (std::abs (s.len[i] - t.len[i]) < 0.001f) s.len[i] = t.len[i];
        }
        for (size_t i = 0; i < kTaps; ++i) go (s.tap[i], t.tap[i]);
    }

    double sr = 44100.0;
    float smoothCoef = 0.001f;
    bool first = true;
    Targets s;
    Delay pre[2], early[2], diff[2][kStages];
    std::array<Delay, kLines> lines;
    std::array<float, kLines> damp {}, phase { 0.0f, 0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f };
    juce::dsp::StateVariableTPTFilter<float> hp, lp;
};
} // namespace veb
