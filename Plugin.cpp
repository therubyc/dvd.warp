#include "BinaryData.h"
#include "Machine.h"
#include "Gesture.h"
#include "Reel.h"
#include "Stretch.h"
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
        std::make_unique<Float>(ParameterID{"dsSpread", 3}, "Morph Depth Spread", -1.0f, 1.0f, 0.30f)
    };
}

enum class Mo : size_t { reelIn, stretchIn, lvWarp, lvReel, lvStretch, amWarp, amReel, amStretch,
                         rGene, rSlide, rSpeed, rMorph, rOrg, rSos, drGene, drSlide, drSpeed, drMorph, drOrg, drSos,
                         sFactor, sWindow, sSpread, sHold, dsFactor, dsWindow, dsSpread };
enum : unsigned { reelRec = 64, reelSplice = 128, reelClear = 256, reelErase = 512 };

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
        rate = sampleRate;
        clock = 0;
        hadHostBeat = wasPlaying = false;
        controlMoved.fill(false);
        {
            const SpinLock::ScopedLockType lock(audioLock);
            machine.prepare(sampleRate);
            reel.prepare(sampleRate);
            stretch.prepare(sampleRate);
            if (pending != nullptr)
            {
                machine.restore(pending->deck);
                reel.restore(pending->tape);
                pending.reset();
            }
            prepared = true;
        }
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
        const SpinLock::ScopedTryLockType lock(audioLock);
        if (!lock.isLocked()) { audio.clear(); return; }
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
        const auto mx = hand.x * m(Mo::amWarp);
        const auto rx = hand.x * m(Mo::amReel), sx = hand.x * m(Mo::amStretch);
        const auto bend = [&](Mo base, Mo depth, float x) { return jlimit(0.0f, 1.0f, m(base) + m(depth) * x); };
        if (queued & reelRec) reel.setRecording(!reel.isRecording());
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
            const auto reeled = reel.process(pick(reelIn, lastStretch), rc, running);
            if (stretchOn) lastStretch = stretch.process(pick(stretchIn, reeled), sc);
            else lastStretch = {};
            ++printClock;
            const auto output = warped * lvWarp + reeled * lvReel + lastStretch * lvStretch;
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
        flags.store((machine.frozen ? 1 : 0) | (machine.loopLength > 0 ? 2 : 0)
                     | (machine.printing ? 4 : 0) | (machine.count << 3));
    }

    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    // Session state = parameters (as before) followed by the captured and printed audio and the reel,
    // so a saved set or a bounce finds the discs where they were.
    void getStateInformation(MemoryBlock& data) override
    {
        if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml, data);
        DeckSnapshot deck;
        Reel::Snapshot tape;
        {
            const SpinLock::ScopedLockType lock(audioLock);
            deck = machine.snapshot();
            tape = reel.snapshot();
        }
        if (deck.empty() && tape.tape.empty()) return;
        MemoryOutputStream out(data, true);
        const auto xmlBytes = static_cast<int64>(data.getSize());
        MemoryBlock packed;
        {
            MemoryOutputStream raw(packed, false);
            GZIPCompressorOutputStream zip(raw, 6);
            const auto writeAudio = [&](const std::vector<Stereo>& audio)
            {
                zip.writeInt(static_cast<int>(audio.size()));
                for (const auto& v : audio)
                {
                    zip.writeShort(static_cast<short>(jlimit(-32767.0f, 32767.0f, v.l * 32767.0f)));
                    zip.writeShort(static_cast<short>(jlimit(-32767.0f, 32767.0f, v.r * 32767.0f)));
                }
            };
            zip.writeDouble(deck.rate);
            zip.writeBool(deck.frozen);
            zip.writeInt(deck.count);
            zip.writeInt(deck.spare);
            zip.writeInt(deck.freezeBuffer);
            for (auto a : deck.active) zip.writeInt(a);
            for (const auto& b : deck.bends) for (auto v : b) zip.writeFloat(v);
            for (const auto& layer : deck.layers) writeAudio(layer);
            zip.writeDouble(tape.rate);
            zip.writeInt(static_cast<int>(tape.splices.size()));
            for (auto k : tape.splices) zip.writeInt(k);
            writeAudio(tape.tape);
            zip.flush();
        }
        out.write("DVWA", 4);
        out.writeInt64(xmlBytes);
        out.writeInt(1);
        out.writeInt64(static_cast<int64>(packed.getSize()));
        out.write(packed.getData(), packed.getSize());
    }
    void setStateInformation(const void* data, int bytes) override
    {
        if (auto xml = getXmlFromBinary(data, bytes))
            if (xml->hasTagName(state.state.getType())) state.replaceState(ValueTree::fromXml(*xml));
        // the audio block sits after the parameter block; older sessions simply end here
        const auto* base = static_cast<const char*>(data);
        int64 at = -1;
        for (int64 i = 8; i + 24 <= bytes; ++i)
            if (std::memcmp(base + i, "DVWA", 4) == 0) { at = i; break; }
        if (at < 0) return;
        MemoryInputStream header(base + at + 4, static_cast<size_t>(bytes - at - 4), false);
        header.readInt64();
        if (header.readInt() != 1) return;
        const auto size = header.readInt64();
        if (size <= 0 || at + 24 + size > bytes) return;
        MemoryInputStream raw(base + at + 24, static_cast<size_t>(size), false);
        GZIPDecompressorInputStream zip(raw);
        const auto readAudio = [&](std::vector<Stereo>& audio)
        {
            const auto n = zip.readInt();
            if (n <= 0 || n > 48000 * 8 * 120) return;
            audio.resize(static_cast<size_t>(n));
            for (auto& v : audio)
            {
                v.l = zip.readShort() / 32767.0f;
                v.r = zip.readShort() / 32767.0f;
            }
        };
        auto loaded = std::make_unique<Loaded>();
        auto& deck = loaded->deck;
        deck.rate = zip.readDouble();
        deck.frozen = zip.readBool();
        deck.count = zip.readInt();
        deck.spare = zip.readInt();
        deck.freezeBuffer = zip.readInt();
        for (auto& a : deck.active) a = std::clamp(zip.readInt(), 0, 4);
        for (auto& b : deck.bends) for (auto& v : b) v = zip.readFloat();
        for (auto& layer : deck.layers) readAudio(layer);
        auto& tape = loaded->tape;
        tape.rate = zip.readDouble();
        const auto splices = std::clamp(zip.readInt(), 0, Reel::maxSplices);
        for (int k = 0; k < splices; ++k) tape.splices.push_back(zip.readInt());
        readAudio(tape.tape);
        if (prepared)
        {
            const SpinLock::ScopedLockType lock(audioLock);
            machine.restore(deck);
            reel.restore(tape);
        }
        else pending = std::move(loaded);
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
    std::atomic<bool> gesturePathReady {false};
    // REEL and STRETCH live next to the warp machine; the editor only reads them for drawing
    Reel reel;
    Stretch stretch;
    ReelControls shownReel;
    StretchControls shownStretch;
    std::array<std::array<std::atomic<float>, 16>, 3> discBends {};
    std::atomic<bool> monitorOpen {false};
    std::array<MonitorFrame, 64> monitorFrames {};
    std::array<MotionTrace, 8> motionFrames {};
    AbstractFifo monitorQueue {static_cast<int>(monitorFrames.size())};
    AbstractFifo motionQueue {static_cast<int>(motionFrames.size())};

private:
    static constexpr std::array<const char*, 23> ids {"x", "y", "link", "blend", "seam", "follow",
                                                     "print", "memory", "align", "smear", "patch", "printTail",
                                                     "rateShift", "morph", "morphX", "morphY", "dPos", "dRate",
                                                     "dPitch", "dSplice", "dFreeze", "dBlend", "dSmear"};
    static constexpr std::array<const char*, 27> moreIds {"reelIn", "stretchIn", "lvWarp", "lvReel", "lvStretch",
        "amWarp", "amReel", "amStretch", "rGene", "rSlide", "rSpeed", "rMorph", "rOrg", "rSos", "drGene", "drSlide",
        "drSpeed", "drMorph", "drOrg", "drSos", "sFactor", "sWindow", "sSpread", "sHold", "dsFactor", "dsWindow", "dsSpread"};
    std::array<std::atomic<float>*, moreIds.size()> more {};
    static constexpr std::array<size_t, 5> midiParameters {0, 1, 2, 9, 12};
    std::array<std::atomic<float>*, ids.size()> values {};
    std::array<float, 5> midiValues {}, previousHost {};
    std::array<bool, 5> controlMoved {};
    Machine machine;
    Gesture gesture;
    struct Loaded { DeckSnapshot deck; Reel::Snapshot tape; };
    std::unique_ptr<Loaded> pending;
    SpinLock audioLock;
    bool prepared = false;
    Stereo lastStretch;
    int64_t printClock = 0;
    float m(Mo id) const noexcept { return more[static_cast<size_t>(id)]->load(); }
    MonitorFrame monitor;
    int monitorSample = 0, motionSamples = 0;
    double rate = 48000, clock = 0;
    bool hadHostBeat = false, wasPlaying = false;
};

#include "WarpEditor.h"

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }

