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
    int morphMode = 0, solo = 0;
};

constexpr int tracePoints = 128;
struct MotionTrace
{
    std::array<Move, tracePoints> points {};
    float cursor = 0;
    int first = tracePoints;
    bool kept = false;
};

enum Command : unsigned { capture = 1, freeze = 2, keep = 4, print = 8, demo = 16, live = 32 };

// Everything the machine holds that a player would miss: the captured source, the prints,
// the frozen spectrum's origin and the kept motion loop. Survives prepareToPlay and project reloads.
struct MachineState
{
    double rate = 0;
    bool frozen = false;
    int count = 0, freezeRow = -1, loopLength = 0;
    std::vector<Stereo> source;
    std::array<std::vector<Stereo>, 3> prints;
    std::array<std::array<float, 16>, 3> bends {};
    std::vector<Move> loop;
    bool empty() const noexcept { return source.empty() && count == 0 && loopLength == 0; }
};

class Machine
{
public:
    void prepare(double newRate, bool keepHeld = true)
    {
        // A host calls this again before every bounce, freeze or export: keep what was held.
        MachineState kept;
        if (keepHeld && !layers[0].samples.empty()) kept = snapshot();
        const ContentEdit edit(edits);
        rate = newRate;
        auto capacity = static_cast<size_t>(std::ceil(16 * rate));
        for (auto& layer : layers)
        {
            layer.samples.assign(capacity, {});
            layer.length = layer.offset = 0;
        }
        printBends = {};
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
        shownRead = shownBase = 0.5f;
        shownBend = shownSpeed = shownSmear = shownOverlap = 0;
        shownBlend = 0.5f;
        freezeEvent = tailEvent = 0;
        freezeBuffer = -1;
        wasRunning = true;
        runMix = 1;
        lastWet = {};
        liveDrift = 0;
        if (!kept.empty()) load(kept);
    }

    // Message thread only. Pair it with version() to detect a concurrent change.
    MachineState snapshot() const
    {
        MachineState s;
        s.rate = rate;
        const auto copy = [](const Layer& layer)
        {
            std::vector<Stereo> out(static_cast<size_t>(std::max(0, layer.length)));
            for (size_t i = 0; i < out.size(); ++i)
                out[i] = layer.samples[(static_cast<size_t>(layer.offset) + i) % layer.samples.size()];
            return out;
        };
        s.frozen = frozen && layers[0].length >= fftSize;
        if (s.frozen) s.source = copy(layers[0]);
        s.count = std::clamp(count, 0, 3);
        for (int k = 0; k < s.count; ++k)
        {
            const auto buffer = static_cast<size_t>(active[static_cast<size_t>(k)]);
            s.prints[static_cast<size_t>(k)] = copy(layers[buffer]);
            s.bends[static_cast<size_t>(k)] = printBends[buffer];
        }
        s.freezeRow = frozenLayer();
        if (s.freezeRow == 0 && !s.frozen) s.freezeRow = -1;
        s.loopLength = std::clamp(loopLength, 0, static_cast<int>(loop.size()));
        s.loop.assign(loop.begin(), loop.begin() + s.loopLength);
        return s;
    }

    // Audio thread (or before playback). Allocates nothing; resamples if the rate changed.
    void restore(const MachineState& s)
    {
        const ContentEdit edit(edits);
        load(s);
    }

    const std::atomic<uint32_t>& version() const noexcept { return edits; }
    bool liveSource() const noexcept { return !frozen && layers[0].length >= fftSize; }

    void seek() noexcept
    {
        lastMode = -1;
        seamRemaining = 0;
        routedTail = false;
    }

    // a print played straight, for using it as a sound of its own
    Stereo printSample(int row, int64_t position) const noexcept
    {
        if (row <= 0 || row > count) return {};
        const auto& layer = layers[static_cast<size_t>(active[static_cast<size_t>(row - 1)])];
        if (layer.length == 0) return {};
        return layer.read(static_cast<double>(position % layer.length));
    }

