#pragma once
#include "Engine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace warp
{
// REEL: a tape of up to a minute, cut into splices. Each splice is played back as a stream of
// windowed genes. Gene size, slide, vari-speed, morph, organize and sound on sound shape them.
struct ReelControls
{
    float gene = 0.55f, slide = 0.2f, speed = 0.75f, morph = 0.25f, organize = 0, sos = 1;
};

struct ReelState
{
    double rate = 0;
    std::vector<Stereo> tape;
    std::vector<int> splices;
};

class Reel
{
public:
    static constexpr int maxSplices = 32, voiceCount = 8;

    void prepare(double sampleRate)
    {
        // Kept across prepareToPlay, so a bounce or freeze still hears the recorded reel.
        ReelState kept;
        if (length > 0) kept = snapshot();
        const ContentEdit edit(edits);
        rate = sampleRate;
        tape.assign(static_cast<size_t>(sampleRate * 60), {});
        clear();
        if (!kept.tape.empty()) load(kept);
    }

    // Message thread only; pair it with version().
    ReelState snapshot() const
    {
        ReelState s;
        s.rate = rate;
        const auto used = std::clamp(length, 0, static_cast<int>(tape.size()));
        s.tape.assign(tape.begin(), tape.begin() + used);
        s.splices.assign(splices.begin(), splices.begin() + std::clamp(spliceCount, 1, maxSplices));
        return s;
    }

    void restore(const ReelState& s) noexcept
    {
        const ContentEdit edit(edits);
        load(s);
    }

    const std::atomic<uint32_t>& version() const noexcept { return edits; }

    void erase() noexcept
    {
        const ContentEdit edit(edits);
        clear();
    }

    // A dropped file becomes the reel, cut at its transients like a recording would be.
    void loadTape(const std::vector<Stereo>& frames) noexcept
    {
        const ContentEdit edit(edits);
        clear();
        length = static_cast<int>(std::min(frames.size(), tape.size()));
        std::copy(frames.begin(), frames.begin() + length, tape.begin());
        float env = 0, sl = 0;
        double since = 0;
        for (int i = 0; i < length; ++i)
        {
            const auto level = std::max(std::abs(tape[static_cast<size_t>(i)].l), std::abs(tape[static_cast<size_t>(i)].r));
            env = std::max(level, env * 0.999f);
            sl += (level - sl) * 0.0004f;
            if (++since > rate * 0.15 && env > 0.05f && env > sl * 4) { insertSplice(i); since = 0; }
        }
    }

    void clear() noexcept
    {
        length = recordHead = 0;
        recording = false;
        splices.fill(0);
        spliceCount = 1;
        for (auto& v : voices) v.active = false;
        countdown = 0;
    }
    void clearSplices() noexcept { const ContentEdit edit(edits); splices.fill(0); spliceCount = 1; }

    void setRecording(bool on) noexcept
    {
        if (on && !recording) { recordHead = length > 0 ? playHead() : 0; envelope = slow = 0; sinceCut = 0; }
        if (on != recording) { const ContentEdit edit(edits); recording = on; }
    }
    bool isRecording() const noexcept { return recording; }

    // a new splice where the gene is playing right now
    void addSplice() noexcept { if (length > 0) { const ContentEdit edit(edits); insertSplice(playHead()); } }

    Stereo process(Stereo in, const ReelControls& c, bool running) noexcept
    {
        if (recording) record(in, c);
        Stereo out {};
        if (length > rate * 0.02 && running)
        {
            if (--countdown <= 0) trigger(c);
            for (auto& v : voices)
            {
                if (!v.active) continue;
                const auto w = std::sin(3.14159265f * static_cast<float>(v.age) / v.duration);
                const auto s = readTape(v.position) * (w * w);
                out = out + Stereo {s.l * v.left, s.r * v.right};
                v.position += v.speed;
                if (++v.age >= v.duration) v.active = false;
            }
            out = out * gain;
        }
        shownHead = length > 0 ? static_cast<float>(lastPosition / length) : 0.0f;
        // SOS: right = only the reel, left = the live input as well
        return out * c.sos + in * (1.0f - c.sos);
    }

    int splice(float organize) const noexcept
    {
        return std::clamp(static_cast<int>(organize * spliceCount), 0, spliceCount - 1);
    }
    int spliceStart(int k) const noexcept { return splices[static_cast<size_t>(std::clamp(k, 0, spliceCount - 1))]; }
    int spliceEnd(int k) const noexcept { return k + 1 < spliceCount ? splices[static_cast<size_t>(k + 1)] : length; }
    int splicesUsed() const noexcept { return spliceCount; }
    int recorded() const noexcept { return length; }
    float head() const noexcept { return shownHead; }
    float recordPosition() const noexcept { return length > 0 ? static_cast<float>(recordHead) / length : 0.0f; }
    // amplitude of a stretch of tape, for drawing
    float peak(float from, float to) const noexcept
    {
        if (length == 0) return 0;
        const auto a = static_cast<int>(from * length), b = std::max(a + 1, static_cast<int>(to * length));
        float m = 0;
        const int step = std::max(1, (b - a) / 32);
        for (int i = a; i < b; i += step)
        {
            const auto& s = tape[static_cast<size_t>(std::clamp(i, 0, length - 1))];
            m = std::max(m, std::max(std::abs(s.l), std::abs(s.r)));
        }
        return m;
    }

private:
    struct Voice
    {
        bool active = false;
        double position = 0, speed = 1;
        int age = 0, duration = 1;
        float left = 1, right = 1;
    };

    void record(Stereo in, const ReelControls& c) noexcept
    {
        const auto size = static_cast<int>(tape.size());
        if (length < size && recordHead >= length)
        {
            // a fresh reel grows while recording, and cuts itself at transients
            tape[static_cast<size_t>(length)] = in;
            ++length;
            recordHead = length;
            const auto level = std::max(std::abs(in.l), std::abs(in.r));
            envelope = std::max(level, envelope * 0.999f);
            slow += (level - slow) * 0.0004f;
            ++sinceCut;
            if (envelope > 0.05f && envelope > slow * 4 && sinceCut > rate * 0.15) { insertSplice(length - 1); sinceCut = 0; }
            if (length == size) { const ContentEdit edit(edits); recording = false; }
            return;
        }
        // sound on sound over the existing reel: sos keeps the old tape, the rest is the new input
        auto& s = tape[static_cast<size_t>(recordHead % length)];
        s = s * c.sos + in * (1.0f - c.sos * 0.5f);
        recordHead = (recordHead + 1) % length;
    }

    void insertSplice(int position) noexcept
    {
        if (spliceCount >= maxSplices || position <= 0 || position >= length) return;
        for (int k = 0; k < spliceCount; ++k)
            if (std::abs(splices[static_cast<size_t>(k)] - position) < rate * 0.03) return;
        splices[static_cast<size_t>(spliceCount++)] = position;
        std::sort(splices.begin(), splices.begin() + spliceCount);
    }

    void load(const ReelState& s) noexcept
    {
        clear();
        const auto ratio = s.rate > 0 ? rate / s.rate : 1.0;
        length = resampleInto(s.tape, ratio, tape);
        spliceCount = 1;
        splices.fill(0);
        for (size_t k = 1; k < s.splices.size() && spliceCount < maxSplices; ++k)
        {
            const auto position = static_cast<int>(std::lround(s.splices[k] * ratio));
            if (position > 0 && position < length) splices[static_cast<size_t>(spliceCount++)] = position;
        }
    }

    int playHead() const noexcept { return std::clamp(static_cast<int>(lastPosition), 0, std::max(0, length - 1)); }

    Stereo readTape(double position) const noexcept
    {
        position -= std::floor(position / length) * length;
        const auto i = static_cast<int>(position);
        const auto f = static_cast<float>(position - i);
        return tape[static_cast<size_t>(i)] * (1 - f) + tape[static_cast<size_t>((i + 1) % length)] * f;
    }

    float random() noexcept
    {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 8) / 16777216.0f;
    }

    void trigger(const ReelControls& c) noexcept
    {
        const auto k = splice(c.organize);
        const auto a = spliceStart(k), b = spliceEnd(k);
        const auto span = std::max(64, b - a);
        const auto geneLength = std::max(rate * 0.012, static_cast<double>(span) * c.gene * c.gene);
        const auto start = a + (span - geneLength) * c.slide;
        // vari-speed: centre stops, left plays backwards, up to two times either way
        auto speed = (c.speed - 0.5) * 4.0;
        if (std::abs(speed) < 0.03) speed = 0.03;
        // morph: gaps, then overlap, then a scattered cloud
        const auto m = c.morph;
        const auto density = m < 0.3f ? 0.5f + m / 0.3f * 0.5f : m < 0.6f ? 1 + (m - 0.3f) / 0.3f : 2 + (m - 0.6f) / 0.4f * 2;
        const auto scatter = std::max(0.0f, (m - 0.6f) / 0.4f);
        auto pitch = 1.0;
        float pan = 0;
        if (scatter > 0)
        {
            static constexpr std::array<double, 5> steps {0.5, 0.75, 1.0, 1.5, 2.0};
            if (random() < scatter) pitch = steps[static_cast<size_t>(random() * 4.99f)];
            pan = (random() - 0.5f) * scatter;
        }
        const auto duration = std::max(64, static_cast<int>(geneLength / std::abs(speed)));
        for (auto& v : voices)
            if (!v.active)
            {
                v = {true, speed > 0 ? start : start + geneLength, speed * pitch, 0, duration,
                     std::sqrt(0.5f - pan), std::sqrt(0.5f + pan)};
                lastPosition = v.position;
                break;
            }
        countdown = std::max(32, static_cast<int>(duration / density));
        // 0.7: +6 dB makeup, the windowed genes sat far below the input level
        gain = 2.0f / std::sqrt(std::max(1.0f, density * 0.75f));
    }

    std::vector<Stereo> tape;
    std::atomic<uint32_t> edits {0};
    std::array<int, maxSplices> splices {};
    std::array<Voice, voiceCount> voices {};
    double rate = 48000, lastPosition = 0;
    int length = 0, recordHead = 0, spliceCount = 1, countdown = 0, sinceCut = 0;
    float envelope = 0, slow = 0, gain = 1, shownHead = 0;
    bool recording = false;
    uint32_t seed = 0x2545f491;
};
}
