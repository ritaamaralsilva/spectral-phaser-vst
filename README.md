# SpectralPhaser

SpectralPhaser is a stereo audio effect plugin built with C++17, JUCE and CMake.
Its DSP is ported from the Spectral Phaser Web Audio worklet. Parameters are
available for host automation and saved with the plugin state.

## Formats and platform status

| Platform | Format | Status |
| --- | --- | --- |
| macOS | VST3 and Audio Unit (AU) | Built on Apple Silicon; earlier VST3 scaffold tested in a DAW |
| Windows | VST3 | Build and host compatibility not yet validated |

VST3 is a cross-platform format; AU is an Apple format used by hosts such as
Logic Pro. Format support does not by itself guarantee compatibility with every
operating system or host. The current DSP build has not yet been tested in a DAW.

## Interface

The interface combines pastel pink, surf green and sonic blue with iridescent
gradients, a cassette-inspired EQ frame, a CRT-style television frame,
VHS-inspired scanlines and a luminous, audio-driven spectrogram. The reels
and television grille are decorative.
Tooltips use the same light pastel palette.

- **Rate**, **Depth** and **Mix** are the three main controls. Their arcs show
  their position between minimum and maximum without displaying numbers.
- Select **Distortion** to open the input distortion panel. **Distortion On**
  enables it; Drive controls the saturation, while Low and High shape its tone.
  The controls remain editable while bypassed and are dimmed when off. Click
  **Distortion** again to return to the spectrogram; the button remains
  highlighted while distortion is on. It is disabled by default.
- Select **8-BAND EQ** for a separate, optional parametric pre-EQ. It starts
  disabled: turn on **EQ ON** to hear it. Drag its eight points horizontally
  for frequency and vertically for boost or cut (±12 dB). Use the mouse wheel
  over a point to adjust its Q, or select a point and use the arrow keys for
  finer frequency and gain adjustments. The curve shows the combined EQ
  response, including when the EQ is off.
- Select **PHASER** to edit the original **LOW**, **HIGH 1** and **HIGH 2**
  bands by dragging their base frequency and intensity. The curve shows their
  combined *base peaking EQ*, not the full live response. Small markers show
  the LFO-modulated target frequencies for left and right channels.
- Both EQ views and the spectrogram show a logarithmic 20 Hz–20 kHz frequency
  scale. The labeled markers provide reference points without crowding the
  higher frequencies.
- The **LFO L/R** meter shows the actual all-pass LFO value for each channel
  while audio is being processed (green for left, pink for right). Set Depth
  and Sweep above zero to hear frequency modulation; Rate and Shape affect
  its movement. This meter is not a transport-phase indicator.
- **Stereo Width** in Advanced controls both the LFO phase offset and gentle
  LFO-driven panning of the wet signal. Depth also controls the panning amount;
  Width or Depth at zero disables it. The dry signal is not panned.
- The output spectrogram shows a scrolling FFT of the processed stereo signal,
  with frequency left to right and the newest audio at the top. Colour intensity
  represents energy from both channels; silence produces no bright trace.
- The centered preamp-style **IN** and **OUT** meters show left and right sample-peak levels on a
  -60 to 0 dBFS scale, before processing and after the limiter respectively.
  **GR** shows the limiter's gain reduction in dB.
- **Shape** and **Sync** are always available. **Advanced** replaces the
  spectrogram with the remaining controls without enlarging the window.
  Click it again to return to the spectrogram; switching between Advanced and
  Distortion closes the other panel. Automation IDs are unchanged.

## Requirements

- CMake 3.22 or later, Ninja and a C++17 compiler
- A JUCE source checkout at `../JUCE` relative to the project, including any
  required submodules
- A DAW or other host supporting the selected plugin format

JUCE is integrated with CMake's `add_subdirectory`; Projucer is not required.
To use a different JUCE location, pass
`-DSPECTRALPHASER_JUCE_PATH=/path/to/JUCE` when configuring. CMake caches this
path; use a new build directory when switching JUCE checkouts.