    void placeReader(float phase, float x, int solo = 0) noexcept
    {
        const auto row = std::clamp(solo, 0, count);
        const auto buffer = row == 0 ? 0 : active[static_cast<size_t>(row - 1)];
        const auto length = layers[static_cast<size_t>(buffer)].length;
        if (length == 0) return;
        const auto halfWindow = std::min(512, length / 4);
        const auto cycle = length - halfWindow;
        smoothedX = x;
        const auto position = std::clamp(static_cast<double>(phase) * length,
                                         static_cast<double>(halfWindow), length - 1.0);
        scan = position - halfWindow - cycle * x;
        shownRead = shownBase = phaseOf(position / length);
        shownLayer = row;
        shownSlice = std::min(15, static_cast<int>(shownRead * 16));
    }

    int frozenLayer() const noexcept
    {
        if (freezeBuffer == 0) return 0;
        for (int i = 0; i < count; ++i)
            if (active[static_cast<size_t>(i)] == freezeBuffer) return i + 1;
        return -1;
    }

    float printProgress() const noexcept
    {
        return printing && printLength > 0 ? static_cast<float>(recorded) / printLength : 0.0f;
    }

    MotionTrace motionTrace(double bpm) const noexcept
    {
        MotionTrace trace;
        trace.kept = loopLength > 0;
        const int length = trace.kept ? loopLength : static_cast<int>(std::round(96000.0 / bpm));
        const int start = trace.kept ? 0 : historyWrite - length;
        const auto& samples = trace.kept ? loop : history;
        for (int i = 0; i < tracePoints; ++i)
        {
            const int offset = i * (length - 1) / (tracePoints - 1);
            if (!trace.kept && length - offset > historySize) continue;
            trace.first = std::min(trace.first, i);
            trace.points[static_cast<size_t>(i)] = samples[wrap(start + offset, samples.size())];
        }
        trace.cursor = trace.kept ? static_cast<float>(loopPosition) / loopLength : 1.0f;
        return trace;
    }

    float printedBend(int row, int sector) const noexcept
    {
        if (row <= 0 || row > count) return 0;
        return printBends[static_cast<size_t>(active[static_cast<size_t>(row - 1)])][static_cast<size_t>(sector)];
    }

    int activePrintTap() const noexcept { return printedTail ? 3 : printTap; }

