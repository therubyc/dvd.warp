#include "BinaryData.h"
#include "Machine.h"
#include "Gesture.h"
#include "Reel.h"
#include "Stretch.h"
#include "Presets.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <initializer_list>

namespace
{
using namespace juce;
using namespace warp;

AudioProcessorValueTreeState::ParameterLayout layout()
{
    using Float = AudioParameterFloat;
    using Choice = AudioParameterChoice;
    return {
        std::make_unique<Float>(ParameterID{"x", 1}, "Time", 0.0f, 1.0f, 0.5f),
        std::make_unique<Float>(ParameterID{"y", 1}, "Rate", 0.0f, 1.0f, 0.75f),
        std::make_unique<Float>(ParameterID{"link", 1}, "Interference", 0.0f, 1.0f, 0.48f),
        std::make_unique<Float>(ParameterID{"blend", 1}, "Monitor Blend", 0.0f, 1.0f, 0.5f),
        std::make_unique<Float>(ParameterID{"seam", 1}, "Slice Crossfade (ms)", 0.0f, 48.0f, 12.0f),
        std::make_unique<Choice>(ParameterID{"follow", 1}, "Follow Mode", StringArray{"Off", "Walk", "Skip"}, 0),
        std::make_unique<Choice>(ParameterID{"print", 1}, "Print Source", StringArray{"Mix", "Spectrum", "Reader"}, 0),
        std::make_unique<Choice>(ParameterID{"memory", 1}, "Motion Length", StringArray{"1 bar", "2 bars", "4 bars"}, 0),
        std::make_unique<AudioParameterBool>(ParameterID{"align", 1}, "Align Skip to Step", false),
        std::make_unique<Float>(ParameterID{"smear", 1}, "Smear", 0.0f, 1.0f, 0.0f),
        std::make_unique<Choice>(ParameterID{"patch", 1}, "Machine Patch", StringArray{"Spectrum to position", "Tail to layer"}, 0),
        std::make_unique<AudioParameterBool>(ParameterID{"printTail", 1}, "Print Tail Only", false),
        std::make_unique<Float>(ParameterID{"rateShift", 1}, "Live Rate (semitones)",
                                NormalisableRange<float>{-24.0f, 24.0f, 0.1f}, 0.0f),
        std::make_unique<Choice>(ParameterID{"morph", 1}, "Morph Mode", StringArray{"Patch", "Blend", "Smear"}, 0),
        // 0.5 morph: X moves every machine along its own depth, Y picks the generation the reader plays.
        std::make_unique<Float>(ParameterID{"morphX", 2}, "Morph X", 0.0f, 1.0f, 0.0f),
        std::make_unique<Float>(ParameterID{"morphY", 2}, "Morph Y", 0.0f, 1.0f, 0.0f),
        std::make_unique<Float>(ParameterID{"dPos", 2}, "Morph Depth Position", -1.0f, 1.0f, 0.30f),
        std::make_unique<Float>(ParameterID{"dRate", 2}, "Morph Depth Rate", -1.0f, 1.0f, -0.30f),
        std::make_unique<Float>(ParameterID{"dPitch", 2}, "Morph Depth Pitch", -1.0f, 1.0f, 0.25f),
        std::make_unique<Float>(ParameterID{"dSplice", 2}, "Morph Depth Splice", -1.0f, 1.0f, 0.45f),
        std::make_unique<Float>(ParameterID{"dFreeze", 2}, "Morph Depth Patch", -1.0f, 1.0f, 0.40f),
        std::make_unique<Float>(ParameterID{"dBlend", 2}, "Morph Depth Blend", -1.0f, 1.0f, 0.40f),
        std::make_unique<Float>(ParameterID{"dSmear", 2}, "Morph Depth Smear", -1.0f, 1.0f, 0.60f),
        // 0.6 overview: REEL and STRETCH next to WARP, each with its own input, level and morph amount.
        std::make_unique<Choice>(ParameterID{"reelIn", 3}, "Reel Input", StringArray{"In", "Warp", "P1", "P2", "P3", "Stretch"}, 0),
        std::make_unique<Choice>(ParameterID{"stretchIn", 3}, "Stretch Input", StringArray{"In", "Warp", "P1", "P2", "P3", "Reel"}, 1),
        std::make_unique<Float>(ParameterID{"lvWarp", 3}, "Warp Level", 0.0f, 1.0f, 1.0f),
        std::make_unique<Float>(ParameterID{"lvReel", 3}, "Reel Level", 0.0f, 1.0f, 0.0f),
        std::make_unique<Float>(ParameterID{"lvStretch", 3}, "Stretch Level", 0.0f, 1.0f, 0.0f),
        std::make_unique<Float>(ParameterID{"amWarp", 3}, "Morph Amount Warp", 0.0f, 1.0f, 1.0f),
        std::make_unique<Float>(ParameterID{"amReel", 3}, "Morph Amount Reel", 0.0f, 1.0f, 1.0f),
        std::make_unique<Float>(ParameterID{"amStretch", 3}, "Morph Amount Stretch", 0.0f, 1.0f, 1.0f),
        std::make_unique<Float>(ParameterID{"rGene", 3}, "Reel Gene Size", 0.0f, 1.0f, 0.55f),
        std::make_unique<Float>(ParameterID{"rSlide", 3}, "Reel Slide", 0.0f, 1.0f, 0.20f),
        std::make_unique<Float>(ParameterID{"rSpeed", 3}, "Reel Vari-Speed", 0.0f, 1.0f, 0.75f),
        std::make_unique<Float>(ParameterID{"rMorph", 3}, "Reel Morph", 0.0f, 1.0f, 0.25f),
        std::make_unique<Float>(ParameterID{"rOrg", 3}, "Reel Organize", 0.0f, 1.0f, 0.0f),
        std::make_unique<Float>(ParameterID{"rSos", 3}, "Reel Sound on Sound", 0.0f, 1.0f, 1.0f),
        std::make_unique<Float>(ParameterID{"drGene", 3}, "Morph Depth Gene", -1.0f, 1.0f, -0.40f),
        std::make_unique<Float>(ParameterID{"drSlide", 3}, "Morph Depth Slide", -1.0f, 1.0f, 0.55f),
        std::make_unique<Float>(ParameterID{"drSpeed", 3}, "Morph Depth Vari-Speed", -1.0f, 1.0f, -0.30f),
        std::make_unique<Float>(ParameterID{"drMorph", 3}, "Morph Depth Gene Morph", -1.0f, 1.0f, 0.60f),
        std::make_unique<Float>(ParameterID{"drOrg", 3}, "Morph Depth Organize", -1.0f, 1.0f, 0.80f),
        std::make_unique<Float>(ParameterID{"drSos", 3}, "Morph Depth SOS", -1.0f, 1.0f, 0.0f),
        std::make_unique<Float>(ParameterID{"sFactor", 3}, "Stretch Factor", 0.0f, 1.0f, 0.5f),
        std::make_unique<Float>(ParameterID{"sWindow", 3}, "Stretch Window", 0.0f, 1.0f, 0.6f),
        std::make_unique<Float>(ParameterID{"sSpread", 3}, "Stretch Spread", 0.0f, 1.0f, 0.5f),
        std::make_unique<AudioParameterBool>(ParameterID{"sHold", 3}, "Stretch Hold", false),
        std::make_unique<Float>(ParameterID{"dsFactor", 3}, "Morph Depth Stretch", -1.0f, 1.0f, 0.40f),
        std::make_unique<Float>(ParameterID{"dsWindow", 3}, "Morph Depth Window", -1.0f, 1.0f, 0.0f),
        std::make_unique<Float>(ParameterID{"dsSpread", 3}, "Morph Depth Spread", -1.0f, 1.0f, 0.30f),
        // 0.7: every machine has its own morph X. WARP keeps morphX (and Y for the generation).
        std::make_unique<Float>(ParameterID{"mxReel", 4}, "Reel Morph X", 0.0f, 1.0f, 0.0f),
        std::make_unique<Float>(ParameterID{"mxStretch", 4}, "Stretch Morph X", 0.0f, 1.0f, 0.0f)
    };
}

enum class Mo : size_t { reelIn, stretchIn, lvWarp, lvReel, lvStretch, amWarp, amReel, amStretch,
                         rGene, rSlide, rSpeed, rMorph, rOrg, rSos, drGene, drSlide, drSpeed, drMorph, drOrg, drSos,
                         sFactor, sWindow, sSpread, sHold, dsFactor, dsWindow, dsSpread, mxReel, mxStretch };
enum class Node : size_t { in, warp, reel, stretch, reelIn, stretchIn, out };
constexpr size_t nodeCount = 7;
enum : unsigned { reelRec = 64, reelSplice = 128, reelClear = 256, reelErase = 512 };

// Held audio (captured source, prints, kept motion, reel tape) travels in the plugin state after
// the parameter XML, so a bounce, a freeze or a reopened project still has what was captured.
constexpr int audioMagic = 0x41445644, audioVersion = 1;
constexpr size_t maxHeldFrames = 384000 * 64;

void writeFrames(MemoryOutputStream& out, const std::vector<Stereo>& frames)
{
    out.writeInt(static_cast<int>(frames.size()));
    out.write(frames.data(), frames.size() * sizeof(Stereo));
}

bool readFrames(MemoryInputStream& in, std::vector<Stereo>& frames)
{
    const auto n = in.readInt();
    if (n < 0 || static_cast<size_t>(n) > maxHeldFrames
        || in.getNumBytesRemaining() < static_cast<int64>(static_cast<size_t>(n) * sizeof(Stereo))) return false;
    frames.resize(static_cast<size_t>(n));
    return n == 0 || in.read(frames.data(), static_cast<int>(static_cast<size_t>(n) * sizeof(Stereo)))
                         == static_cast<int>(static_cast<size_t>(n) * sizeof(Stereo));
}

void writeHeld(MemoryBlock& block, const MachineState& m, const ReelState& r)
{
    static_assert(sizeof(Stereo) == 2 * sizeof(float) && sizeof(Move) == 5 * sizeof(float));
    MemoryOutputStream out(block, false);
    out.writeInt(audioMagic);
    out.writeInt(audioVersion);
    out.writeDouble(m.rate);
    out.writeBool(m.frozen);
    out.writeInt(m.count);
    out.writeInt(m.freezeRow);
    writeFrames(out, m.source);
    for (int k = 0; k < m.count; ++k)
    {
        writeFrames(out, m.prints[static_cast<size_t>(k)]);
        out.write(m.bends[static_cast<size_t>(k)].data(), sizeof(m.bends[0]));
    }
    out.writeInt(static_cast<int>(m.loop.size()));
    out.write(m.loop.data(), m.loop.size() * sizeof(Move));
    out.writeDouble(r.rate);
    writeFrames(out, r.tape);
    out.writeInt(static_cast<int>(r.splices.size()));
    for (const auto splice : r.splices) out.writeInt(splice);
}

bool readHeld(const void* data, size_t bytes, MachineState& m, ReelState& r)
{
    MemoryInputStream in(data, bytes, false);
    if (in.readInt() != audioMagic || in.readInt() != audioVersion) return false;
    m.rate = in.readDouble();
    m.frozen = in.readBool();
    m.count = in.readInt();
    m.freezeRow = in.readInt();
    if (!(m.rate > 1000 && m.rate < 1.0e6) || m.count < 0 || m.count > 3 || !readFrames(in, m.source)) return false;
    for (int k = 0; k < m.count; ++k)
    {
        if (!readFrames(in, m.prints[static_cast<size_t>(k)])) return false;
        if (in.read(m.bends[static_cast<size_t>(k)].data(), sizeof(m.bends[0])) != static_cast<int>(sizeof(m.bends[0]))) return false;
    }
    const auto moves = in.readInt();
    if (moves < 0 || moves > 10000 || in.getNumBytesRemaining() < static_cast<int64>(static_cast<size_t>(moves) * sizeof(Move))) return false;
    m.loop.resize(static_cast<size_t>(moves));
    if (moves > 0) in.read(m.loop.data(), static_cast<int>(static_cast<size_t>(moves) * sizeof(Move)));
    m.loopLength = moves;
    r.rate = in.readDouble();
    if (!(r.rate > 1000 && r.rate < 1.0e6) || !readFrames(in, r.tape)) return false;
    const auto splices = in.readInt();
    if (splices < 0 || splices > Reel::maxSplices) return false;
    r.splices.resize(static_cast<size_t>(splices));
    for (auto& splice : r.splices) splice = in.readInt();
    return true;
}

// Seqlock reader: copy while the audio thread runs, retry if it changed the held audio meanwhile.
template <typename State, typename Source>
bool copyConsistent(const Source& source, State& out, uint32_t& seen)
{
    for (int attempt = 0; attempt < 50; ++attempt)
    {
        const auto before = source.version().load(std::memory_order_acquire);
        if (before & 1u) { Thread::yield(); continue; }
        out = source.snapshot();
        std::atomic_thread_fence(std::memory_order_acquire);
        if (source.version().load(std::memory_order_relaxed) == before) { seen = before; return true; }
    }
    return false;
}

// The audio thread publishes bounded snapshots. FFT and drawing stay on the UI thread.
struct MonitorFrame
{
    static constexpr int fftOrder = 10, size = 1 << fftOrder;
    std::array<Stereo, size> input {}, output {};
};

class Processor final : public AudioProcessor
{
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                                                  .withOutput("Output", AudioChannelSet::stereo(), true))
    {
        for (size_t i = 0; i < ids.size(); ++i) values[i] = state.getRawParameterValue(ids[i]);
        for (size_t i = 0; i < moreIds.size(); ++i) more[i] = state.getRawParameterValue(moreIds[i]);
        for (auto& bin : spectrumBins) bin.store(0.0f, std::memory_order_relaxed);
        for (auto& disc : discBends)
            for (auto& sector : disc) sector.store(0.0f, std::memory_order_relaxed);
    }
    const String getName() const override { return "dvd.warp"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 16; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    void prepareToPlay(double sampleRate, int) override
    {
        const ScopedLock held(stateLock);
        rate = sampleRate;
        clock = 0;
        reel.prepare(sampleRate);
        stretch.prepare(sampleRate);
        hadHostBeat = wasPlaying = false;
        controlMoved.fill(false);
        machine.prepare(sampleRate);
        {
            const SpinLock::ScopedLockType pending(pendingLock);
            applyPending();
        }
        prepared = true;
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& buses) const override
    {
        return buses.getMainInputChannelSet() == buses.getMainOutputChannelSet()
               && (buses.getMainOutputChannelSet() == AudioChannelSet::stereo()
                   || buses.getMainOutputChannelSet() == AudioChannelSet::mono());
    }

    void processBlock(AudioBuffer<float>& audio, MidiBuffer& midi) override
    {
        ScopedNoDenormals noDenormals;
        if (pendingReady.load(std::memory_order_acquire))
        {
            const SpinLock::ScopedTryLockType pending(pendingLock);
            if (pending.isLocked()) applyPending();
        }
        const auto* playhead = getPlayHead();
        const auto host = wrapperType == wrapperType_Standalone || playhead == nullptr
            ? Optional<AudioPlayHead::PositionInfo>{} : playhead->getPosition();
        const auto ppq = host ? host->getPpqPosition() : Optional<double>{};
        const auto bpm = host ? std::clamp(host->getBpm().orFallback(120.0), 20.0, 400.0) : 120.0;
        const bool running = host ? host->getIsPlaying() && !hostHold.load() : localPlay.load();
        const double beatAdvance = running ? bpm / (60.0 * rate) : 0.0;
        double beat = running && ppq ? *ppq : clock;
        const double seekTolerance = std::max(1.0e-4, beatAdvance * 4);
        if (running && (!wasPlaying || (ppq && hadHostBeat && std::abs(beat - clock) > seekTolerance)))
            machine.seek();
        wasPlaying = running;
        hadHostBeat = running && static_cast<bool>(ppq);
        hasTransport.store(static_cast<bool>(host));
        playing.store(running);
        std::array<float, 5> axes;
        for (size_t i = 0; i < axes.size(); ++i)
        {
            const auto hostValue = values[midiParameters[i]]->load();
            if (hostValue != previousHost[i])
            {
                // A GUI gesture also releases its corresponding MIDI override below.
                controlMoved[i] = false;
                previousHost[i] = hostValue;
            }
            axes[i] = controlMoved[i] ? midiValues[i] : hostValue;
        }
        auto release = releaseMidi.exchange(0);
        for (size_t i = 0; i < axes.size(); ++i)
            if (release & (1u << i))
            {
                controlMoved[i] = false;
                axes[i] = values[midiParameters[i]]->load();
            }

        const auto followMode = roundToInt(values[5]->load());
        const auto follow = followMode == 2 && values[8]->load() > 0.5f ? 3 : followMode;
        Controls c {{axes[0], axes[1]}, axes[2], values[3]->load(), values[4]->load(),
                    follow, roundToInt(values[6]->load()),
                    1 << roundToInt(values[7]->load()), freezeLayer.load(), axes[3],
                    values[10]->load() > 0.5f, values[11]->load() > 0.5f, axes[4],
                    roundToInt(values[13]->load())};
        // Morph X offsets every base value by its own depth. The old morph mode is fixed to Patch.
        const auto queued = commands.exchange(0);
        const auto bars = 1 << roundToInt(values[7]->load());
        // KEEP loops the morph hand movement too; the deck keeps looping its own lanes as before.
        if (queued & keep) gesture.toggle(bars, bpm);
        if (queued & (demo | live)) gesture.release();
        const auto hand = gesture.process({values[14]->load(), values[15]->load()}, audio.getNumSamples(), rate, running);
        shownMorphX.store(hand.x);
        shownMorphY.store(hand.y);
        gestureState.store((gesture.kept() ? 1 : 0) | (gesture.takenOver() ? 2 : 0));
        gestureCursor.store(gesture.cursor());
        if (gesture.kept() && !gesturePathReady.load())
        {
            for (size_t k = 0; k < gesturePath.size(); ++k)
            {
                const auto pt = gesture.loopPoint(static_cast<float>(k) / gesturePath.size());
                gesturePath[k][0].store(pt.x);
                gesturePath[k][1].store(pt.y);
            }
            gesturePathReady.store(true);
        }
        if (!gesture.kept()) gesturePathReady.store(false);
        // morph is per machine: the hand (and KEEP) moves WARP, REEL and STRETCH have their own X
        const auto mx = hand.x;
        const auto rx = m(Mo::mxReel), sx = m(Mo::mxStretch);
        const auto bend = [&](Mo base, Mo depth, float x) { return jlimit(0.0f, 1.0f, m(base) + m(depth) * x); };
        if (const auto rows = deleteRows.exchange(0))
            for (int row = 3; row >= 1; --row)
                if (rows & (1u << row)) machine.deletePrint(row);
        if (dropReady.load(std::memory_order_acquire))
        {
            const SpinLock::ScopedTryLockType dropping(dropLock);
            if (dropping.isLocked())
            {
                if (dropTarget == 4) reel.loadTape(dropFrames);
                else
                {
                    machine.loadSample(dropTarget, dropFrames, values[0]->load());
                    if (dropTarget == 0) soloLayer.store(0);
                }
                dropReady.store(false, std::memory_order_release);
            }
        }
        // a preset fills an empty reel; a reel that already holds audio (recorded or dropped) stays
        if (const auto beats = reelRecBeats.exchange(0); beats > 0 && reel.recorded() == 0 && !reel.isRecording())
        {
            reel.setRecording(true);
            reelStopIn = static_cast<int64_t>(beats * 60.0 / bpm * rate);
        }
        if (reelStopIn > 0 && (reelStopIn -= audio.getNumSamples()) <= 0)
        {
            reelStopIn = 0;
            reel.setRecording(false);
        }
        if (queued & reelRec) { reelStopIn = 0; reel.setRecording(!reel.isRecording()); }
        if (queued & reelSplice) reel.addSplice();
        if (queued & reelClear) reel.clearSplices();
        if (queued & reelErase) reel.erase();
        const ReelControls rc {bend(Mo::rGene, Mo::drGene, rx), bend(Mo::rSlide, Mo::drSlide, rx),
                               bend(Mo::rSpeed, Mo::drSpeed, rx), bend(Mo::rMorph, Mo::drMorph, rx),
                               bend(Mo::rOrg, Mo::drOrg, rx), bend(Mo::rSos, Mo::drSos, rx)};
        const StretchControls sc {bend(Mo::sFactor, Mo::dsFactor, sx), bend(Mo::sWindow, Mo::dsWindow, sx),
                                  bend(Mo::sSpread, Mo::dsSpread, sx), m(Mo::sHold) > 0.5f};
        const auto reelIn = roundToInt(m(Mo::reelIn)), stretchIn = roundToInt(m(Mo::stretchIn));
        const auto lvWarp = m(Mo::lvWarp), lvReel = m(Mo::lvReel), lvStretch = m(Mo::lvStretch);
        const bool stretchOn = lvStretch > 0.0001f || reelIn == 5;
        shownReel = rc;
        shownStretch = sc;
        const auto morphed = [&]
        {
            c.pad.x = jlimit(0.0f, 1.0f, c.pad.x + values[16]->load() * mx);
            c.pad.y = jlimit(0.0f, 1.0f, c.pad.y + values[17]->load() * mx);
            c.rateShift = jlimit(-24.0f, 24.0f, c.rateShift + values[18]->load() * mx * 48.0f);
            c.link = jlimit(0.0f, 1.0f, c.link + values[20]->load() * mx);
            c.smear = jlimit(0.0f, 1.0f, c.smear + values[22]->load() * mx);
        };
        c.seam = jlimit(0.0f, 48.0f, c.seam + values[19]->load() * mx * 48.0f);
        c.blend = jlimit(0.0f, 1.0f, c.blend + values[21]->load() * mx);
        c.morphMode = 0;
        morphed();
        if (queued & (demo | live)) soloLayer.store(0);
        // An S button wins. Otherwise morph Y walks from the source to the newest print.
        c.solo = soloLayer.load() > 0 ? soloLayer.load()
                                       : roundToInt(hand.y * static_cast<float>(machine.count));
        shownSolo.store(c.solo);
        machine.trigger(queued, c, bpm);
        if (queued & (demo | live)) freezeLayer.store(0);
        const auto requestedPhase = manualPosition.exchange(-1.0f);
        if (requestedPhase >= 0 && c.follow == 0 && machine.frozen)
            machine.placeReader(requestedPhase, c.pad.x, c.solo);
        auto slider = midi.begin();
        const auto end = midi.end();
        auto* left = audio.getWritePointer(0);
        auto* right = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : left;
        const auto monitoring = monitorOpen.load(std::memory_order_relaxed);
        if (!monitoring) monitorSample = motionSamples = 0;
        std::array<float, nodeCount> peak {};
        const auto meter = [&](Node n, Stereo v) { auto& k = peak[static_cast<size_t>(n)]; k = std::max({k, std::abs(v.l), std::abs(v.r)}); };
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            while (slider != end && (*slider).samplePosition <= i)
            {
                auto event = (*slider).getMessage();
                if (event.isController())
                {
                    const auto n = event.getControllerNumber() - 16;
                    if (n >= 0 && n < static_cast<int>(axes.size()))
                    {
                        auto index = static_cast<size_t>(n);
                        const auto cc = event.getControllerValue();
                        const auto v = index == 4 ? (cc - 64) * (cc < 64 ? 24.0f / 64 : 24.0f / 63)
                                                  : cc / 127.0f;
                        midiValues[index] = axes[index] = v;
                        controlMoved[index] = true;
                        c.pad = {axes[0], axes[1]};
                        c.link = axes[2];
                        c.smear = axes[3];
                        c.rateShift = axes[4];
                        morphed();
                    }
                }
                if (event.isNoteOn())
                {
                    switch (event.getNoteNumber())
                    {
                        case 36: machine.trigger(machine.frozen ? freeze : capture, c, bpm); break;
                        case 37: machine.trigger(keep, c, bpm); gesture.toggle(bars, bpm); break;
                        case 38: machine.trigger(print, c, bpm); break;
                        case 39:
                            soloLayer.store(0);
                            c.solo = 0;
                            machine.trigger(live, c, bpm);
                            break;
                        default: break;
                    }
                }
                ++slider;
            }
            const Stereo input {left[i], right[i]};
            const auto warped = machine.process(input, c, beat, bpm, running);
            const auto pick = [&](int source, Stereo other)
            {
                if (source == 0) return input;
                if (source == 1) return warped;
                if (source <= 4) return machine.printSample(source - 1, printClock);
                return other;
            };
            const auto reelFeed = pick(reelIn, lastStretch);
            const auto reeled = reel.process(reelFeed, rc, running);
            const auto stretchFeed = pick(stretchIn, reeled);
            if (stretchOn) lastStretch = stretch.process(stretchFeed, sc);
            else lastStretch = {};
            ++printClock;
            const auto output = warped * lvWarp + reeled * lvReel + lastStretch * lvStretch;
            meter(Node::in, input);
            meter(Node::warp, warped);
            meter(Node::reel, reeled);
            meter(Node::stretch, lastStretch);
            meter(Node::reelIn, reelFeed);
            if (stretchOn) meter(Node::stretchIn, stretchFeed);
            meter(Node::out, output);
            if (left == right) left[i] = 0.5f * (output.l + output.r);
            else { left[i] = output.l; right[i] = output.r; }
            if (monitoring)
            {
                monitor.input[static_cast<size_t>(monitorSample)] = input;
                monitor.output[static_cast<size_t>(monitorSample++)] = {left[i], right[i]};
                if (monitorSample == MonitorFrame::size)
                {
                    if (const auto slot = monitorQueue.write(1); slot.blockSize1 != 0)
                        monitorFrames[static_cast<size_t>(slot.startIndex1)] = monitor;
                    monitorSample = 0;
                }
            }
            beat += beatAdvance;
        }
        if (monitoring)
        {
            motionSamples += audio.getNumSamples();
            if (motionSamples >= rate / 25)
            {
                if (const auto slot = motionQueue.write(1); slot.blockSize1 != 0)
                    motionFrames[static_cast<size_t>(slot.startIndex1)] = machine.motionTrace(bpm);
                motionSamples = 0;
            }
        }
        for (size_t n = 0; n < peak.size(); ++n) nodeLevel[n].store(peak[n], std::memory_order_relaxed);
        midi.clear();
        clock = beat;
        shownLink.store(machine.shownPad.link);
        shownSmear.store(machine.shownSmear);
        shownBlend.store(machine.shownBlend);
        readPosition.store(machine.shownRead);
        basePosition.store(machine.shownBase);
        readBend.store(machine.shownBend);
        readSpeed.store(machine.shownSpeed);
        sliceOverlap.store(machine.shownOverlap);
        printProgress.store(machine.printProgress());
        printTap.store(machine.activePrintTap());
        freezeOrigin.store(machine.frozenLayer());
        freezeEvent.store(machine.freezeEvent);
        tailEvent.store(machine.tailEvent);
        shownRate.store(machine.shownPad.rateShift);
        spectrumLevel.store(machine.follower());
        tailColour.store(machine.tailColour());
        tailSignal.store(machine.tailHasSignal());
        frozenSpectrum.store(machine.hasSpectrum());
        for (size_t i = 0; i < spectrumBins.size(); ++i)
            spectrumBins[i].store(machine.spectrumBins()[i], std::memory_order_relaxed);
        if (monitoring)
            for (size_t row = 0; row < discBends.size(); ++row)
                for (size_t sector = 0; sector < discBends[row].size(); ++sector)
                    discBends[row][sector].store(machine.printedBend(static_cast<int>(row + 1),
                        static_cast<int>(sector)), std::memory_order_relaxed);
        shownLayer.store(machine.shownLayer);
        shownSlice.store(machine.shownSlice);
        liveSource.store(machine.liveSource());
        flags.store((machine.frozen ? 1 : 0) | (machine.loopLength > 0 ? 2 : 0)
                     | (machine.printing ? 4 : 0) | (machine.count << 3));
    }

    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    void getStateInformation(MemoryBlock& data) override
    {
        if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml, data);
        else return;
        const ScopedLock held(stateLock);
        {
            // Loaded but not played yet: hand back exactly what was loaded.
            const SpinLock::ScopedLockType pending(pendingLock);
            if (pendingReady.load())
            {
                data.append(pendingBlob.getData(), pendingBlob.getSize());
                return;
            }
        }
        if (!prepared) return;
        const auto key = (static_cast<uint64>(machine.version().load()) << 32) | reel.version().load();
        if (key != cachedKey || reel.isRecording() || cachedHeld.isEmpty())
        {
            MachineState m;
            ReelState r;
            uint32_t mv = 0, rv = 0;
            if (copyConsistent(machine, m, mv) && copyConsistent(reel, r, rv))
            {
                cachedHeld.reset();
                writeHeld(cachedHeld, m, r);
                cachedKey = (static_cast<uint64>(mv) << 32) | rv;
            }
        }
        data.append(cachedHeld.getData(), cachedHeld.getSize());
    }
    void setStateInformation(const void* data, int bytes) override
    {
        if (auto xml = getXmlFromBinary(data, bytes))
            if (xml->hasTagName(state.state.getType())) state.replaceState(ValueTree::fromXml(*xml));
        if (bytes <= 8 || ByteOrder::littleEndianInt(data) != 0x21324356) return;
        const auto start = 9 + static_cast<size_t>(ByteOrder::littleEndianInt(addBytesToPointer(data, 4)));
        if (start >= static_cast<size_t>(bytes)) return; // a state from before 0.6.1: keep what is held
        const auto* held = addBytesToPointer(data, start);
        const auto size = static_cast<size_t>(bytes) - start;
        MachineState m;
        ReelState r;
        if (!readHeld(held, size, m, r)) return;
        const SpinLock::ScopedLockType pending(pendingLock);
        pendingMachine = std::move(m);
        pendingReel = std::move(r);
        pendingBlob.replaceAll(held, size);
        pendingReady.store(true, std::memory_order_release);
    }

    AudioProcessorValueTreeState state {*this, nullptr, "DVD_WARP", layout()};
    std::atomic<unsigned> commands {0}, releaseMidi {0};
    std::atomic<float> shownLink {0.48f}, spectrumLevel {0}, tailColour {0};
    std::array<std::atomic<float>, 24> spectrumBins {};
    std::atomic<bool> tailSignal {false}, frozenSpectrum {false};
    std::atomic<float> shownSmear {0}, shownRate {0}, shownBlend {0.5f};
    std::atomic<float> readPosition {0.5f}, basePosition {0.5f}, readBend {0}, readSpeed {0}, sliceOverlap {0};
    std::atomic<float> printProgress {0}, manualPosition {-1.0f};
    std::atomic<int> printTap {0}, freezeOrigin {-1};
    std::atomic<unsigned> freezeEvent {0}, tailEvent {0};
    std::atomic<bool> localPlay {false}, hostHold {false}, hasTransport {false}, playing {false};
    std::atomic<int> flags {0}, shownLayer {0}, shownSlice {0};
    std::atomic<int> freezeLayer {0}, soloLayer {0}, shownSolo {0}, gestureState {0};
    std::atomic<float> shownMorphX {0}, shownMorphY {0}, gestureCursor {0};
    std::array<std::array<std::atomic<float>, 2>, 64> gesturePath {};
    std::atomic<bool> gesturePathReady {false}, liveSource {false};
    // REEL and STRETCH live next to the warp machine; the editor only reads them for drawing
    Reel reel;
    Stretch stretch;
    ReelControls shownReel;
    StretchControls shownStretch;
    std::array<std::array<std::atomic<float>, 16>, 3> discBends {};
    std::atomic<bool> monitorOpen {false};
    std::atomic<unsigned> deleteRows {0};
    std::atomic<int> reelRecBeats {0};
    // A dropped file, already at the processor's rate: 0 source, 1-3 prints, 4 reel.
    void dropSample(int target, std::vector<Stereo>& frames)
    {
        const SpinLock::ScopedLockType dropping(dropLock);
        dropFrames.swap(frames); // the old buffer is freed by the caller, on the message thread
        dropTarget = target;
        dropReady.store(true, std::memory_order_release);
    }
    double currentRate() const noexcept { return rate; }
    // Message thread. Every parameter goes back to its default, then the preset sets its own.
    void applyPreset(int index)
    {
        const auto& list = presets();
        index = std::clamp(index, 0, static_cast<int>(list.size()) - 1);
        for (auto* any : getParameters())
            if (auto* prm = dynamic_cast<RangedAudioParameter*>(any))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost(prm->getDefaultValue());
                prm->endChangeGesture();
            }
        for (const auto& [id, v] : list[static_cast<size_t>(index)].values)
            if (auto* prm = state.getParameter(id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost(prm->convertTo0to1(v));
                prm->endChangeGesture();
            }
        if (const auto beats = list[static_cast<size_t>(index)].reelBeats; beats > 0) reelRecBeats.store(beats);
        state.state.setProperty("preset", index, nullptr);
    }
    int currentPreset() const { return static_cast<int>(state.state.getProperty("preset", 0)); }
    // peak of the last block at each point of the signal path, so the overview can show what flows where
    std::array<std::atomic<float>, nodeCount> nodeLevel {};
    std::array<MonitorFrame, 64> monitorFrames {};
    std::array<MotionTrace, 8> motionFrames {};
    AbstractFifo monitorQueue {static_cast<int>(monitorFrames.size())};
    AbstractFifo motionQueue {static_cast<int>(motionFrames.size())};