## Build on macOS

Install Xcode or the Command Line Tools, CMake and Ninja. From a terminal in the
project directory:

```sh
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --target SpectralPhaser_VST3 SpectralPhaser_AU
```

On Apple Silicon, running the tools natively produces an arm64 build. The plugin
bundles are created at:

- `build/native/SpectralPhaser_artefacts/Release/VST3/SpectralPhaser.vst3`
- `build/native/SpectralPhaser_artefacts/Release/AU/SpectralPhaser.component`

### Install and test on macOS

Close the DAW, then copy the entire bundle in Finder:

- VST3: copy `SpectralPhaser.vst3` to `~/Library/Audio/Plug-Ins/VST3/`.
- AU: copy `SpectralPhaser.component` to `~/Library/Audio/Plug-Ins/Components/`.

Use **Command-Shift-G** in Finder to open a destination folder; create it if
necessary. Reopen the DAW, rescan plugins if needed, and add SpectralPhaser to
a stereo audio track. After rebuilding, copy the new bundle again to replace
the installed version.

## Build on Windows

The **Build Windows VST3** GitHub Actions workflow runs on pushes and can also
be started from the Actions tab with **Run workflow**. It checks out JUCE at
the same revision used for the macOS build and compiles the x64 Release VST3.
Download `SpectralPhaser-Windows-x64-VST3` from the completed run's
**Artifacts** section and locate the complete `SpectralPhaser.vst3` bundle
inside the archive. The workflow and host compatibility have not yet been
validated on Windows.

These steps are intended for a native Windows build but have **not yet been
validated** for this project.

Install Visual Studio or Visual Studio Build Tools with **Desktop development
with C++** and a Windows SDK, as well as CMake and Ninja. Place JUCE next to
the SpectralPhaser project folder. Open an **x64 Native Tools Command Prompt
for Visual Studio**, change to the project folder, and run:

```bat
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --target SpectralPhaser_VST3
```

The expected output is
`build/native/SpectralPhaser_artefacts/Release/VST3/SpectralPhaser.vst3`.
AU is not available on Windows.

### Install and test on Windows

Close the DAW and copy the complete `SpectralPhaser.vst3` bundle to
`C:\Program Files\Common Files\VST3\` (this may require administrator
permission). Alternatively, use a custom VST3 folder if the DAW supports it.
Reopen the DAW, rescan plugins if needed, and add SpectralPhaser to a stereo
audio track. After rebuilding, replace the installed bundle with the new one.

## Run tests

After configuring a build as above, enable and run the processor tests:

```sh
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release -DSPECTRALPHASER_BUILD_TESTS=ON
cmake --build build/native --target SpectralPhaserTests
ctest --test-dir build/native --output-on-failure
```

The same commands work in the Windows Native Tools Command Prompt. The VS Code
workspace settings use `build/native` and a CMake-generated compilation
database for IntelliSense.

### Measuring CPU and aliasing

- For CPU, use the DAW's real-time performance meter. Compare playback of the
  same project and loop with the plugin bypassed and active at the same sample
  rate and buffer size. Repeat with multiple instances and distortion on and
  off; watch peak load and audio dropouts, not just average process CPU.
- For a practical aliasing check, use a 48 kHz session with a clean 5 kHz sine
  at a low level, Mix at zero, EQ off and Output at unity. Record the output
  with distortion off and on, then compare their spectra using a Hann-windowed
  FFT. In the distortion-on recording, components around 23 kHz and 13 kHz
  can be aliases of the fifth and seventh harmonics, respectively. Compare
  their levels in dBc relative to the 5 kHz fundamental. Check that the input
  oscillator and other processing do not already produce those components.
  This is a diagnostic example, not a complete aliasing measurement.

## Architecture and behavior

`PluginProcessor` defines the parameters, APVTS state and host integration;
`Source/DSP/SpectralPhaser` contains the independent phaser DSP engine;
`Source/DSP/HM2Drive` implements the optional input distortion;
`Source/DSP/ParametricEQ` implements the optional pre-EQ; and
`Source/DSP/OutputLimiter` limits the final output. `PluginEditor` contains the
controls and attachments. Frequency and rate
parameters use logarithmic scales. Shape defaults to SINE, and Sync is off.
The host state is serialized as JUCE binary XML.

```mermaid
flowchart LR
    Host["DAW / Host"]
    Editor["Plugin Editor"]
    State["APVTS<br/>Parameters &amp; State"]
    Processor["Plugin Processor"]
    Drive["Optional HM-2-inspired drive"]
    EQ["Optional 8-band pre-EQ"]
    DSP["SpectralPhaser DSP"]
    Limiter["Stereo output limiter"]

    Host <-->|"Automation &amp; saved state"| State
    Editor <-->|"Attachments"| State
    State -->|"Parameter values"| Processor
    Host -->|"Stereo audio &amp; BPM"| Processor
    Processor -->|"Stereo audio"| Drive
    Drive -->|"Drive output"| EQ
    EQ -->|"Pre-EQ audio"| DSP
    Processor -->|"Phaser parameters &amp; tempo"| DSP
    DSP -->|"Processed audio"| Limiter
    Limiter -->|"Limited audio"| Processor
    Processor -->|"Stereo output"| Host