    void trigger(unsigned command, const Controls& c, double bpm)
    {
        if (command == 0) return;
        const ContentEdit edit(edits);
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
            freezeBuffer = 0;
            ++freezeEvent;
        }
        if (command & live)
        {
            frozen = false;
            printing = false;
            layers[0].length = 0;
            write = filled = 0;
            spectral.reset();
            diffusion.reset();
            freezeBuffer = -1;
        }
        if ((command & capture) && !frozen && filled >= fftSize)
        {
            auto& source = layers[0];
            source.length = std::min(filled, static_cast<int>(std::round(rate * 240 / bpm)));
            source.offset = (write + static_cast<int>(source.samples.size()) - source.length)
                            % static_cast<int>(source.samples.size());
            frozen = true;
            liveDrift = 0;
            resetReader(c.pad.x);
        }
        if ((command & freeze) && (frozen || liveSource()))
        {
            const auto selection = std::clamp(c.spectralSource, 0, count);
            const auto layer = selection == 0 ? 0 : active[static_cast<size_t>(selection - 1)];
            spectral.capture(layers[static_cast<size_t>(layer)], previousPad.x);
            if (layers[static_cast<size_t>(layer)].length >= fftSize)
            {
                freezeBuffer = layer;
                ++freezeEvent;
            }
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
        if ((command & print) && (frozen || liveSource()))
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
                printBends[static_cast<size_t>(spare)].fill(0);
                printedTail = c.printTail;
                printTap = c.printSource;
                printLength = std::min(static_cast<int>(layers[spare].samples.size()),
                                       static_cast<int>(std::round(rate * 240 / bpm)));
            }
        }
    }

    // Delete print row 1..count. The later prints move up so the generations stay in order.
    void deletePrint(int row) noexcept
    {
        if (row < 1 || row > count) return;
        const ContentEdit edit(edits);
        const auto freed = active[static_cast<size_t>(row - 1)];
        for (int k = row - 1; k < count - 1; ++k) active[static_cast<size_t>(k)] = active[static_cast<size_t>(k + 1)];
        active[static_cast<size_t>(count - 1)] = freed;
        --count;
        layers[static_cast<size_t>(freed)].length = 0;
        printBends[static_cast<size_t>(freed)].fill(0);
        if (freezeBuffer == freed) freezeBuffer = -1;
        lastMode = -1;
    }

    // A dropped file: row 0 becomes the held source, rows 1..3 replace that print or add the next one.
    // Audio thread; frames are already at this rate. Longer files are cut to the layer's 16 seconds.
    void loadSample(int row, const std::vector<Stereo>& frames, float x) noexcept
    {
        if (frames.size() < static_cast<size_t>(fftSize)) return;
        const ContentEdit edit(edits);
        row = std::clamp(row, 0, 3);
        int buffer = 0;
        if (row > 0)
        {
            if (row > count) row = count + 1;
            if (row > 3) return;
            if (row > count) ++count;
            buffer = active[static_cast<size_t>(row - 1)];
            if (printing && buffer == spare) printing = false;
            printBends[static_cast<size_t>(buffer)].fill(0);
        }
        auto& layer = layers[static_cast<size_t>(buffer)];
        const auto n = std::min(frames.size(), layer.samples.size());
        std::copy(frames.begin(), frames.begin() + static_cast<std::ptrdiff_t>(n), layer.samples.begin());
        layer.length = static_cast<int>(n);
        layer.offset = 0;
        if (freezeBuffer == buffer) freezeBuffer = -1;
        if (row == 0)
        {
            printing = false;
            frozen = true;
            liveDrift = 0;
            spectral.reset();
            diffusion.reset();
            resetReader(x);
        }
        lastMode = -1;
    }

    Stereo process(Stereo input, const Controls& c, double beat, double bpm = 120.0, bool running = true)
    {
        bool live = false;
        if (!frozen)
        {
            // Without a capture the source disc is the last bar of live input, rolling with it.
            auto& source = layers[0];
            const auto size = static_cast<int>(source.samples.size());
            source.samples[static_cast<size_t>(write)] = input;
            write = (write + 1) % size;
            filled = std::min(filled + 1, size);
            live = filled >= fftSize;
            source.length = live ? std::min(filled, std::max(fftSize, static_cast<int>(std::round(rate * 240 / bpm)))) : 0;
            source.offset = (write - source.length + size) % size;
        }

        const bool moved = std::abs(previousInput.x - c.pad.x) + std::abs(previousInput.y - c.pad.y) > 0.00005f;
        if (moved) motionHold = static_cast<int>(0.24 * rate);
        Move target {c.pad.x, c.pad.y, c.smear, c.link, c.rateShift};
        const auto takeoverTime = static_cast<int>(0.24 * rate);
        if (std::abs(previousInput.smear - c.smear) > 0.00005f) macroHold = takeoverTime;
        if (std::abs(previousInput.link - c.link) > 0.00005f) linkHold = takeoverTime;
        if (std::abs(previousInput.rateShift - c.rateShift) > 0.00005f) rateHold = takeoverTime;
        previousInput = target;
        if (running && loopLength > 0)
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
            if (running && loopLength > 0) loopPosition = (loopPosition + 1) % loopLength;
            history[static_cast<size_t>(historyWrite)] = previousInput;
            historyWrite = (historyWrite + 1) % static_cast<int>(history.size());
            historySize = std::min(historySize + 1, static_cast<int>(history.size()));
            previousPad = position;
            shownPad = position;
        }
        clock = (clock + 1) % std::max(1, static_cast<int>(std::round(rate / 100.0)));
        if (!frozen && !live)
        {
            // Too little input for a source yet: stay dry, and fade in once there is one.
            lastWet = input;
            wasRunning = false;
            runMix = 0;
            return input;
        }
        if (live) liveDrift += 1;

        const auto ramp = static_cast<float>(1.0 / std::max(1.0, rate * 0.008));
        if (!running)
        {
            wasRunning = false;
            runMix = std::max(0.0f, runMix - ramp);
            return input * (1 - runMix) + lastWet * runMix;
        }
        if (!wasRunning)
        {
            seek();
            runMix = 0;
        }
        wasRunning = true;
        runMix = std::min(1.0f, runMix + ramp);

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
        const auto solo = std::clamp(c.solo, 0, count);
        const auto buffer = solo == 0 ? 0 : active[static_cast<size_t>(solo - 1)];
        auto& source = layers[static_cast<size_t>(buffer)];
        const auto padSpeed = (position.y - 0.5f) * 4.0f;
        const auto speed = padSpeed * std::exp2(position.rateShift / 12.0f);
        shownBend = bend;
        shownSpeed = speed;
        shownBlend = blend;
        shownSmear = position.smear;
        const auto halfWindow = std::min(512, source.length / 4);
        const auto cycle = source.length - halfWindow;
        // A live window moves one sample per sample; read against it so speed 1 is real time.
        scan += speed - (live ? 1.0f : 0.0f);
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
        else
        {
            lastMode = 0;
            routedTail = false;
            shownLayer = solo;
            shownRead = phaseOf(head / source.length);
            shownBase = phaseOf((head - cycle * bend) / source.length);
            shownSlice = std::min(15, static_cast<int>(shownRead * 16));
            shownOverlap = 0;
        }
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
        const auto result = dry * (1.0f - 0.48f * position.smear) + tail * position.smear;

        if (printing)
        {
            auto printed = printedTail ? tail * position.smear : (printTap == 1 ? haze : (printTap == 2 ? reader : result));
            const auto sector = static_cast<size_t>(16LL * recorded / printLength);
            auto& depth = printBends[static_cast<size_t>(spare)][sector];
            const auto phase = shownRead - shownBase;
            const auto offset = phase - std::round(phase);
            if (std::abs(offset) > std::abs(depth)) depth = offset;
            layers[spare].samples[static_cast<size_t>(recorded++)] = printed;
            if (recorded == printLength)
            {
                const ContentEdit edit(edits);
                finishPrint();
            }
        }
        const auto monitor = solo > 0 ? reader : result;
        lastWet = {std::tanh(monitor.l), std::tanh(monitor.r)};
        return input * (1 - runMix) + lastWet * runMix;
    }

    Move shownPad;
    float shownRead = 0.5f, shownBase = 0.5f, shownBend = 0, shownSpeed = 0;
    float shownBlend = 0.5f, shownSmear = 0, shownOverlap = 0;
    unsigned freezeEvent = 0, tailEvent = 0;
    int shownLayer = 0, shownSlice = 0;
    bool frozen = false, printing = false;
    int count = 0, loopLength = 0;
    float follower() const { return std::min(1.0f, envelope * 5); }
    float tailColour() const { return diffusion.colour(); }
    bool tailHasSignal() const { return diffusion.hasSignal(); }
    bool hasSpectrum() const { return spectral.isReady(); }
    const std::array<float, 24>& spectrumBins() const noexcept { return spectral.displayBins(); }
    bool routedTail = false;

