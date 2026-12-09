#pragma once
#include "Engine.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <memory>
#include <vector>

namespace warp
{
// STRETCH: the input is written onto a rolling tape. A slow read head pulls windows from it,
// keeps their magnitudes and throws the phases away, so the sound turns into a still, liquid surface.
struct StretchControls
{
    float factor = 0.5f, window = 0.5f, spread = 0.5f;
    bool hold = false;
};

class Stretch
{
public:
    static constexpr int minOrder = 11, maxOrder = 15;

    void prepare(double sampleRate)
    {
        // Same rate again (a bounce or freeze): keep the tape so HOLD still has its surface.
        if (sampleRate == rate && !tape.empty())
        {
            for (auto& o : output) std::fill(o.begin(), o.end(), 0.0f);
            outPos = hopLeft = order = 0;
            return;
        }
        rate = sampleRate;
        tape.assign(static_cast<size_t>(sampleRate * 20), {});
        for (int o = minOrder; o <= maxOrder; ++o) ffts[static_cast<size_t>(o - minOrder)] = std::make_unique<juce::dsp::FFT>(o);
        const auto big = static_cast<size_t>(1 << maxOrder);
        frame.assign(big * 2, 0.0f);
        spectrum.assign(big, {});
        timeDomain.assign(big, {});
        for (auto& o : output) o.assign(big * 2, 0.0f);
        reset();
    }

    void reset() noexcept
    {
        write = filled = 0;
        outPos = 0;
        hopLeft = 0;
        order = 0;
        for (auto& o : output) std::fill(o.begin(), o.end(), 0.0f);
    }

    Stereo process(Stereo in, const StretchControls& c) noexcept
    {
        const auto size = static_cast<int>(tape.size());
        if (!c.hold)
        {
            tape[static_cast<size_t>(write)] = in;
            write = (write + 1) % size;
            filled = std::min(filled + 1, size);
        }
        const int wantOrder = minOrder + std::clamp(static_cast<int>(c.window * (maxOrder - minOrder + 0.99f)), 0, maxOrder - minOrder);
        if (hopLeft <= 0)
        {
            if (order != 0 && order != wantOrder)
            {
                for (auto& o : output) std::fill(o.begin(), o.end(), 0.0f);
                outPos = 0;
            }
            order = wantOrder;
            renderFrame(c);
            hopLeft = (1 << order) / 4;
        }
        --hopLeft;
        const auto i = static_cast<size_t>(outPos);
        Stereo out {output[0][i], output[1][i]};
        output[0][i] = output[1][i] = 0;
        outPos = (outPos + 1) % (2 << order);
        level += (std::max(std::abs(out.l), std::abs(out.r)) - level) * 0.0005f;
        return out;
    }

    float speed(float factor) const noexcept { return 1.0f / std::pow(2.0f, factor * 6.0f); }
    float headPosition() const noexcept { return tape.empty() ? 0.0f : static_cast<float>(lag / static_cast<double>(tape.size())); }
    int windowSize(float window) const noexcept
    {
        return 1 << (minOrder + std::clamp(static_cast<int>(window * (maxOrder - minOrder + 0.99f)), 0, maxOrder - minOrder));
    }
    float shownLevel() const noexcept { return level; }
    double seconds(float window) const noexcept { return windowSize(window) / rate; }

private:
    float random() noexcept
    {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 8) / 16777216.0f;
    }

    void renderFrame(const StretchControls& c) noexcept
    {
        const int n = 1 << order;
        const int hop = n / 4;
        const auto size = static_cast<int>(tape.size());
        if (filled < n) return;
        // the read head trails the newest input; held, it circles through what is on the tape
        lag += hop * (1.0 - speed(c.factor));
        if (c.hold) { if (lag > filled - n) lag = n; }
        else if (lag > std::min(filled, size) - n * 2) lag = n;
        if (lag < n) lag = n;
        const auto start = static_cast<int>(write - lag);
        auto& fft = *ffts[static_cast<size_t>(order - minOrder)];
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int k = 0; k < n; ++k)
            {
                const auto& s = tape[static_cast<size_t>(((start + k) % size + size) % size)];
                const auto w = 0.5f - 0.5f * std::cos(6.2831853f * k / n);
                frame[static_cast<size_t>(k)] = (ch == 0 ? s.l : s.r) * w;
            }
            std::fill(frame.begin() + n, frame.begin() + 2 * n, 0.0f);
            fft.performFrequencyOnlyForwardTransform(frame.data(), true);
            for (int k = 0; k <= n / 2; ++k)
            {
                // spread: how far the right channel's phases differ from the left's
                const auto shared = ch == 0 ? random() : (random() < c.spread ? random() : phases[static_cast<size_t>(k)]);
                if (ch == 0) phases[static_cast<size_t>(k)] = shared;
                const auto ph = shared * 6.2831853f;
                spectrum[static_cast<size_t>(k)] = std::polar(frame[static_cast<size_t>(k)], ph);
                if (k > 0 && k < n / 2) spectrum[static_cast<size_t>(n - k)] = std::conj(spectrum[static_cast<size_t>(k)]);
            }
            fft.perform(spectrum.data(), timeDomain.data(), true);
            auto& o = output[static_cast<size_t>(ch)];
            const auto scale = 2.0f / 3.0f;
            for (int k = 0; k < n; ++k)
            {
                const auto w = 0.5f - 0.5f * std::cos(6.2831853f * k / n);
                o[static_cast<size_t>((outPos + k) % (2 * n))] += timeDomain[static_cast<size_t>(k)].real() * w * scale;
            }
        }
    }

    std::vector<Stereo> tape;
    std::array<std::unique_ptr<juce::dsp::FFT>, maxOrder - minOrder + 1> ffts;
    std::vector<float> frame;
    std::array<float, (1 << maxOrder) / 2 + 1> phases {};
    std::vector<std::complex<float>> spectrum, timeDomain;
    std::array<std::vector<float>, 2> output;
    double rate = 48000, lag = 0;
    int write = 0, filled = 0, outPos = 0, hopLeft = 0, order = 0;
    float level = 0;
    uint32_t seed = 0x9e3779b9;
};
}
