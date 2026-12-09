#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace warp
{
constexpr int fftSize = 1024, hop = 256, bins = fftSize / 2 + 1;
constexpr float tau = juce::MathConstants<float>::twoPi;

struct Stereo
{
    float l = 0, r = 0;
    Stereo operator*(float v) const { return {l * v, r * v}; }
    Stereo operator+(Stereo v) const { return {l + v.l, r + v.r}; }
};

// Seqlock writer side: the counter is odd while the audio thread changes held audio.
// The message thread copies held audio for the plugin state and retries if the counter moved.
struct ContentEdit
{
    explicit ContentEdit(std::atomic<uint32_t>& counter) noexcept : count(counter) { count.fetch_add(1, std::memory_order_acq_rel); }
    ~ContentEdit() { count.fetch_add(1, std::memory_order_release); }
    ContentEdit(const ContentEdit&) = delete;
    ContentEdit& operator=(const ContentEdit&) = delete;
    std::atomic<uint32_t>& count;
};

// Linear resampling into a preallocated buffer, used when held audio meets a new sample rate.
inline int resampleInto(const std::vector<Stereo>& from, double ratio, std::vector<Stereo>& to) noexcept
{
    if (from.empty() || to.empty()) return 0;
    const auto last = from.size() - 1;
    const auto n = std::min(to.size(), static_cast<size_t>(std::llround(static_cast<double>(from.size()) * ratio)));
    for (size_t i = 0; i < n; ++i)
    {
        const auto position = static_cast<double>(i) / ratio;
        const auto a = std::min(static_cast<size_t>(position), last);
        const auto b = std::min(a + 1, last);
        const auto f = static_cast<float>(position - static_cast<double>(a));
        to[i] = from[a] * (1 - f) + from[b] * f;
    }
    return static_cast<int>(n);
}

struct Layer
{
    std::vector<Stereo> samples;
    int length = 0, offset = 0;
    Stereo read(double index) const
    {
        if (length == 0) return {};
        index -= std::floor(index / length) * length;
        auto i = static_cast<int>(index);
        auto f = static_cast<float>(index - i);
        auto first = (static_cast<size_t>(offset) + static_cast<size_t>(i)) % samples.size();
        auto second = (static_cast<size_t>(offset) + static_cast<size_t>((i + 1) % length)) % samples.size();
        return samples[first] * (1 - f) + samples[second] * f;
    }
};

class Spectral
{
public:
    Spectral()
    {
        for (size_t i = 0; i < window.size(); ++i)
            window[i] = 0.5f - 0.5f * std::cos(tau * static_cast<float>(i) / fftSize);
    }

    void reset()
    {
        ready = false;
        magnitudes.fill(0);
        cursor = clock = 0;
        for (auto& channel : overlap) channel.fill(0);
    }

    void capture(const Layer& source, float x)
    {
        if (source.length < fftSize) return;
        magnitudes.fill(0);
        for (int channel = 0; channel < 2; ++channel)
        {
            for (int band = 0; band < 3; ++band)
            {
                auto centre = (x + 0.13 * (band - 1)) * source.length;
                for (int frame = 0; frame < 2; ++frame)
                {
                    for (int i = 0; i < fftSize; ++i)
                    {
                        auto s = source.read(centre - fftSize / 2 + i + frame * hop);
                        time[static_cast<size_t>(i)] = {(channel == 0 ? s.l : s.r) * window[static_cast<size_t>(i)], 0};
                    }
                    fft.perform(time.data(), frequency.data(), false);
                    for (int k = 1; k < bins - 1; ++k)
                    {
                        int binBand = k < 8 ? 0 : (k < 54 ? 1 : 2);
                        if (binBand != band) continue;
                        auto& partial = voices[static_cast<size_t>(channel)][static_cast<size_t>(k)];
                        const auto value = frequency[static_cast<size_t>(k)];
                        auto angle = std::arg(value);
                        if (frame == 0)
                            partial.analysis = angle;
                        else
                        {
                            float expected = tau * static_cast<float>(k * hop) / fftSize;
                            partial.advance = expected + std::remainder(angle - partial.analysis - expected, tau);
                            partial.magnitude = std::abs(value);
                            const auto displayBin = std::min(23, static_cast<int>(std::log2(static_cast<float>(k)) * (24.0f / 9)));
                            magnitudes[static_cast<size_t>(displayBin)] += partial.magnitude * partial.magnitude;
                            if (!ready) partial.phase = angle;
                        }
                    }
                }
            }
        }
        for (auto& magnitude : magnitudes)
            magnitude = std::min(1.0f, std::sqrt(magnitude) * 0.025f);
        ready = true;
    }

    bool isReady() const noexcept { return ready; }
    const std::array<float, 24>& displayBins() const noexcept { return magnitudes; }

    Stereo next(float y)
    {
        if (!ready) return {};
        if (clock == 0)
        {
            for (int channel = 0; channel < 2; ++channel)
            {
                frequency[0] = frequency[bins - 1] = {};
                for (int k = 1; k < bins - 1; ++k)
                {
                    auto& p = voices[static_cast<size_t>(channel)][static_cast<size_t>(k)];
                    auto weight = k < 8 ? 1.15f - 0.75f * y : (k < 54 ? 1.0f : 0.4f + 1.05f * y);
                    frequency[static_cast<size_t>(k)] = std::polar(p.magnitude * weight, p.phase);
                    frequency[static_cast<size_t>(fftSize - k)] = std::conj(frequency[static_cast<size_t>(k)]);
                    p.phase = std::remainder(p.phase + p.advance, tau);
                }
                fft.perform(frequency.data(), time.data(), true);
                for (int i = 0; i < fftSize; ++i)
                    overlap[static_cast<size_t>(channel)][static_cast<size_t>((cursor + i) % fftSize)] +=
                        time[static_cast<size_t>(i)].real() * window[static_cast<size_t>(i)] / 1.5f;
            }
        }
        auto i = static_cast<size_t>(cursor);
        Stereo output {overlap[0][i], overlap[1][i]};
        overlap[0][i] = overlap[1][i] = 0;
        cursor = (cursor + 1) % fftSize;
        clock = (clock + 1) % hop;
        return output;
    }

private:
    struct Partial { float analysis = 0, advance = 0, magnitude = 0, phase = 0; };
    juce::dsp::FFT fft {10};
    std::array<float, 24> magnitudes {};
    std::array<float, fftSize> window {};
    std::array<std::complex<float>, fftSize> time {}, frequency {};
    std::array<std::array<float, fftSize>, 2> overlap {};
    std::array<std::array<Partial, bins>, 2> voices {};
    int cursor = 0, clock = 0;
    bool ready = false;
};
}

