#include "Machine.h"
#include <juce_audio_utils/juce_audio_utils.h>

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
        std::make_unique<Choice>(ParameterID{"morph", 1}, "Morph Mode", StringArray{"Patch", "Blend", "Smear"}, 0)
    };
}

class Processor final : public AudioProcessor
{
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                                                  .withOutput("Output", AudioChannelSet::stereo(), true))
    {
        for (size_t i = 0; i < ids.size(); ++i) values[i] = state.getRawParameterValue(ids[i]);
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
        controlMoved.fill(false);
        machine.prepare(sampleRate);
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
        double bpm = 120, beat = clock;
        if (auto* playhead = getPlayHead())
            if (auto pos = playhead->getPosition())
            {
                bpm = std::clamp(pos->getBpm().orFallback(120.0), 20.0, 400.0);
                if (pos->getIsPlaying()) beat = pos->getPpqPosition().orFallback(beat);
            }
        const auto beatAdvance = bpm / (60.0 * rate);
        std::array<float, 5> axes;
        for (size_t i = 0; i < axes.size(); ++i)
        {
            auto host = values[midiParameters[i]]->load();
            if (host != previousHost[i])
            {
                // A GUI gesture also releases its corresponding MIDI override below.
                controlMoved[i] = false;
                previousHost[i] = host;
            }
            axes[i] = controlMoved[i] ? midiValues[i] : host;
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
        machine.trigger(commands.exchange(0), c, bpm);
        auto slider = midi.begin();
        const auto end = midi.end();
        auto* left = audio.getWritePointer(0);
        auto* right = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : left;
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
                    }
                }
                if (event.isNoteOn())
                {
                    switch (event.getNoteNumber())
                    {
                        case 36: machine.trigger(machine.frozen ? freeze : capture, c, bpm); break;
                        case 37: machine.trigger(keep, c, bpm); break;
                        case 38: machine.trigger(print, c, bpm); break;
                        case 39: machine.trigger(live, c, bpm); break;
                        default: break;
                    }
                }
                ++slider;
            }
            auto output = machine.process({left[i], right[i]}, c, beat, bpm);
            if (left == right) left[i] = 0.5f * (output.l + output.r);
            else { left[i] = output.l; right[i] = output.r; }
            beat += beatAdvance;
        }
        midi.clear();
        clock = beat;
        shownX.store(machine.shownPad.x);
        shownY.store(machine.shownPad.y);
        shownLink.store(machine.shownPad.link);
        shownSmear.store(machine.shownPad.smear);
        shownRate.store(machine.shownPad.rateShift);
        shownLevel.store(c.tailPatch ? machine.tailColour() : machine.follower());
        routedTail.store(machine.routedTail);
        shownLayer.store(machine.shownLayer);
        shownSlice.store(machine.shownSlice);
        flags.store((machine.frozen ? 1 : 0) | (machine.loopLength > 0 ? 2 : 0)
                     | (machine.printing ? 4 : 0) | (machine.count << 3));
    }

    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    void getStateInformation(MemoryBlock& data) override
    {
        if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml, data);
    }
    void setStateInformation(const void* data, int bytes) override
    {
        if (auto xml = getXmlFromBinary(data, bytes))
            if (xml->hasTagName(state.state.getType())) state.replaceState(ValueTree::fromXml(*xml));
    }

    AudioProcessorValueTreeState state {*this, nullptr, "DVD_WARP", layout()};
    std::atomic<unsigned> commands {0}, releaseMidi {0};
    std::atomic<float> shownX {0.5f}, shownY {0.75f}, shownLink {0.48f}, shownLevel {0};
    std::atomic<float> shownSmear {0}, shownRate {0};
    std::atomic<bool> routedTail {false};
    std::atomic<int> flags {0}, shownLayer {0}, shownSlice {0};
    std::atomic<int> freezeLayer {0};

private:
    static constexpr std::array<const char*, 14> ids {"x", "y", "link", "blend", "seam", "follow",
                                                     "print", "memory", "align", "smear", "patch", "printTail",
                                                     "rateShift", "morph"};
    static constexpr std::array<size_t, 5> midiParameters {0, 1, 2, 9, 12};
    std::array<std::atomic<float>*, ids.size()> values {};
    std::array<float, 5> midiValues {}, previousHost {};
    std::array<bool, 5> controlMoved {};
    Machine machine;
    double rate = 48000, clock = 0;
};

#include "WarpEditor.h"

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }

