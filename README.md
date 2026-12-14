# dvd.warp · Prototype 0.7.0


## 0.7: presets, dropped samples, morph per machine

- **Presets**: the bar at the bottom. `<` and `>` step through them, the name opens the list. Each preset is written for one sound goal, see [docs/presets.md](docs/presets.md) for the goals and how they were checked.
- **Drop audio files** (wav, aiff, flac, ogg, and mp3 where the system decodes it) onto IN to make the file the held source, onto P1-P3 to use it as that print, or onto REEL to load it as the reel, cut at its transients.
- **Delete prints** with the small x next to P1-P3 on the overview. The newer prints move up.
- **Morph is per machine**: on the WARP, REEL and STRETCH pages the morph bar only moves that machine. On the overview each machine has its own morph lane. Morph Y (the generation) and KEEP belong to WARP.

Stereo audio effect with VST3 and Standalone builds for Windows, macOS, and Linux. The DVD has a source and three printed generations. A moving reader and a frozen spectrum share the source. The spectrum's amplitude can warp the reader position. The Follow mode plays sixteenths across generations.

Extract the ZIP before opening the app. For DAW use, copy the complete **dvd.warp.vst3** bundle into a VST3 folder scanned by your host.

## Previous Windows x64 build

[Download dvd-warp-0.3.1-win-x64.zip](https://github.com/therubyc/dvd.warp/blob/downloads/dvd-warp-0.3.1-win-x64.zip) using **Download raw file** on GitHub. The ZIP contains the VST3 bundle and the Standalone app.

## Build on demand with GitHub Actions

Open [Build dvd.warp](https://github.com/therubyc/dvd.warp/actions/workflows/build-windows.yml), select **Run workflow**, choose the branch (normally **main**), and confirm with **Run workflow**.

Each manual run builds all three platforms in parallel and runs a smoke test for each build. The downloads appear under **Artifacts** in the run summary.

| Platform | Download |
| --- | --- |
| Windows x64 | `dvd-warp-win-x64.zip` |
| macOS 11 or later, Apple Silicon and Intel | `dvd-warp-macos-universal.zip` |
| Linux x64, built on Ubuntu 24.04 | `dvd-warp-linux-x64.tar.gz` |

Each archive contains the complete VST3 bundle, the Standalone app or executable, and this README. The macOS build is not notarized.

## Deck and machine roadmap

The current disc-stack interface is the main deck for a planned set of patchable machines. It shows which generation is playing, where audio is routed, and how one machine controls another. See the [deck and machine roadmap (German)](docs/maschinen.md) for what works today, the planned machines, and the next steps.

## The deck

- Drag around the top disc to position the reader. With Walk or Skip enabled, drag left or right to offset the current step. The RATE row controls speed and direction, with a stop at its centre. PITCH trims the speed in semitones.
- Click a disc label to select it for FREEZE. Its held bins appear in the flat spectrum display. A second marker shows the unwarped read position when the spectrum is bending the real reader.
- Solid lines carry audio. Dotted lines show control paths. In the Tail patch, the dotted return flashes when it changes the layer that Follow would otherwise have used.
- Drag the Morph drawing to adjust the amount. The drawing changes with the target or Patch connection. Drag a transition drawing to set SPLICE, or hold Shift on any drawing for finer adjustment. Double-click a drawing to restore its default.
- PRINT adds the selected tap as a recorded disc. The red arc shows the active recording. The disc can then be selected for another freeze. Its grooves show the reader displacement recorded while printing. Use S beside a print to listen to that print by itself, in free playback or with Follow.

- OUT shows a scrolling spectrum, a stereo vectorscope and separate left/right peaks. Red in the spectral history shows the output-minus-input signal. The readout above the discs shows the current generation and its sector or Follow step.
- The Motion Buffer shows five recorded control lanes. The shaded window is the part saved by KEEP LAST. The playhead moves through the kept loop when the deck plays.

## Transport

The plugin follows the host transport by default. **HOLD DECK** pauses the device independently and **FOLLOW HOST** gives control back to the host. Standalone and hosts without transport information use local PLAY / PAUSE. Local playback starts paused.

Pausing holds the reader, steps, motion playback and the current print. The processed signal fades back to dry input. Controls and live-input capture remain available. On a host seek or loop wrap, Follow uses the new host position.

## First session

1. Open the Standalone app, click **DEMO**, then click **PLAY**. Turn down the monitor level if needed. In a DAW you can also insert the VST3 on an audio track, play a short source, then click **CAPTURE** to retain up to four beats of incoming sound. Before CAPTURE the source disc is the last bar of live input, rolling along with it: the reader, Follow, FREEZE and PRINT already work on the input.
2. Drag on the record to move the reader through its current source. Drag the RATE drawing to change direction or stop the reader at the centre. **FREEZE** captures three frequency bands from nearby points on the selected row, centred around X. Click a source or print row to select it for the next freeze.
3. Drag the **MORPH** drawing with PATCH and SPECTRUM > POSITION selected while playing. This changes how strongly the spectrum moves the reader. **BASE BLEND** controls how much of each you hear when the Blend destination is inactive.
4. Perform a motion and press **KEEP LAST**. The most recent one, two or four four-beat bars are buffered continuously. Touch the pad to take over, then leave it still for the loop to return. Press **STOP REPLAY** to stop the loop. The buffer runs with the transport stopped, too.
5. Under **WRITE HEAD**, pick **SPEC** and click **PRINT**. The next four beats are recorded. Repeat with **READ** or **MIX** to create a different layer. A second press finishes early once at least 1,024 samples have been recorded. On the fourth print the oldest print is replaced.
6. Set **FOLLOW** to **Walk** or **Skip**. Walk advances across the 16 cells while rotating between available layers. Skip chooses a different layer/cell pair on every sixteenth. Enable **ALIGN** in Skip to keep the sixteenth from the source grid and change the layer. The highlighted sector and the step readout show the destination. Raise **SPLICE** to overlap the old read head with the next one.
7. Print the result again with **Mix** and play the new generation back through Follow. **BACK TO INPUT** returns the source disc to the rolling live input.

In Follow, pad X offsets the reader by up to two cells either way. Y changes playback speed and pitch inside the slice and reverses below the centre. The next slice still starts on the host's sixteenth-note clock. **KEEP** replays these moves as well. **READER / SPECTRUM** stays active, so turn toward Reader to isolate the slice performance or toward Spectrum to hear the background texture.

## Play the transitions

- **Smear** extends the overlap between slices to up to 90% of a step (or the configured crossfade if it is longer, capped at 95%). It starts with a stereo echo at one and a half sixteenths and gradually opens a damped diffusion tail. Keep the slider down for the original tight cuts.
- **Tail > next layer** measures the frequency balance of the tail before each step. Low-heavy tails favour the source and brighter tails favour newer prints. The **Interference** fader sets how often this choice overrides the normal pattern. The dashed return lights up when the patch selects a different layer. With no audible tail or no prints, the normal selection runs.
- **TAIL** in the write head captures just the effects return when you press **Print**. Select a printed row and use **Freeze** to turn that generation into a new spectral source.
- **Keep** captures XY, Smear and Interference as you play. Each of the two faders can temporarily take over its own recorded lane without interrupting XY.

## Live Rate and Morph

- **Live Rate** changes reader speed and pitch together by ±24 semitones, including in Walk and Skip. The Follow step clock stays at sixteenths. The pad still controls direction. At normal pad speed, +12 is twice as fast and −12 is half as fast. Double-click to return to 0.
- **Morph** selects what the existing Interference fader controls. **Patch** controls the strength of the selected machine connection. **Blend** sweeps between Reader and Spectrum. **Smear** sweeps from dry steps to echo and diffusion. The last two modes take over from their dedicated knobs while selected.
- **Keep** also remembers Live Rate and replays the Morph gesture through the current Morph mode. Switching the mode reuses the same gesture with a new destination.

## Controller

| MIDI | Control |
|---|---|
| CC 16 and 17 | Pad X and Y |
| CC 18 | Morph for the selected mode |
| CC 19 | Smear |
| CC 20 | Live Rate (CC value 64 = 0 semitones) |
| Notes 36–39 | Capture/Freeze, Keep, Print, Live |

MIDI must reach the plugin. In a host, Time, Rate and Interference can also be mapped and automated as plugin parameters. Mouse gestures on the pad send host automation gestures. Raw MIDI gestures feed the internal motion buffer. In Standalone, choose the MIDI input in the audio/MIDI settings if needed.

## Prototype limits

- Parameters, the captured source, printed layers, the frozen spectrum's origin, the kept motion loop and the REEL tape are saved with the host project, and survive bounces, freezes and sample-rate changes. A full one-minute reel adds about 23 MB to the project.
- The prototype has two selectable machine connections. Follow mode works across the source and actual printed buffers. Each is mapped over 16 cells, so a short capture or print plays stretched to the grid by resampling.
- The motion recorder samples XY and both performance faders at roughly 100 Hz and uses the tempo at Keep to choose the history window. Motion playback retains its recorded speed. Follow tracks the host's quarter-note timeline while playing and holds when paused.
- Spectral Freeze is a held spectral texture. Extreme stretch and a general-purpose patchbay are later engines.
- Behaviour inside Ableton Live requires a separate host test.

## Build from source

Use CMake 3.22 or later with a working C++17 toolchain. Supply a JUCE 8 checkout with the JUCE_SOURCE_DIR cache variable, or allow CMake to fetch JUCE 8.0.12. Set WARP_BUILD_TEST to ON to build the included DSP smoke test.

