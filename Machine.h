#pragma once
#include "Diffusion.h"

namespace warp
{
struct Move { float x = 0.5f, y = 0.75f, smear = 0, link = 0.48f, rateShift = 0; };
struct Controls
{
    Move pad;
    float link = 0.48f, blend = 0.5f, seam = 9.0f;
    int follow = 0, printSource = 0, keepBars = 1, spectralSource = 0;
    float smear = 0;
    bool tailPatch = false, printTail = false;
    float rateShift = 0;
    int morphMode = 0;
};

enum Command : unsigned { capture = 1, freeze = 2, keep = 4, print = 8, demo = 16, live = 32 };

class Machine
{
public:
    void prepare(double newRate)
    {
        rate = newRate;
        auto capacity = static_cast<size_t>(std::ceil(16 * rate));
        for (auto& layer : layers)
        {
            layer.samples.assign(capacity, {});
            layer.length = layer.offset = 0;
        }
        active = {1, 2, 3};
        spare = 4;
        count = write = filled = recorded = historyWrite = historySize = loopLength = 0;
        loopPosition = clock = motionHold = seamRemaining = 0;
        printing = frozen = false;
        lastMode = lastLayer = tailLayer = -1;
        shownLayer = shownSlice = 0;
        lastFollow = seamAnchor = {};
        previousPosition = {};
        rng = 0x86413ba1;
        routingRng = 0xd1258f37;
        sequence = 0;
        sourceGain = spectralGain = envelope = 0;
        smoothedX = 0.5f;
        previousPad = {};
        previousInput = {};
        demoAudio.resize(static_cast<size_t>(std::round(rate * 2)));
        fillDemo();
        spectral.reset();
        diffusion.prepare(rate);
        macroHold = linkHold = rateHold = 0;
        morphPatch = 1;
        morphBlend = morphSmear = 0;
        routedTail = false;
    }

    void trigger(unsigned command, const Controls& c, double bpm)
    {
        if (command & demo)
        {
            printing = false;
            for (auto& layer : layers) layer.length = 0;
            count = 0;
            auto& layer = layers[0];
            std::copy(demoAudio.begin(), demoAudio.end(), layer.samples.begin());
            layer.length = static_cast<int>(demoAudio.size());
            layer.offset = 0;
            spectral.reset();
            diffusion.reset();
            frozen = true;
            resetReader(c.pad.x);
            spectral.capture(layer, c.pad.x);
        }
        if (command & live)
        {
            frozen = false;
            printing = false;
            layers[0].length = 0;
            write = filled = 0;
            spectral.reset();
            diffusion.reset();
        }
        if ((command & capture) && !frozen && filled >= fftSize)
        {
            auto& source = layers[0];
            source.length = std::min(filled, static_cast<int>(std::round(rate * 240 / bpm)));
            source.offset = (write + static_cast<int>(source.samples.size()) - source.length)
                            % static_cast<int>(source.samples.size());
            frozen = true;
            resetReader(c.pad.x);
        }
        if ((command & freeze) && frozen)
        {
            const auto selection = std::clamp(c.spectralSource, 0, count);
            const auto layer = selection == 0 ? 0 : active[static_cast<size_t>(selection - 1)];
            spectral.capture(layers[static_cast<size_t>(layer)], previousPad.x);
        }
        if (command & keep)
        {
            if (loopLength > 0) loopLength = 0;
            else
            {
                loopLength = std::min(historySize, static_cast<int>(std::round(c.keepBars * 24000.0 / bpm)));
                for (int i = 0; i < loopLength; ++i)
                    loop[static_cast<size_t>(i)] = history[wrap(historyWrite - loopLength + i, history.size())];
                loopPosition = 0;
                motionHold = macroHold = linkHold = rateHold = 0;
            }
        }
        if ((command & print) && frozen)
        {
            if (printing)
            {
                if (recorded >= fftSize) finishPrint();
                else printing = false;
            }
            else
            {
                printing = true;
                recorded = 0;
                printedTail = c.printTail;
                printTap = c.printSource;
                printLength = std::min(static_cast<int>(layers[spare].samples.size()),
                                       static_cast<int>(std::round(rate * 240 / bpm)));
            }
        }
    }

    Stereo process(Stereo input, const Controls& c, double beat, double bpm = 120.0)
    {
        if (!frozen)
        {
            auto& buffer = layers[0].samples;
            buffer[static_cast<size_t>(write)] = input;
            write = (write + 1) % static_cast<int>(buffer.size());
            filled = std::min(filled + 1, static_cast<int>(buffer.size()));
        }

        const bool moved = std::abs(previousInput.x - c.pad.x) + std::abs(previousInput.y - c.pad.y) > 0.00005f;
        if (moved) motionHold = static_cast<int>(0.24 * rate);
        Move target {c.pad.x, c.pad.y, c.smear, c.link, c.rateShift};
        const auto takeoverTime = static_cast<int>(0.24 * rate);
        if (std::abs(previousInput.smear - c.smear) > 0.00005f) macroHold = takeoverTime;
        if (std::abs(previousInput.link - c.link) > 0.00005f) linkHold = takeoverTime;
        if (std::abs(previousInput.rateShift - c.rateShift) > 0.00005f) rateHold = takeoverTime;
        previousInput = target;
        if (loopLength > 0)
        {
            const auto saved = loop[static_cast<size_t>(loopPosition)];
            if (motionHold == 0) { target.x = saved.x; target.y = saved.y; }
            if (macroHold == 0) target.smear = saved.smear;
            if (linkHold == 0) target.link = saved.link;
            if (rateHold == 0) target.rateShift = saved.rateShift;
        }
        const auto interpolation = static_cast<float>(std::min(1.0, 1.0 / (rate * 0.006)));
        previousPosition.x += (target.x - previousPosition.x) * interpolation;
        previousPosition.y += (target.y - previousPosition.y) * interpolation;
        previousPosition.smear += (target.smear - previousPosition.smear) * interpolation;
        previousPosition.link += (target.link - previousPosition.link) * interpolation;
        previousPosition.rateShift += (target.rateShift - previousPosition.rateShift) * interpolation;
        auto position = previousPosition;
        if (motionHold > 0) --motionHold;
        if (macroHold > 0) --macroHold;
        if (linkHold > 0) --linkHold;
        if (rateHold > 0) --rateHold;

        if (clock == 0)
        {
            if (loopLength > 0) loopPosition = (loopPosition + 1) % loopLength;
            history[static_cast<size_t>(historyWrite)] = previousInput;
            historyWrite = (historyWrite + 1) % static_cast<int>(history.size());
            historySize = std::min(historySize + 1, static_cast<int>(history.size()));
            previousPad = position;
            shownPad = position;
        }
        clock = (clock + 1) % std::max(1, static_cast<int>(std::round(rate / 100.0)));
        if (!frozen) return input;

        auto haze = spectral.next(position.y);
        auto level = 0.5f * (std::abs(haze.l) + std::abs(haze.r));
        const auto followerTime = level > envelope ? 0.008 : 0.10;
        envelope += (level - envelope) * static_cast<float>(1.0 / (rate * followerTime));
        morphPatch += ((c.morphMode == 0 ? 1.0f : 0.0f) - morphPatch) * interpolation;
        morphBlend += ((c.morphMode == 1 ? 1.0f : 0.0f) - morphBlend) * interpolation;
        morphSmear += ((c.morphMode == 2 ? 1.0f : 0.0f) - morphSmear) * interpolation;
        const auto blend = c.blend + (position.link - c.blend) * morphBlend;
        position.smear += (position.link - position.smear) * morphSmear;
        position.link *= morphPatch;
        auto bend = c.tailPatch ? 0.0f : 0.11f * std::tanh(7.0f * envelope) * position.link;
        smoothedX += (position.x - smoothedX) * static_cast<float>(1.0 / (rate * 0.017));
        auto& source = layers[0];
        const auto padSpeed = (position.y - 0.5f) * 4.0f;
        const auto speed = padSpeed * std::exp2(position.rateShift / 12.0f);
        const auto halfWindow = std::min(512, source.length / 4);
        const auto cycle = source.length - halfWindow;
        scan += speed;
        if (std::abs(scan) >= cycle) scan = std::fmod(scan, cycle);
        auto head = cycle * (smoothedX + bend) + scan;
        head -= std::floor(head / cycle) * cycle;
        head += halfWindow;
        Stereo transport = source.read(head);
        if (head >= cycle)
        {
            auto start = head - cycle;
            auto t = static_cast<float>(start / halfWindow);
            transport = transport * (1 - t) + source.read(start) * t;
        }

        transport = transport * std::min(1.0f, std::abs(padSpeed) * 18.0f);
        auto reader = transport;
        const auto secondsPerStep = 15.0 / bpm;
        if (c.follow != 0) reader = follow(c, beat, position, speed, bend, secondsPerStep);
        else { lastMode = 0; routedTail = false; }
        if (blend != lastBlend)
        {
            lastBlend = blend;
            sourceTarget = std::cos(blend * tau / 4);
            spectralTarget = std::sin(blend * tau / 4);
        }
        sourceGain += (sourceTarget - sourceGain) * 0.0025f;
        spectralGain += (spectralTarget - spectralGain) * 0.0025f;
        const auto dry = reader * sourceGain + haze * spectralGain;
        const auto tail = diffusion.process(dry, position.smear, secondsPerStep);
        diffusion.analyse(tail);
        auto result = dry * (1.0f - 0.48f * position.smear) + tail * position.smear;

        if (printing)
        {
            auto printed = printedTail ? tail * position.smear : (printTap == 1 ? haze : (printTap == 2 ? reader : result));
            layers[spare].samples[static_cast<size_t>(recorded++)] = printed;
            if (recorded == printLength) finishPrint();
        }
        return {std::tanh(result.l), std::tanh(result.r)};
    }

