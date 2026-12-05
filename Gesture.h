#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace warp
{
// Records the morph XY hand movement at 100 ticks per second. KEEP loops the last bars of it;
// touching morph again takes over for a moment, then the loop carries on.
class Gesture
{
public:
    struct Point { float x = 0, y = 0; };

    void reset() noexcept { historySize = historyWrite = loopLength = loopPosition = hold = 0; accumulator = 0; }

    void toggle(int bars, double bpm) noexcept
    {
        if (loopLength > 0) { loopLength = 0; return; }
        loopLength = std::min(historySize, static_cast<int>(std::round(bars * 24000.0 / std::max(20.0, bpm))));
        for (int i = 0; i < loopLength; ++i)
            loop[static_cast<size_t>(i)] = history[static_cast<size_t>(wrap(historyWrite - loopLength + i))];
        loopPosition = 0;
        hold = 0;
    }
    void release() noexcept { loopLength = 0; }

    // in: the morph values as set right now. returns what should drive the machines.
    Point process(Point in, int samples, double rate, bool running) noexcept
    {
        if (std::abs(in.x - last.x) + std::abs(in.y - last.y) > 0.0001f) hold = 24;
        last = in;
        accumulator += samples * 100.0 / rate;
        while (accumulator >= 1.0)
        {
            accumulator -= 1.0;
            history[static_cast<size_t>(historyWrite)] = in;
            historyWrite = wrap(historyWrite + 1);
            historySize = std::min(historySize + 1, size);
            if (hold > 0) --hold;
            if (running && loopLength > 0) loopPosition = (loopPosition + 1) % loopLength;
        }
        if (loopLength > 0 && hold == 0) out = loop[static_cast<size_t>(loopPosition)];
        else out = in;
        return out;
    }

    bool kept() const noexcept { return loopLength > 0; }
    bool takenOver() const noexcept { return loopLength > 0 && hold > 0; }
    float cursor() const noexcept { return loopLength > 0 ? static_cast<float>(loopPosition) / loopLength : 0.0f; }
    Point loopPoint(float phase) const noexcept
    {
        if (loopLength == 0) return out;
        return loop[static_cast<size_t>(std::clamp(static_cast<int>(phase * loopLength), 0, loopLength - 1))];
    }

private:
    static constexpr int size = 10000;
    static int wrap(int i) noexcept { return ((i % size) + size) % size; }
    std::array<Point, size> history {}, loop {};
    Point last, out;
    double accumulator = 0;
    int historyWrite = 0, historySize = 0, loopLength = 0, loopPosition = 0, hold = 0;
};
}