private:
    static float phaseOf(double turns) noexcept
    {
        const auto phase = static_cast<float>(turns - std::floor(turns));
        return std::min(phase, 0.99999994f);
    }

    static size_t wrap(int index, size_t size)
    {
        auto n = static_cast<int>(size);
        return static_cast<size_t>((index % n + n) % n);
    }

    void finishPrint()
    {
        const auto printedBuffer = static_cast<size_t>(spare);
        auto& layer = layers[printedBuffer];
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
        // A manually finished print still occupies one full turn.
        auto& depth = printBends[printedBuffer];
        const auto original = depth;
        for (size_t i = 0; i < depth.size(); ++i)
            depth[i] = original[i * static_cast<size_t>(recorded) / static_cast<size_t>(printLength)];
        printing = false;
        if (freezeBuffer == spare) freezeBuffer = -1;
        lastMode = -1;
    }

    void load(const MachineState& s)
    {
        printing = false;
        const auto ratio = s.rate > 0 ? rate / s.rate : 1.0;
        const auto fill = [&](Layer& layer, const std::vector<Stereo>& from)
        {
            layer.length = resampleInto(from, ratio, layer.samples);
            layer.offset = 0;
        };
        active = {1, 2, 3};
        spare = 4;
        count = std::clamp(s.count, 0, 3);
        for (int k = 0; k < count; ++k)
        {
            const auto buffer = static_cast<size_t>(active[static_cast<size_t>(k)]);
            fill(layers[buffer], s.prints[static_cast<size_t>(k)]);
            printBends[buffer] = s.bends[static_cast<size_t>(k)];
        }
        if (s.frozen && s.source.size() >= static_cast<size_t>(fftSize))
        {
            fill(layers[0], s.source);
            frozen = layers[0].length >= fftSize;
        }
        else frozen = false;
        if (!frozen)
        {
            layers[0].length = layers[0].offset = 0;
            write = filled = 0;
        }
        loopLength = std::min(static_cast<int>(s.loop.size()), static_cast<int>(loop.size()));
        std::copy(s.loop.begin(), s.loop.begin() + loopLength, loop.begin());
        loopPosition = 0;
        spectral.reset();
        diffusion.reset();
        freezeBuffer = -1;
        if (s.freezeRow >= 0 && s.freezeRow <= count)
        {
            const auto buffer = s.freezeRow == 0 ? 0 : active[static_cast<size_t>(s.freezeRow - 1)];
            const auto& layer = layers[static_cast<size_t>(buffer)];
            if (layer.length >= fftSize)
            {
                spectral.capture(layer, smoothedX);
                freezeBuffer = buffer;
                ++freezeEvent;
            }
        }
        resetReader(smoothedX);
    }

    void resetReader(float x)
    {
        scan = 0;
        smoothedX = x;
        shownRead = shownBase = x;
        shownLayer = 0;
        shownSlice = std::min(15, static_cast<int>(x * 16));
        shownBend = shownOverlap = 0;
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
        const auto solo = std::clamp(c.solo, 0, count);
        const auto change = lastMode != c.follow || step != lastStep || solo != lastSolo;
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
            routedTail = solo == 0 && c.tailPatch && count > 0 && diffusion.hasSignal()
                         && nextRoutingValue() < position.link;
            auto chosen = sequence;
            if (routedTail)
            {
                const auto tone = std::clamp((diffusion.colour() - 0.15f) / 0.65f, 0.0f, 1.0f);
                chosen = static_cast<int>(std::round(tone * count)) * 16 + sequence % 16;
            }
            if (c.follow == 2 && lastMode == 2 && chosen == shownLayer * 16 + shownSlice)
                chosen = (chosen / 16) * 16 + (chosen + 1) % 16;
            if (solo != 0) chosen = solo * 16 + chosen % 16;
            if (routedTail && chosen / 16 != sequence / 16) ++tailEvent;
            shownLayer = chosen / 16;
            shownSlice = chosen % 16;
            tailLayer = lastMode == c.follow && solo == lastSolo ? lastLayer : -1;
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
            const auto limitedOverlap = std::min(overlap, secondsPerStep * 0.95);
            seamTotal = seamRemaining = static_cast<int>(std::round(limitedOverlap * rate));
            shownOverlap = static_cast<float>(limitedOverlap / secondsPerStep);
            lastSolo = solo;
            liveDrift = 0;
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
        const auto unwarped = (shownSlice + sliceHead + offset) / 16.0;
        const auto warped = unwarped + bend * 5.0 / 16.0;
        const auto readPosition = warped * layer.length - (lastLayer == 0 ? liveDrift : 0.0);
        shownBase = phaseOf(unwarped);
        shownRead = phaseOf(warped);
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
    std::atomic<uint32_t> edits {0};
    double liveDrift = 0;
    std::array<std::array<float, 16>, 5> printBends {};
    int lastSolo = 0;
    std::vector<Stereo> demoAudio;
    std::array<int, 3> active {1, 2, 3};
    std::array<Move, 10000> history {}, loop {};
    Spectral spectral;
    Diffusion diffusion;
    Move previousPad, previousInput, previousPosition;
    Stereo seamAnchor, lastFollow, lastWet;
    float runMix = 1;
    bool wasRunning = true;
    int freezeBuffer = -1;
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

