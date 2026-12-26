# FM 101 as a plugin

VST3 for macOS, Windows and Linux, and AU for macOS. It is not a copy of the synth: it is the firmware itself. The browser
emulator's `app.wasm` is turned into C (`translate.sh`, with wabt's wasm2c) and built into the plugin, so its sound, screen and lessons
are the FM-1's, and a fix to the firmware is a fix to the plugin. `tests/plugin_core.mjs` holds the sound to the emulator's, sample for sample.

* `Fm101.*`: one FM 101, no framework. The controls are what the firmware says they are (`app/remote.inc`).
* `Processor.*`: the host's side: 75 controls, the sound and the volume; a project's state; notes. `Resampler.h`: 44,117.647 Hz to the host's rate.
* `Editor.*`: the window.
* `tests/`: `core_test` (no host), `plugin_test` (as a host uses it). GitHub also runs pluginval, and Apple's auval on the AU.

Build it (Ubuntu's `wabt`, CMake, and [JUCE](https://github.com/juce-framework/JUCE) at the tag in `.github/workflows/plugin.yml`):

    ./build.sh                                              # the emulator, app/build/emu/app.wasm
    plugin/translate.sh app/build/emu/app.wasm build/fm101-c
    cmake -S plugin -B build/plugin -DFM101_C=$PWD/build/fm101-c -DJUCE_DIR_SRC=/path/to/JUCE
    cmake --build build/plugin --config Release

**Licence.** The code here is MPL-2.0, like the rest. The built plugins contain JUCE, used under the AGPL-3.0, so the
plugins as a whole are under the AGPL-3.0.
