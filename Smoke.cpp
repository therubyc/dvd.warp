#include "Machine.h"
#include "Gesture.h"
#include "Reel.h"
#include "Stretch.h"
#include "Presets.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>

using namespace warp;
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
void warpApplyPreset(juce::AudioProcessor&, int);

int main()
{
    Machine machine;
    constexpr double rate = 48000, bpm = 120;
    machine.prepare(rate);
    Controls controls;
    double beat = 0;
    bool finite = true;

    auto advance = [&](int frames, Stereo input)
    {
        double energy = 0;
        for (int i = 0; i < frames; ++i)
        {
            auto out = machine.process(input, controls, beat);
            finite = finite && std::isfinite(out.l) && std::isfinite(out.r)
                     && std::abs(out.l) <= 1 && std::abs(out.r) <= 1;
            energy += out.l * out.l + out.r * out.r;
            beat += bpm / (60 * rate);
        }
        return energy;
    };

    auto require = [](bool result, const char* name)
    {
        if (!result) std::cerr << "Failed: " << name << '\n';
        return result;
    };

    bool ok = require(advance(1000, {0.25f, -0.5f}) == 312.5, "dry until there is enough input for a source");
    {
        // Without CAPTURE the last bar of live input is the source, and the reader plays it.
        double wetEnergy = 0, difference = 0;
        for (int i = 0; i < 96000; ++i)
        {
            const auto v = 0.3f * std::sin(tau * static_cast<float>(i) * 330.0f / static_cast<float>(rate));
            const auto out = machine.process({v, v}, controls, beat);
            beat += bpm / (60 * rate);
            if (i < 48000) continue;
            wetEnergy += out.l * out.l;
            difference += (out.l - v) * (out.l - v);
        }
        ok &= require(machine.liveSource() && !machine.frozen, "live input is the source without capture");
        ok &= require(wetEnergy > 100 && difference > 100, "the reader warps live input before capture");
        machine.trigger(freeze, controls, bpm);
        ok &= require(machine.hasSpectrum(), "freeze works on the live source");
        machine.trigger(live, controls, bpm);
    }
    advance(2000, {0.25f, -0.5f});
    machine.trigger(capture, controls, bpm);
    ok &= require(machine.frozen, "capture from input");
    machine.trigger(live, controls, bpm);
    machine.trigger(demo, controls, bpm);
    controls.blend = 1;
    auto spectralEnergy = advance(48000, {});
    ok &= require(spectralEnergy > 10 && spectralEnergy < 20000, "spectral render with signal");
    controls.pad.x = 0.15f;
    advance(30000, {});
    controls.pad.x = 0.85f;
    advance(18000, {});
    machine.trigger(keep, controls, bpm);
    ok &= require(machine.loopLength == 200, "retrospective one-bar motion loop");
    {
        warp::Gesture hand;
        for (int t = 0; t < 300; ++t) hand.process({t / 300.0f, 1.0f - t / 300.0f}, 480, 48000, true);
        hand.toggle(1, 120);
        ok &= require(hand.kept(), "keep loops the morph hand movement");
        for (int t = 0; t < 30; ++t) hand.process({299 / 300.0f, 1.0f - 299 / 300.0f}, 480, 48000, true);
        const auto a2 = hand.process({299 / 300.0f, 1.0f - 299 / 300.0f}, 480, 48000, true);
        for (int t = 0; t < 50; ++t) hand.process({299 / 300.0f, 1.0f - 299 / 300.0f}, 480, 48000, true);
        const auto b2 = hand.process({299 / 300.0f, 1.0f - 299 / 300.0f}, 480, 48000, true);
        ok &= require(std::abs(a2.x - b2.x) > 0.1f, "kept morph gesture replays while the hand rests");
        const auto taken = hand.process({0.1f, 0.9f}, 480, 48000, true);
        ok &= require(std::abs(taken.x - 0.1f) < 1.0e-6f, "touching morph takes over the kept gesture");
        hand.toggle(1, 120);
        ok &= require(!hand.kept(), "second keep releases the gesture");
    }
    {
        warp::Reel reel;
        reel.prepare(48000);
        warp::ReelControls rc;
        reel.setRecording(true);
        for (int i = 0; i < 48000 * 2; ++i)
        {
            const auto burst = (i % 24000) < 6000 ? 0.5f * std::sin(i * 0.05f) : 0.0f;
            reel.process({burst, burst}, rc, true);
        }
        reel.setRecording(false);
        ok &= require(reel.recorded() == 96000, "reel records two seconds");
        ok &= require(reel.splicesUsed() >= 3, "reel cuts itself at transients");
        double energy = 0;
        for (int i = 0; i < 48000; ++i) { const auto o = reel.process({}, rc, true); energy += o.l * o.l; }
        ok &= require(energy > 1, "reel plays genes back");
        rc.organize = 0.99f;
        ok &= require(reel.splice(rc.organize) == reel.splicesUsed() - 1, "organize picks the last splice");
        const auto splicesBefore = reel.splicesUsed();
        reel.prepare(48000);
        ok &= require(reel.recorded() == 96000 && reel.splicesUsed() == splicesBefore, "prepare keeps the reel tape");
    }
    {
        warp::Stretch stretch;
        stretch.prepare(48000);
        warp::StretchControls sc;
        double energy = 0;
        for (int i = 0; i < 48000 * 3; ++i)
        {
            const auto v = 0.3f * std::sin(i * 0.03f);
            const auto o = stretch.process({v, v}, sc);
            if (i > 48000 * 2) energy += o.l * o.l;
        }
        ok &= require(energy > 10, "stretch turns input into a surface");
        sc.hold = true;
        energy = 0;
        for (int i = 0; i < 48000 * 2; ++i) { const auto o = stretch.process({}, sc); if (i > 48000) energy += o.l * o.l; }
        ok &= require(energy > 10, "stretch hold keeps sounding without input");
    }
    advance(12000, {});
    ok &= require(machine.shownPad.x < 0.8f, "recorded motion controls the reader");
    machine.trigger(keep, controls, bpm);
    ok &= require(machine.loopLength == 0, "stop the motion loop");

    controls.printSource = 1;
    machine.trigger(print, controls, bpm);
    advance(96000, {});
    ok &= require(!machine.printing && machine.count == 1, "commit first layer");
    controls.printSource = 2;
    machine.trigger(print, controls, bpm);
    advance(96000, {});
    ok &= require(machine.count == 2, "commit second layer");
    {
        // A host prepares again before every bounce: captured source and prints must survive.
        const auto before = machine.snapshot();
        machine.prepare(rate);
        const auto after = machine.snapshot();
        ok &= require(machine.frozen && machine.count == 2 && after.source.size() == before.source.size()
                          && after.prints[1].size() == before.prints[1].size()
                          && std::equal(before.prints[0].begin(), before.prints[0].end(), after.prints[0].begin(),
                                        [](Stereo a, Stereo b) { return a.l == b.l && a.r == b.r; }),
                      "prepare keeps the captured source and prints");
        machine.prepare(44100);
        ok &= require(machine.frozen && machine.count == 2
                          && std::abs(static_cast<double>(machine.snapshot().source.size()) - before.source.size() * 44100.0 / rate) < 2,
                      "a new sample rate resamples what is held");
        machine.prepare(rate);
    }

    controls.blend = 0;
    controls.follow = 1;
    controls.seam = 15;
    advance(2, {});
    auto layer = machine.shownLayer;
    auto slice = machine.shownSlice;
    ok &= require(advance(6000, {}) > 1, "Walk audible");
    ok &= require(machine.shownLayer == (layer + 1) % 3 && machine.shownSlice == (slice + 1) % 16,
                  "Walk advances both layer and slice");

    controls.follow = 2;
    advance(1, {});
    layer = machine.shownLayer;
    slice = machine.shownSlice;
    ok &= require(advance(6000, {}) > 1, "Skip audible");
    ok &= require(layer != machine.shownLayer || slice != machine.shownSlice, "Skip selects a different cell");
    controls.follow = 3;
    advance(6000, {});
    ok &= require(machine.shownSlice == (static_cast<int>(std::floor((beat - bpm / (60 * rate)) * 4 + 0.000001)) % 16),
                  "Aligned Skip keeps the source step");
    for (int i = 0; i < 3; ++i)
    {
        machine.trigger(print, controls, bpm);
        advance(96000, {});
    }
    ok &= require(machine.count == 3, "roll over the print slots while playing");
    ok &= require(finite, "bounded finite output");

    Diffusion diffusion;
    diffusion.prepare(rate);
    Stereo wet;
    double tailEnergy = 0;
    for (int i = 0; i < 22000; ++i)
    {
        wet = diffusion.process(i == 0 ? Stereo{1, 0} : Stereo{}, 1, 0.125);
        if (i > 7000) tailEnergy += wet.l * wet.l + wet.r * wet.r;
    }
    ok &= require(tailEnergy > 0.001 && tailEnergy < 2, "diffusion retains a bounded tail after an impulse");
    diffusion.reset();
    for (int i = 0; i < 22000; ++i)
    {
        wet = diffusion.process({}, 1, 0.125);
        ok &= wet.l == 0 && wet.r == 0;
    }
    auto measureColour = [&](double frequency, float amplitude)
    {
        diffusion.reset();
        for (int i = 0; i < 16000; ++i)
        {
            const auto v = amplitude * static_cast<float>(std::sin(tau * i * frequency / rate));
            diffusion.analyse({v, v});
        }
        return diffusion.colour();
    };
    const auto bright = measureColour(3500, 0.16f);
    const auto dark = measureColour(110, 0.16f);
    ok &= require(bright - dark > 0.55f && std::abs(bright - measureColour(3500, 0.08f)) < 0.001f,
                  "spectral routing distinguishes bands independently of level");

    machine.prepare(rate, false);
    Controls tailControls;
    tailControls.blend = 0;
    tailControls.smear = 0.85f;
    tailControls.link = 1;
    tailControls.rateShift = 7;
    tailControls.printTail = true;
    machine.trigger(demo, tailControls, bpm);
    machine.trigger(print, tailControls, bpm);
    double testBeat = 0;
    for (int i = 0; i < 96000; ++i)
    {
        machine.process({}, tailControls, testBeat, bpm);
        testBeat += bpm / (60 * rate);
    }
    ok &= require(machine.count == 1, "tail print created");
    tailControls.printTail = false;
    tailControls.tailPatch = true;
    tailControls.follow = 3;
    int patchedSamples = 0;
    for (int i = 0; i < 24000; ++i)
    {
        machine.process({}, tailControls, testBeat, bpm);
        patchedSamples += machine.routedTail ? 1 : 0;
        testBeat += bpm / (60 * rate);
    }
    ok &= require(patchedSamples > 18000 && machine.shownLayer == 0, "dark tail takes over aligned layer selection");
    machine.trigger(keep, tailControls, bpm);
    tailControls.smear = 0;
    tailControls.link = 0;
    tailControls.rateShift = 0;
    for (int i = 0; i < 24000; ++i)
    {
        machine.process({}, tailControls, testBeat, bpm);
        testBeat += bpm / (60 * rate);
    }
    ok &= require(machine.shownPad.smear > 0.8f && machine.shownPad.link > 0.95f,
                  "Keep replays both performance macros after touching them");
    ok &= require(machine.shownPad.rateShift > 6.9f, "Keep replays Live Rate independently");

    auto renderFollow = [&](int mode, Move target, int morphMode = 0)
    {
        Controls settings;
        settings.follow = mode;
        settings.blend = 0;
        settings.link = 0;
        settings.morphMode = morphMode;
        machine.prepare(rate, false);
        machine.trigger(demo, settings, bpm);
        std::vector<float> output(36000);
        for (size_t i = 0; i < output.size(); ++i)
        {
            if (i == 2000)
            {
                settings.pad = target;
                settings.link = target.link;
                settings.rateShift = target.rateShift;
            }
            output[i] = machine.process({}, settings, i * bpm / (60 * rate)).l;
        }
        return output;
    };
    auto audibleDifference = [](const auto& a, const auto& b)
    {
        double squaredDifference = 0;
        for (size_t i = 0; i < a.size(); ++i)
            squaredDifference += std::pow(a[i] - b[i], 2);
        return squaredDifference / a.size() > 0.001;
    };
    for (const int mode : {1, 2, 3})
    {
        auto reference = renderFollow(mode, {0.5f, 0.75f});
        ok &= require(audibleDifference(reference, renderFollow(mode, {0.96f, 0.75f})),
                      "Follow responds to a live X gesture");
        ok &= require(audibleDifference(reference, renderFollow(mode, {0.5f, 0.22f})),
                      "Follow responds to a live Y gesture");
        ok &= require(audibleDifference(reference, renderFollow(mode, {0.5f, 0.75f, 0, 0.48f, 12})),
                      "Live Rate changes the audio while following the step clock");
    }
    const auto dryMorph = renderFollow(3, {0.5f, 0.75f, 0, 0});
    ok &= require(audibleDifference(dryMorph, renderFollow(3, {0.5f, 0.75f, 0, 1}, 1)),
                  "Blend mode sweeps from the Reader to the spectrum");
    ok &= require(audibleDifference(dryMorph, renderFollow(3, {0.5f, 0.75f, 0, 1}, 2)),
                  "Smear mode sweeps from dry to a diffused overlap");


    machine.prepare(rate, false);
    Controls stoppedControls;
    stoppedControls.follow = 1;
    machine.trigger(demo | print, stoppedControls, bpm);
    for (int i = 0; i < 9000; ++i)
        machine.process({}, stoppedControls, i * bpm / (60 * rate));
    const auto stoppedAt = machine.shownRead;
    const auto pausedSlice = machine.shownSlice;
    const auto pausedProgress = machine.printProgress();
    for (int i = 0; i < 1200; ++i)
        machine.process({0.18f, -0.07f}, stoppedControls, 20.0, bpm, false);
    const auto dryWhenPaused = machine.process({0.18f, -0.07f}, stoppedControls, 20.0, bpm, false);
    ok &= require(machine.shownRead == stoppedAt && machine.shownSlice == pausedSlice
                      && machine.printProgress() == pausedProgress,
                  "pausing holds reader, Follow step and print");
    ok &= require(dryWhenPaused.l == 0.18f && dryWhenPaused.r == -0.07f,
                  "paused wet output returns to dry input after the ramp");
    machine.process({}, stoppedControls, 3.25, bpm, true);
    ok &= require(machine.shownSlice == 13 && machine.printProgress() > pausedProgress,
                  "resume takes the host's sixteenth and continues the print");

    // A selected print is the only layer visited, even when Walk is running.
    machine.trigger(print, stoppedControls, bpm);
    stoppedControls.solo = 1;
    auto soloRead = false;
    auto soloOnly = true;
    for (int i = 0; i < 32; ++i)
    {
        machine.process({}, stoppedControls, 4.0 + i * 0.25, bpm, true);
        soloOnly &= machine.shownLayer == 1;
        soloRead |= machine.shownSlice == 15;
    }
    ok &= require(soloOnly && soloRead, "solo print retains the host sixteenth and stays on the selected layer");
    stoppedControls.follow = 0;
    machine.placeReader(0.35f, stoppedControls.pad.x, stoppedControls.solo);
    machine.process({}, stoppedControls, 12.0, bpm, true);
    ok &= require(machine.shownLayer == 1 && std::abs(machine.shownRead - 0.35f) < 0.1f,
                  "solo print can be scrubbed in free mode");
    const auto motionView = machine.motionTrace(bpm);
    ok &= require(motionView.first < tracePoints && motionView.cursor >= 0.0f && motionView.cursor <= 1.0f,
                  "motion view exposes captured history and its cursor");

    {
        // 0.7: a dropped file becomes the source or a print, and prints can be deleted
        // on the heap: two machines on the stack overflow Windows' 1 MB main thread stack
        auto owned = std::make_unique<Machine>();
        auto& m = *owned;
        m.prepare(rate, false);
        std::vector<Stereo> tone(48000), other(24000);
        for (size_t i = 0; i < tone.size(); ++i) tone[i] = Stereo {0.2f, 0.2f} * std::sin(tau * static_cast<float>(i) * 220.0f / 48000.0f);
        for (size_t i = 0; i < other.size(); ++i) other[i] = Stereo {0.3f, -0.3f} * std::sin(tau * static_cast<float>(i) * 330.0f / 48000.0f);
        m.loadSample(0, tone, 0.5f);
        ok &= require(m.frozen && m.snapshot().source.size() == tone.size(), "a dropped file becomes the held source");
        m.loadSample(1, other, 0.5f);
        m.loadSample(3, tone, 0.5f);
        ok &= require(m.count == 2, "a drop past the last print adds the next one");
        m.deletePrint(1);
        const auto after = m.snapshot();
        ok &= require(m.count == 1 && after.prints[0].size() == tone.size(), "deleting P1 moves P2 up");
        m.deletePrint(1);
        ok &= require(m.count == 0 && m.printSample(1, 0).l == 0.0f, "all prints can be deleted");
        Controls cc;
        bool fine = true;
        for (int i = 0; i < 4800; ++i) { const auto o = m.process({}, cc, i / 400.0, bpm, true); fine &= std::isfinite(o.l); }
        ok &= require(fine, "the machine plays a dropped source");
        auto ownedReel = std::make_unique<Reel>();
        auto& r = *ownedReel;
        r.prepare(rate);
        std::vector<Stereo> hits(96000);
        for (size_t i = 0; i < hits.size(); ++i)
            hits[i] = Stereo {1, 1} * (0.6f * std::exp(-static_cast<float>(i % 12000) / 800.0f) * std::sin(static_cast<float>(i) * 0.05f));
        r.loadTape(hits);
        ok &= require(r.recorded() == 96000 && r.splicesUsed() >= 4, "a dropped file becomes the reel, cut at its hits");
    }

    struct TestPlayHead final : juce::AudioPlayHead
    {
        juce::Optional<PositionInfo> getPosition() const override { return position; }
        PositionInfo position;
    } testPlayHead;
    testPlayHead.position.setBpm(bpm);
    testPlayHead.position.setIsPlaying(true);

    juce::ScopedJuceInitialiser_GUI initialise;
    std::unique_ptr<juce::AudioProcessor> plugin(createPluginFilter());
    plugin->setPlayHead(&testPlayHead);
    plugin->prepareToPlay(rate, 128);
    juce::AudioBuffer<float> block(2, 128);
    juce::MidiBuffer midi;
    double outputPeak = 0;
    for (int n = 0; n < 128; ++n)
    {
        for (int i = 0; i < block.getNumSamples(); ++i)
        {
            const auto v = 0.3f * std::sin(tau * (n * 128 + i) * 220 / rate);
            block.setSample(0, i, static_cast<float>(n < 32 ? v : 0));
            block.setSample(1, i, static_cast<float>(n < 32 ? v : 0));
        }
        testPlayHead.position.setPpqPosition(n * 128 * bpm / (60 * rate));
        if (n == 32 || n == 33) midi.addEvent(juce::MidiMessage::noteOn(1, 36, 1.0f), 0);
        if (n == 34) midi.addEvent(juce::MidiMessage::controllerEvent(1, 16, 95), 64);
        plugin->processBlock(block, midi);
        if (n > 40) outputPeak = std::max(outputPeak, static_cast<double>(block.getMagnitude(0, 128)));
    }
    ok &= require(outputPeak > 0.03, "plugin MIDI capture and playback after input stops");
    testPlayHead.position.setIsPlaying(false);
    for (int n = 0; n < 8; ++n)
    {
        block.clear();
        plugin->processBlock(block, midi);
    }
    ok &= require(block.getMagnitude(0, 128) < 1.0e-6f, "host stop silences generated playback");
    testPlayHead.position.setIsPlaying(true);
    testPlayHead.position.setPpqPosition(8.0);
    for (int n = 0; n < 8; ++n)
    {
        testPlayHead.position.setPpqPosition(8.0 + n * 128 * bpm / (60 * rate));
        block.clear();
        plugin->processBlock(block, midi);
    }
    ok &= require(block.getMagnitude(0, 128) > 0.01f, "host play restores processing after a seek");
    auto renderSilence = [&](juce::AudioProcessor& target, double startBeat)
    {
        float peak = 0;
        for (int n = 0; n < 200; ++n)
        {
            testPlayHead.position.setPpqPosition(startBeat + n * 128 * bpm / (60 * rate));
            block.clear();
            target.processBlock(block, midi);
            if (n > 20) peak = std::max(peak, block.getMagnitude(0, 128));
        }
        return peak;
    };
    // A bounce: the host prepares again and renders with no input. The capture must still sound.
    plugin->prepareToPlay(rate, 512);
    ok &= require(renderSilence(*plugin, 0.0) > 0.01f, "bounce after prepare still plays the capture");
    ok &= require(renderSilence(*plugin, 0.0) > 0.01f, "the capture is still there after the bounce");
    juce::MemoryBlock state;
    plugin->getStateInformation(state);
    ok &= require(state.getSize() > 4096 * sizeof(Stereo), "plugin state carries the held audio");
    for (const double reloadRate : {rate, 44100.0})
    {
        // A host that renders in a fresh instance (or a reopened project) loads the state first.
        std::unique_ptr<juce::AudioProcessor> reloaded(createPluginFilter());
        reloaded->setPlayHead(&testPlayHead);
        reloaded->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        juce::MemoryBlock unplayed;
        reloaded->getStateInformation(unplayed);
        ok &= require(unplayed == state, "a loaded state is saved unchanged before playback");
        reloaded->prepareToPlay(reloadRate, 128);
        ok &= require(renderSilence(*reloaded, 0.0) > 0.01f, "a reloaded instance plays the saved capture");
    }
    {
        // every factory preset keeps the output finite and below clipping on a loud input
        for (int k = 0; k < static_cast<int>(warp::presets().size()); ++k)
        {
            warpApplyPreset(*plugin, k);
            float peak = 0;
            bool finiteOut = true;
            for (int n = 0; n < 400; ++n)
            {
                testPlayHead.position.setPpqPosition(n * 128 * bpm / (60 * rate));
                for (int i = 0; i < 128; ++i)
                {
                    const auto v = 0.8f * std::sin(tau * (n * 128 + i) * 110 / static_cast<float>(rate)) * ((n / 20) % 2 ? 1.0f : 0.2f);
                    block.setSample(0, i, v);
                    block.setSample(1, i, v);
                }
                plugin->processBlock(block, midi);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 128; ++i) finiteOut &= std::isfinite(block.getSample(c, i));
                peak = std::max(peak, block.getMagnitude(0, 128));
            }
            ok &= require(finiteOut && peak < 4.0f, warp::presets()[static_cast<size_t>(k)].name);
        }
        warpApplyPreset(*plugin, 0);
    }
    if (auto* editor = plugin->createEditorIfNeeded())
    {
        std::unique_ptr<juce::AudioProcessorEditor> ownedEditor(editor);
        ok &= require(editor->getWidth() > 0 && editor->getHeight() > 0, "plugin editor layout");
    }
    else ok &= require(false, "plugin editor created");
    return ok ? 0 : 1;
}