```

Each channel has three peaking filters, six all-pass filters and internal
feedback, driven by four LFOs with independent channel states. Controls are
smoothed with a 20 ms time constant and coefficients with 12 ms; coefficient
targets are updated every four samples. The feedback loop is attenuated according
to the maximum combined boost of the three bands to reduce runaway resonance;
the Feedback control still adjusts its strength. This changes the sound of
existing sessions with feedback enabled. A smoothed all-pass LFO also moves the
wet signal between channels, scaled by Depth and Stereo Width and normalized
for stereo power; it is outside the feedback loop. Existing sessions with
nonzero Width and Depth will sound different. The equal-power mix passes through the
DC blocker and output gain even at Mix = 0, so that setting is not
an exact bypass. When enabled, the pre-EQ also affects the signal at Mix = 0.
The pre-EQ is bypassed by default, including when an older session is loaded.

### Input distortion

The optional drive sits before the pre-EQ and phaser. It uses a high-gain,
biased saturation stage followed by a second, symmetric clipping stage, both
using first-order antiderivative antialiasing. A stereo-linked, 20 ms power
estimate attenuates the distorted signal when necessary to reduce level jumps;
it never boosts it, and tone controls can still change its level. Three
peaking filters shape the tone: Low controls a band near 87 Hz, while High controls two
overlapping bands near 900 Hz and 1.3 kHz. A DC blocker follows the tone
section. Drive and filter coefficients are smoothed over 20 ms; switching
uses a 10 ms crossfade, after which bypass is bit-exact and processing stops.
The controls default to Drive 0.65, Low 0.50 and High 0.50, with Enable off.
Old sessions missing these parameters load those defaults.

The cascaded distortion, ordering and resonant tone-control concept are inspired by
[Tonebox's HM-2 circuit overview](https://www.tonebox.com/circuits/boss-hm-2)
and [David Ross's circuit analysis](https://davidrossmusicalinstruments.com/boss-hm-2-circuit-analysis/);
[BOSS's HM-2W analysis](https://articles.boss.info/gain-appreciation-analyzing-the-boss-hm-2w/)
also describes its multi-stage distortion and resonant EQ.
The filter widths and gains, saturation curve and level are design choices,
not measured component models. There is no oversampling; antialiasing reduces
but does not eliminate aliasing. This is not a circuit-accurate or
measurement-validated emulation of the pedal. The revised drive and level
compensation change the sound of existing sessions that have distortion enabled.

An always-on, stereo-linked limiter follows the phaser's output gain. It
estimates inter-sample peaks using 8x, 64-tap interpolation and targets
-1 dBTP with an additional safety margin. Both channels receive the same gain
reduction. Its 5 ms lookahead plus 64 samples of detector margin are reported
to the host as latency; attack is 0.5 ms and release is 100 ms. A final
sample-peak safeguard also limits samples to -1 dBFS.

True-peak reconstruction is an estimate, not a certified BS.1770 meter or an
absolute guarantee for every downstream converter. The limiter cannot prevent
clipping at the input or in downstream tracks, master buses or plugins. The
original pre-limiter soft clipper has been removed, so existing sessions can
sound different at high output levels.

### Signal path

The following path is applied independently to the left and right channels;
feedback does not cross between them. The four LFOs modulate the filter
frequencies, with phase offsets determined by the controls and stereo width.

```mermaid
flowchart TB
    Input["Channel input"] --> Drive["Optional HM-2-inspired drive"]
    Drive --> EQ["Optional 8-band pre-EQ"]
    EQ --> Sum(("＋"))
    EQ -->|"Dry"| Mix["Equal-power mix"]
    Sum --> Low["LOW peaking"]
    Low --> AP1["All-pass 1"]
    AP1 --> AP2["All-pass 2"]
    AP2 --> High1["HIGH 1 peaking"]
    High1 --> AP3["All-pass 3"]
    AP3 --> AP4["All-pass 4"]
    AP4 --> High2["HIGH 2 peaking"]
    High2 --> AP5["All-pass 5"]
    AP5 --> AP6["All-pass 6"]
    AP6 --> Pan["LFO stereo movement<br/>wet only"]
    Pan -->|"Wet"| Mix
    AP6 --> Feedback["tanh feedback<br/>one-sample delay"]
    Feedback -->|"Band-gain-compensated feedback"| Sum
    Mix --> DC["DC blocker"]
    DC --> Gain["Output gain"]
    Gain --> Limiter["Stereo-linked output limiter"]
    Limiter --> Output["Channel output"]

    LFO["LOW, HIGH 1, HIGH 2<br/>and ALL-PASS LFOs"]
    LFO -.->|"Modulation"| Low
    LFO -.->|"Stereo movement"| Pan
    LFO -.->|"Modulation"| High1
    LFO -.->|"Modulation"| High2
    LFO -.->|"Modulation"| AP1
    LFO -.->|"Modulation"| AP2
    LFO -.->|"Modulation"| AP3
    LFO -.->|"Modulation"| AP4
    LFO -.->|"Modulation"| AP5
    LFO -.->|"Modulation"| AP6
```

With Sync enabled, the host BPM selects the closest Rate division. If no valid
BPM is available, the plugin uses 120 BPM. Only the frequency is synchronized,
not the LFO phase to the transport.

### Differences from Web Audio

- This plugin reads host parameters and BPM once per block. The worklet also
  supports per-sample automation and CV signals; the plugin has no CV inputs.
- Coefficient updates use a continuous counter across blocks. The worklet
  restarts the counter each audio quantum; they coincide when quanta are
  multiples of four.
- RANDOM and S&H use a native pseudo-random generator per LFO and channel,
  rather than `Math.random()`, so the sequences differ.
- DSP state resets on `prepareToPlay`, `reset` and `releaseResources`. Filter
  and LFO histories are not saved in the host state.
- Non-finite input is replaced with silence to prevent propagation. The
  phaser's original output soft clip has been removed before limiting.
- The optional eight-band pre-EQ is a native addition and is not part of the
  original worklet. It is off by default.
- The always-on output limiter is also a native addition.

The parameter IDs and version hints, Shape option order, bundle ID
`com.spectralphaser.plugin`, and codes `SpPh`/`SpP1` are initial identifiers.
Choose unique manufacturer identifiers before distribution; changing them after
release may affect compatibility with existing sessions.
