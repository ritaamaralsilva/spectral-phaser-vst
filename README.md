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

The interface combines a pastel pink, surf green and sonic blue palette with
subtle VHS-inspired scanlines and a luminous spectrogram.

- **Rate**, **Depth** and **Mix** are the three main controls. Their arcs show
  their position between minimum and maximum without displaying numbers.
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
- The **LFO L/R** meter shows the actual all-pass LFO value for each channel
  while audio is being processed (green for left, pink for right). Set Depth
  and Sweep above zero to hear frequency modulation; Rate and Shape affect
  its movement. This meter is not a transport-phase indicator.
- The output spectrogram shows a scrolling FFT of the processed stereo signal,
  with frequency left to right and the newest audio at the top. Colour intensity
  represents energy from both channels; silence produces no bright trace.
- **Shape** and **Sync** are always available. Open **Advanced** to access the
  remaining controls without changing the existing automation parameters.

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

## Architecture and behavior

`PluginProcessor` defines the parameters, APVTS state and host integration;
`Source/DSP/SpectralPhaser` contains the independent phaser DSP engine;
`Source/DSP/ParametricEQ` implements the optional pre-EQ; and
`PluginEditor` contains the controls and attachments. Frequency and rate
parameters use logarithmic scales. Shape defaults to SINE, and Sync is off.
The host state is serialized as JUCE binary XML.

```mermaid
flowchart LR
    Host["DAW / Host"]
    Editor["Plugin Editor"]
    State["APVTS<br/>Parameters &amp; State"]
    Processor["Plugin Processor"]
    EQ["Optional 8-band pre-EQ"]
    DSP["SpectralPhaser DSP"]

    Host <-->|"Automation &amp; saved state"| State
    Editor <-->|"Attachments"| State
    State -->|"Parameter values"| Processor
    Host -->|"Stereo audio &amp; BPM"| Processor
    Processor -->|"Stereo audio &amp; EQ parameters"| EQ
    EQ -->|"Pre-EQ audio"| DSP
    Processor -->|"Phaser parameters &amp; tempo"| DSP
    DSP -->|"Processed audio"| Processor
    Processor -->|"Stereo output"| Host
```

Each channel has three peaking filters, six all-pass filters and internal
feedback, driven by four LFOs with independent channel states. Controls are
smoothed with a 20 ms time constant and coefficients with 12 ms; coefficient
targets are updated every four samples. The equal-power mix passes through the
DC blocker, output gain and soft clip even at Mix = 0, so that setting is not
an exact bypass. When enabled, the pre-EQ also affects the signal at Mix = 0.
The pre-EQ is bypassed by default, including when an older session is loaded,
so existing sessions retain their original sound.

### Signal path

The following path is applied independently to the left and right channels;
feedback does not cross between them. The four LFOs modulate the filter
frequencies, with phase offsets determined by the controls and stereo width.

```mermaid
flowchart TB
    Input["Channel input"] --> EQ["Optional 8-band pre-EQ"]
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
    AP6 -->|"Wet"| Mix
    AP6 --> Feedback["tanh feedback<br/>one-sample delay"]
    Feedback -->|"Feedback amount"| Sum
    Mix --> DC["DC blocker"]
    DC --> Gain["Output gain"]
    Gain --> Clip["Soft clip"]
    Clip --> Output["Channel output"]

    LFO["LOW, HIGH 1, HIGH 2<br/>and ALL-PASS LFOs"]
    LFO -.->|"Modulation"| Low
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
- Non-finite input is replaced with silence to prevent propagation; finite
  values follow the original equations.
- The optional eight-band pre-EQ is a native addition and is not part of the
  original worklet. It is off by default.

The parameter IDs and version hints, Shape option order, bundle ID
`com.spectralphaser.plugin`, and codes `SpPh`/`SpP1` are initial identifiers.
Choose unique manufacturer identifiers before distribution; changing them after
release may affect compatibility with existing sessions.