private:
    static constexpr std::array<const char*, 23> ids {"x", "y", "link", "blend", "seam", "follow",
                                                     "print", "memory", "align", "smear", "patch", "printTail",
                                                     "rateShift", "morph", "morphX", "morphY", "dPos", "dRate",
                                                     "dPitch", "dSplice", "dFreeze", "dBlend", "dSmear"};
    static constexpr std::array<const char*, 29> moreIds {"reelIn", "stretchIn", "lvWarp", "lvReel", "lvStretch",
        "amWarp", "amReel", "amStretch", "rGene", "rSlide", "rSpeed", "rMorph", "rOrg", "rSos", "drGene", "drSlide",
        "drSpeed", "drMorph", "drOrg", "drSos", "sFactor", "sWindow", "sSpread", "sHold", "dsFactor", "dsWindow", "dsSpread", "mxReel", "mxStretch"};
    std::array<std::atomic<float>*, moreIds.size()> more {};
    static constexpr std::array<size_t, 5> midiParameters {0, 1, 2, 9, 12};
    std::array<std::atomic<float>*, ids.size()> values {};
    std::array<float, 5> midiValues {}, previousHost {};
    std::array<bool, 5> controlMoved {};
    Machine machine;
    Gesture gesture;
    SpinLock dropLock;
    std::atomic<bool> dropReady {false};
    std::vector<Stereo> dropFrames;
    int dropTarget = 0;
    int64_t reelStopIn = 0;
    Stereo lastStretch;
    int64_t printClock = 0;
    float m(Mo id) const noexcept { return more[static_cast<size_t>(id)]->load(); }
    MonitorFrame monitor;
    // prepareToPlay and getStateInformation never overlap; the audio thread only try-locks pendingLock.
    CriticalSection stateLock;
    SpinLock pendingLock;
    std::atomic<bool> pendingReady {false};
    MachineState pendingMachine;
    ReelState pendingReel;
    MemoryBlock pendingBlob, cachedHeld;
    uint64 cachedKey = ~uint64 {};
    bool prepared = false;
    void applyPending()
    {
        if (!pendingReady.load(std::memory_order_acquire)) return;
        machine.restore(pendingMachine);
        reel.restore(pendingReel);
        pendingReady.store(false, std::memory_order_release);
    }
    int monitorSample = 0, motionSamples = 0;
    double rate = 48000, clock = 0;
    bool hadHostBeat = false, wasPlaying = false;
};

#include "WarpEditor.h"

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
// for the smoke test, which only sees the plugin through AudioProcessor
void warpApplyPreset(juce::AudioProcessor& plugin, int index)
{
    if (auto* processor = dynamic_cast<Processor*>(&plugin)) processor->applyPreset(index);
}

