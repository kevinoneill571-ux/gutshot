# GUTSHOT: analog saturator (JUCE 8, VST3 + AU)

## Layout
- `Source/Saturation.h` holds the five circuit curves (Tape, Tube, Iron, FET, Diode), FINGERBLAST, the drive law and the auto-gain law. The DSP and the on-screen transfer graph both use it.
- `Source/PluginProcessor.*` handles parameters and the signal chain. The chain runs in this order: tone tilt, then circuit EQ, then FINGERBLAST bite, then the 4x-oversampled shaper (72 samples latency), then a 20 Hz DC blocker, then Low Cut / High Cut (12 dB/oct, gliding and click-free),  then the circuit roll-off, then Mix (dry is latency-aligned), then Output. The oversampler and the Low Cut / High Cut come from the shared [KobDSP](https://github.com/kevinoneill571-ux/KobDSP) library. Thump adds a clean sub (dry signal low-passed at 110 Hz) on top of the saturated signal; it does not remove the saturated lows.
- `Source/PluginEditor.*` draws the UI to match the prototype. The bottom knobs show a value pop-up while you drag.
- `Tests/RenderTest.cpp` is an offline smoke test that loads the built VST3 and renders every circuit.

## Build (macOS, Apple Silicon)
Requires CMake ≥ 3.22 and Ninja. JUCE 8.0.10 is included as a git submodule.

```bash
git clone --recursive https://github.com/kevinoneill571-ux/gutshot.git
cd gutshot
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build
```

The build copies the plugins to `~/Library/Audio/Plug-Ins/VST3/GUTSHOT.vst3` and `~/Library/Audio/Plug-Ins/Components/GUTSHOT.component`.

## Checks
```bash
auval -v aufx Gst1 Gtsh
./build/RenderTest_artefacts/Release/RenderTest ~/Library/Audio/Plug-Ins/VST3/GUTSHOT.vst3
```