    Move shownPad;
    int shownLayer = 0, shownSlice = 0;
    bool frozen = false, printing = false;
    int count = 0, loopLength = 0;
    float follower() const { return std::min(1.0f, envelope * 5); }
    float tailColour() const { return diffusion.colour(); }
    bool routedTail = false;

private:
    static size_t wrap(int index, size_t size)
    {
        auto n = static_cast<int>(size);
        return static_cast<size_t>((index % n + n) % n);
    }

    void finishPrint()
    {
        auto& layer = layers[spare];
        layer.length = recorded;
        layer.offset = 0;
        if (count < static_cast<int>(active.size())) std::swap(active[static_cast<size_t>(count++)], spare);
        else
        {
            const auto older = active[0];
            active[0] = active[1];
            active[1] = active[2];
            active[2] = spare;
            spare = older;
        }
        printing = false;
        lastMode = -1;
    }

    void resetReader(float x)
    {
        scan = 0;
        smoothedX = x;
        lastMode = -1;
        sourceGain = spectralGain = 0;
    }

    void fillDemo()
    {
        for (size_t i = 0; i < demoAudio.size(); ++i)
        {
            const auto seconds = static_cast<float>(i / rate);
            const auto beat = seconds * 2.0f;
            const auto step = static_cast<int>(beat * 4);
            const auto fraction = beat * 4 - step;
            const auto root = (step % 8 < 4 ? 110.0f : 146.83f);
            const auto p = tau * root * seconds;
            const auto body = 0.11f * std::sin(p) + 0.09f * std::sin(1.5f * p)
                            + 0.07f * std::sin(2.5198f * p);
            const auto click = 0.14f * std::sin(p * 7) * std::exp(-fraction * 28);
            const auto pulse = std::min(1.0f, fraction * 100) * (0.25f + 0.75f * std::exp(-fraction * 2.7f));
            demoAudio[i] = {(body + click) * pulse, (body - 0.5f * click) * pulse};
        }
    }

