# FM 101

A three-operator FM synthesizer firmware for the M-VAVE FM-1, made for learning: every control says what is happening to
the sound as you turn it, and the screen jumps to a live picture of what you are changing. A companion to
[Subtract 101](https://github.com/BestChickCorea/subtract-101). Unofficial: not made or endorsed by M-VAVE. MPL-2.0.

**[Web page](https://bestchickcorea.github.io/fm-101/)** · **[Try it in your browser](https://bestchickcorea.github.io/fm-101/emu/)** ·
**[Install](https://bestchickcorea.github.io/fm-101/install/)** · **[Guide](https://bestchickcorea.github.io/fm-101/manual/)** ·
**[Releases](https://github.com/BestChickCorea/fm-101/releases)**

> **Status: beta.** It has been tried on one FM-1 ([what was tested, and what was not](docs/release-notes.md)). Installing it
> is at your own risk. Back up your FM-1 first, on the installer page.

<img src="docs/img/screen-home.png" width="240" height="240" alt="Home: three operators wired together, glowing as they sound"> <img src="docs/img/screen-ratio.png" width="240" height="240" alt="Editing a ratio: the harmonics, live, and what this ratio does to the sound"> <img src="docs/img/screen-lesson.png" width="240" height="240" alt="A lesson: the target in yellow on the knob and over the harmonics">

* **Three operators, five algorithms**, eight voices, feedback from a sine to a saw to noise, chorus, delay and reverb, 48
  factory sounds and 64 of your own
* **A live teacher:** the words describe the sound at this value, in this wiring. The pictures move with it
* **The Learning Hub** (SEL + HOME): 15 lessons in 68 short steps, and a three-level Ear Trainer
* **An assistant** for the Claude desktop app that knows this synth and its lessons: it explains the one you're in, helps when
  a step is stuck, and works the FM-1 with you ([more](tools/fm101-mcp/README.md))
* **A rhythm generator:** arpeggios, chord progressions, Euclidean rhythms and a slowly changing melody. It keeps your chord, so
  both hands are free for the knobs
* **Both cores** share the voices and the reverb
* **Saving never clicks:** sounds are kept at once and written when it is silent. Wait for SAVED before you switch off
* **Velocity** from the FM-1's own keys is an estimate, evened out by default. A MIDI keyboard gives finer control
* **Zoom:** hold GLO for large print, one thing at a time. **Sound cues,** if you turn them on
* Six color themes, two of them high contrast, and a screen reader's text

## Try it

The web page has the emulator, the installer and the guide. Every release has the same files to download, and
[`site/`](site/) here has the latest build of them.

**Saved sounds:** the FM-1's firmwares share one place for what they save, so changing firmware can lose what another one
saved. Back up first.

## Build and test

    git clone --recursive https://github.com/BestChickCorea/fm-101
    ./build.sh            # everything, into site/ (./build.sh --release X.Y-beta for a release)
    tests/run_tests.sh    # the engine, the coach, the lessons, the Ear Trainer, the panel, saving, the assistant

It needs Python with Pillow, a C compiler, and Julius Vitkauskas's [pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm)
(`FM1B_OPEN_TC` is its `bin/`; tested with 23.1.8-4). The emulator needs Emscripten, or clang with a WASI C library.
The assistant needs Node.js.

| Path | What |
| --- | --- |
| `docs/FM_101_BUILD.md` | The living build document: decisions, status, what is next |
| `app/dsp/fm_engine.*`, `fm_fx.c` | The engine, and who runs what on which core. Portable C99 |
| `app/dsp/fm_patch.*` | The 96-byte patch, every parameter in one table, the factory sounds |
| `app/dsp/fm_coach.*` | What the screen says about each value |
| `app/dsp/fm_lessons.*` | The 15 lessons: every step, its words and its target |
| `app/dsp/fm_ear.*` | The Ear Trainer: rounds, scoring, hints |
| `app/app.c` | The two-core render, what is stored, the saver that waits for silence |
| `app/screen.inc`, `panel.inc` | The live pictures; keys, knobs, buttons, lights |
| `app/trainer.inc`, `lessons.inc` | The Learning Hub on the panel |
| `app/remote.inc`, `web/control/` | The controls over USB: the firmware's side and the computer's |
| `tools/fm101-mcp/` | The assistant |
| `web/`, `docs/guide.html`, `tools/` | The pages and what builds them |
| `.github/workflows/` | Tests on every push. The Release workflow makes a release, and a release updates the web page |
| `base/` | fm1-base, a submodule |

## Thanks

Built on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0) and its felucca-bsp. The package carries three files
from JieLi's AC79 SDK (Apache-2.0), as every FM-1 package does.
