# Keyscout – key and scale detector plugin for FL Studio

Audio passes through untouched. Keyscout listens to the track it sits on and shows the key, scale, confidence,
the notes heard, a circle of fifths and the other candidate keys.

## Get the plugin (pick one)

**A. Let GitHub build it (no software to install)**
1. Create a free GitHub repository and upload everything in this folder (keep the `.github` folder).
2. Open the **Actions** tab, wait for "Build Keyscout" to finish (about 10 minutes), open the run.
3. Download `Keyscout-windows-latest` and unzip it. Inside is `Keyscout.vst3`.

**B. Build it yourself on Windows**
1. Install Visual Studio 2022 (Desktop development with C++) and CMake.
2. In this folder run:
   `cmake -B build -DCMAKE_BUILD_TYPE=Release`
   `cmake --build build --config Release`
3. The plugin is in `build/Keyscout_artefacts/Release/VST3/Keyscout.vst3`.

## Install in FL Studio
1. Copy `Keyscout.vst3` to `C:\Program Files\Common Files\VST3`.
2. FL Studio: Options > Manage plugins > Find installed plugins.
3. Load Keyscout on a mixer insert (Fx slot) that carries the audio you want analysed.

## Using it
- It needs about 3 seconds of sound before it shows a result.
- **Response time**: lower reacts faster, higher is steadier. **Hold** freezes the result. **Relearn** starts again.
- **Flats** switches note names between sharps and flats.
- **MIDI out** sends the scale notes (channel 1) so another plugin can follow the key. Route it with the plugin
  wrapper's MIDI output port.
- **Detected root** and **Detected scale** are plugin parameters you can link to other controls.
  Root: 0 = C up to 11 = B. Scale: 0 = major, 1 = minor.
- Major and minor keys that share notes (C major and A minor) can be hard to tell apart. Check "Other candidates".

Built with JUCE 8 (see juce.com for its licence terms).