    Stereo follow(const Controls& c, double beat, Move position, float speed, float bend, double secondsPerStep)
    {
        const auto y = position.y;
        auto step = static_cast<int64_t>(std::floor(beat * 4 + 0.000001));
        const auto phase = std::clamp(beat * 4 - static_cast<double>(step), 0.0, 1.0);
        const auto change = lastMode != c.follow || step != lastStep;
        if (change)
        {
            const auto total = (count + 1) * 16;
            if (c.follow == 1 || c.follow == 3)
            {
                const auto slice = static_cast<int>((step % 16 + 16) % 16);
                const auto layersAvailable = count + 1;
                int layer = static_cast<int>((step % layersAvailable + layersAvailable) % layersAvailable);
                if (c.follow == 3)
                {
                    // Visit every generation once per step column, with a repeatable shuffle.
                    const auto bar = (step - slice) / 16;
                    const auto pattern = static_cast<uint32_t>(slice + 1) * 0x9e3779b9u;
                    const auto offset = static_cast<int>((pattern >> 24) % static_cast<uint32_t>(layersAvailable));
                    layer = static_cast<int>((bar % layersAvailable + offset + layersAvailable) % layersAvailable);
                }
                sequence = layer * 16 + slice;
            }
            else
            {
                rng ^= rng << 13;
                rng ^= rng >> 17;
                rng ^= rng << 5;
                const auto jump = 1 + static_cast<int>(rng % static_cast<uint32_t>(total - 1));
                sequence = (sequence + jump) % total;
            }
            routedTail = c.tailPatch && count > 0 && diffusion.hasSignal()
                         && nextRoutingValue() < position.link;
            auto chosen = sequence;
            if (routedTail)
            {
                const auto tone = std::clamp((diffusion.colour() - 0.15f) / 0.65f, 0.0f, 1.0f);
                chosen = static_cast<int>(std::round(tone * count)) * 16 + sequence % 16;
            }
            if (c.follow == 2 && lastMode == 2 && chosen == shownLayer * 16 + shownSlice)
                chosen = (chosen / 16) * 16 + (chosen + 1) % 16;
            shownLayer = chosen / 16;
            shownSlice = chosen % 16;
            tailLayer = lastMode == c.follow ? lastLayer : -1;
            tailPosition = lastPosition + lastDelta;
            tailDelta = lastDelta;
            tailGain = lastReadGain;
            lastLayer = shownLayer == 0 ? 0 : active[static_cast<size_t>(shownLayer - 1)];
            sliceHead = y < 0.5f ? 1.0 : 0.0;
            sliceHead += phase * speed;
            seamAnchor = lastFollow;
            const auto base = c.seam / 1000.0;
            const auto overlap = base + (std::max(base, secondsPerStep * 0.9) - base) * position.smear;
            // A new step always starts within the current step, even at very fast host tempos.
            seamTotal = seamRemaining = static_cast<int>(std::round(std::min(overlap, secondsPerStep * 0.95) * rate));
            lastStep = step;
            lastMode = c.follow;
        }
        else
        {
            sliceHead += std::max(0.0, phase - previousPhase) * speed;
        }
        previousPhase = phase;
        auto& layer = layers[static_cast<size_t>(lastLayer)];
        const auto offset = (smoothedX - 0.5f) * 4.0f;
        const auto readPosition = (shownSlice + sliceHead + offset + bend * 5.0f) * layer.length / 16.0;
        // A stopped reader rests instead of holding a constant sample at the output.
        lastReadGain = std::min(1.0f, std::abs(y - 0.5f) * 48.0f);
        auto value = layer.read(readPosition) * lastReadGain;
        if (!change) lastDelta = readPosition - lastPosition;
        lastPosition = readPosition;
        if (seamRemaining > 0)
        {
            const auto t = 1 - static_cast<float>(seamRemaining--) / static_cast<float>(seamTotal);
            auto previous = tailLayer < 0 ? seamAnchor
                                          : layers[static_cast<size_t>(tailLayer)].read(tailPosition) * tailGain;
            tailPosition += tailDelta;
            value = previous * (1 - t) + value * t;
        }
        lastFollow = value;
        return value;
    }

    float nextRoutingValue()
    {
        routingRng ^= routingRng << 13;
        routingRng ^= routingRng >> 17;
        routingRng ^= routingRng << 5;
        return static_cast<float>(routingRng >> 8) / 16777216.0f;
    }

    std::array<Layer, 5> layers;
    std::vector<Stereo> demoAudio;
    std::array<int, 3> active {1, 2, 3};
    std::array<Move, 10000> history {}, loop {};
    Spectral spectral;
    Diffusion diffusion;
    Move previousPad, previousInput, previousPosition;
    Stereo seamAnchor, lastFollow;
    double rate = 48000, scan = 0, lastPosition = 0, lastDelta = 1, tailPosition = 0, tailDelta = 1;
    double sliceHead = 0, previousPhase = 0;
    int64_t lastStep = 0;
    uint32_t rng = 0x86413ba1, routingRng = 0xd1258f37;
    int spare = 4, write = 0, filled = 0, recorded = 0, printLength = 0;
    int historyWrite = 0, historySize = 0, loopPosition = 0, clock = 0, motionHold = 0;
    int macroHold = 0, linkHold = 0, rateHold = 0, printTap = 0;
    bool printedTail = false;
    int lastMode = -1, lastLayer = -1, tailLayer = -1, sequence = 0, seamRemaining = 0, seamTotal = 0;
    float sourceGain = 0, spectralGain = 0, envelope = 0, smoothedX = 0.5f;
    float lastBlend = -1, sourceTarget = 0, spectralTarget = 0;
    float tailGain = 0, lastReadGain = 0;
    float morphPatch = 1, morphBlend = 0, morphSmear = 0;
};
}

