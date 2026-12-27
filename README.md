<h1 align="center">FM 101</h1>

<p align="center"><b>An FM synthesizer for the M-VAVE FM-1 that explains itself as you play.</b><br>
Turn a knob, and the screen shows you the sound and tells you what just happened to it.</p>

<p align="center">
<a href="https://bestchickcorea.github.io/fm-101/emu/"><img src="docs/img/readme/btn-try.svg" height="52" alt="Try it in your browser"></a>&nbsp;
<a href="https://bestchickcorea.github.io/fm-101/install/"><img src="docs/img/readme/btn-install.svg" height="52" alt="Install it"></a>&nbsp;
<a href="https://bestchickcorea.github.io/fm-101/manual/"><img src="docs/img/readme/btn-guide.svg" height="52" alt="Read the guide"></a>
</p>

<p align="center"><a href="https://bestchickcorea.github.io/fm-101/emu/"><img src="docs/img/readme/hero.gif" width="860" alt="A ratio being turned on the FM-1. At x3.00 the screen says: thin and nasal. At x2.76: the harmonics don't line up with the key, this is how bells are made. At x2.00: hollow, like a clarinet"></a><br>
<sub>The real firmware, running in a browser. <b>You don't need an FM-1 to try it.</b></sub></p>

## Start here

<table>
<tr>
<td width="50%" valign="top">
<a href="https://bestchickcorea.github.io/fm-101/emu/"><img src="docs/img/readme/emulator.png" alt="The emulator: the FM-1 drawn in the browser, its screen showing three operators wired together"></a>
<h3><a href="https://bestchickcorea.github.io/fm-101/emu/">Play it in your browser</a></h3>
The same code that runs on the FM-1, with sound. Click its screen, then play with your mouse or your computer's keys. Nothing to
install.
</td>
<td width="50%" valign="top">
<a href="https://bestchickcorea.github.io/fm-101/install/"><img src="docs/img/readme/installer.png" alt="The installer page: back up and install FM 101"></a>
<h3><a href="https://bestchickcorea.github.io/fm-101/install/">Put it on your FM-1</a></h3>
One page in Chrome or Edge, and a USB cable. <b>Back up first,</b> on the same page: changing firmware can lose sounds that another
one saved.
</td>
</tr>
<tr>
<td width="50%" valign="top">
<a href="https://bestchickcorea.github.io/fm-101/install/#controls"><img src="docs/img/readme/controls.png" alt="The Controls page: a map of the sound, with operator 2's envelope and ratio beside it, each with what it is doing"></a>
<h3><a href="https://bestchickcorea.github.io/fm-101/install/#controls">Shape sounds from your computer</a></h3>
Every control on one screen, live over USB: a map of the sound, envelopes you can drag, Undo and Compare. Each says where it is on
the FM-1, and what it is doing. The <a href="https://bestchickcorea.github.io/fm-101/emu/#controls">emulator</a> has them too.
</td>
<td width="50%" valign="top">
<a href="https://bestchickcorea.github.io/fm-101/manual/"><img src="docs/img/readme/guide.png" alt="The guide, open at its quick start"></a>
<h3><a href="https://bestchickcorea.github.io/fm-101/manual/">Read the guide</a></h3>
A quick start in four steps, then every page, lesson, sound and control in plain words.
</td>
</tr>
<tr>
<td colspan="2" valign="top">
<a href="https://bestchickcorea.github.io/fm-101/plugin/"><img src="docs/img/plugin.png" alt="The plugin's window: the FM-1's screen, large, beside its knobs and buttons, over a keyboard"></a>
<h3><a href="https://bestchickcorea.github.io/fm-101/plugin/">Play it in your DAW</a></h3>
A VST3 plugin for macOS, Windows and Linux, and an AU for macOS. It is the firmware itself in a window: the same sound, screen and
lessons, with every control to automate. <a href="plugin/README.md">How it is made</a>.
</td>
</tr>
</table>

<p align="center"><b>Also:</b> <a href="https://bestchickcorea.github.io/fm-101/claude/FM-101.mcpb">Assistant for the Claude desktop app</a> &nbsp;·&nbsp;
<a href="https://github.com/BestChickCorea/fm-101/releases">Releases and downloads</a> &nbsp;·&nbsp;
<a href="https://bestchickcorea.github.io/fm-101/">Web page</a> &nbsp;·&nbsp; <a href="https://github.com/BestChickCorea/subtract-101">Subtract 101</a>, its companion</p>

## Learn FM by playing it

<table>
<tr>
<td width="33%" valign="top"><img src="docs/img/screen-lesson.png" width="240" alt="A lesson on the FM-1: the target in yellow on the knob and over the harmonics"><br><b>15 lessons</b> in 68 short steps. Each asks for one move, then tells you what you heard.</td>
<td width="33%" valign="top"><img src="docs/img/screen-reveal.png" width="240" alt="The Ear Trainer: the answer in yellow, and what it means: it was LFO wave square, a trill or a chop"><br><b>An Ear Trainer.</b> It plays a sound and you match it by ear. If you miss, it shows you why.</td>
<td width="33%" valign="top"><img src="docs/img/screen-rhythm.png" width="240" alt="The rhythm generator playing a pattern"><br><b>It plays by itself.</b> Arpeggios, chords and rhythms, so both hands are free for the knobs.</td>
</tr>
</table>

* **A live teacher.** The words describe the sound at this value, in this wiring, and the pictures move with it
* **48 factory sounds,** keyboards to drums, each showing a lesson, and room for 64 of your own
* **Three operators, five wirings,** eight voices, chorus, echo and reverb
* **An assistant** for the Claude desktop app that knows the lessons, helps when a step is stuck, and works the FM-1 with you
  ([more](tools/fm101-mcp/README.md))
* **Easy to read, and to hear.** Hold GLO for **Zoom**, in large print. Six color themes, two of them high contrast, sound cues if
  you want them, and a screen reader's text
* **Your work is safe while you play.** Sounds are written only once it is silent. Wait for SAVED before you switch off

> **This is a beta.** It has been tried on one FM-1 ([what was tested, and what was not](docs/release-notes.md)). Installing it is
> at your own risk. Unofficial: not made or endorsed by M-VAVE.

## Build and test

The latest release's pages are also in [`site/`](site/). To build them yourself:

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
| `tools/readme_shots.mjs` | Takes this page's pictures again, from the released pages |
| `web/`, `docs/guide.html`, `tools/` | The pages and what builds them |
| `.github/workflows/` | Tests on every push. The Release workflow makes a release, and a release updates the web page |
| `base/` | fm1-base, a submodule |

## Thanks

Built on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0) and its felucca-bsp. The package carries three files
from JieLi's AC79 SDK (Apache-2.0), as every FM-1 package does.

FM 101 is [MPL-2.0](LICENSE).
