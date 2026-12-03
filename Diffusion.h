#pragma once
#include "Engine.h"

namespace warp
{
class Diffusion
{
public:
    void prepare(double sampleRate)
    {
        rate = sampleRate;
        echo.assign(static_cast<size_t>(std::ceil(rate * 0.9)) + 2, {});
        for (size_t i = 0; i < lines.size(); ++i)
            lines[i].assign(static_cast<size_t>(rate * milliseconds[i] / 1000.0) + 1, 0.0f);
        dampingCoeff = static_cast<float>(1 - std::exp(-tau * 5500.0 / rate));
        split = static_cast<float>(1 - std::exp(-tau * 780.0 / rate));
        analysisSpeed = static_cast<float>(1 - std::exp(-1 / (0.055 * rate)));
        reset();
    }

    void reset()
    {
        age = echoIndex = 0;
        indices.fill(0);
        damped.fill(0);
        echoTime = 0;
        low = {};
        lowEnergy = topEnergy = 0;
    }

    Stereo process(Stereo input, float amount, double secondsPerStep)
    {
        const auto delay = std::clamp(secondsPerStep * rate * 1.5, 1.0, static_cast<double>(echo.size() - 2));
        if (echoTime == 0) echoTime = delay;
        echoTime += (delay - echoTime) / (0.04 * rate);

        const auto n = static_cast<size_t>(echoTime);
        const auto fraction = static_cast<float>(echoTime - n);
        const auto tap = echoAt(n) * (1 - fraction) + echoAt(n + 1) * fraction;
        echo[echoIndex] = {input.l * amount + tap.r * amount * 0.48f,
                           input.r * amount + tap.l * amount * 0.48f};
        echoIndex = (echoIndex + 1) % echo.size();

        for (size_t i = 0; i < lines.size(); ++i)
        {
            const auto v = age >= lines[i].size() ? lines[i][indices[i]] : 0.0f;
            damped[i] += (v - damped[i]) * dampingCoeff;
        }

        const auto a = damped[0] + damped[1], b = damped[0] - damped[1];
        const auto c = damped[2] + damped[3], d = damped[2] - damped[3];
        const std::array<float, 4> reflected {a + c, b + d, a - c, b - d};
        const auto feedback = 0.46f + amount * 0.46f;
        const auto left = tap.l * 0.58f + input.l * amount * 0.35f;
        const auto right = tap.r * 0.58f + input.r * amount * 0.35f;
        const std::array<float, 4> feed {left, right, right, -left};
        for (size_t i = 0; i < lines.size(); ++i)
        {
            lines[i][indices[i]] = feed[i] + reflected[i] * feedback * 0.5f;
            indices[i] = (indices[i] + 1) % lines[i].size();
        }
        ++age;
        const auto density = std::clamp((amount - 0.28f) / 0.72f, 0.0f, 1.0f);
        return tap * (0.72f - 0.55f * density)
             + Stereo {damped[0] + damped[3], damped[1] - damped[2]} * (density * 0.56f);
    }

    void analyse(Stereo wet)
    {
        low.l += (wet.l - low.l) * split;
        low.r += (wet.r - low.r) * split;
        const float highL = wet.l - low.l, highR = wet.r - low.r;
        const float lo = low.l * low.l + low.r * low.r;
        const float hi = highL * highL + highR * highR;
        lowEnergy += (lo - lowEnergy) * analysisSpeed;
        topEnergy += (hi - topEnergy) * analysisSpeed;
    }

    bool hasSignal() const { return lowEnergy + topEnergy > 1.0e-7f; }
    float colour() const
    {
        const auto power = lowEnergy + topEnergy;
        return power > 1.0e-7f ? std::sqrt(topEnergy / power) : 0.0f;
    }

private:
    Stereo echoAt(size_t delay) const
    {
        return age >= delay ? echo[(echoIndex + echo.size() - delay) % echo.size()] : Stereo{};
    }

    const std::array<float, 4> milliseconds {23.7f, 32.9f, 41.3f, 53.1f};
    std::array<std::vector<float>, 4> lines;
    std::array<float, 4> damped {};
    std::array<size_t, 4> indices {};
    std::vector<Stereo> echo;
    size_t age = 0, echoIndex = 0;
    double rate = 48000, echoTime = 0;
    Stereo low;
    float lowEnergy = 0, topEnergy = 0, dampingCoeff = 0, split = 0, analysisSpeed = 0;
};
}
