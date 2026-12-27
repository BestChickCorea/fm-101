<!-- What this release has, what was tried on a real FM-1 and with which build, and what was not. The release workflow
publishes it from the heading on, and refuses a heading that is not the version. Update it before each release. -->
# FM 101 0.9-beta

FM 101 in your DAW: a VST3 plugin for macOS, Windows and Linux, and an AU for macOS.

### New in 0.9

* **The plugin is the firmware itself,** in a window you can make as large as you like: the same sound, screen, knobs, lessons and Ear
  Trainer. You don't need an FM-1. [How to install it](https://bestchickcorea.github.io/fm-101/plugin/).
* **Your DAW can automate** every control of the sound and the rhythm generator, and which sound plays. What you save is kept in the project.
* **The synth on the FM-1 has not changed** from 0.8.2, so there is no need to install it again.

### New in 0.8.2

* **Built from source, where anyone can check it.** GitHub builds these files from the public code and signs them, with the builder
  that [The Firmware Hub](https://thefirmwarehub.com/) reviews and trusts. If you have 0.8.1, nothing about the synth changes.

### Fixed in 0.8.1

* **PLAY in the lessons and the Ear Trainer could play nothing** if it was pressed at just the wrong moment. It plays every time now.
* **A screen reader could be told a knob's value at the first click,** before you had finished turning. It waits until you stop.

### New in 0.8

* **Twenty new sounds,** 48 in all:
  * **Bells and mallets:** F29 Vibraphone, F30 Gamelan, F31 Kalimba, F32 Music Box.
  * **Leads:** F33 Vowel Lead, F34 Touch Lead, F35 Flute, F36 Hollow Lead.
  * **Pads:** F37 Strings, F38 Wide Sky, F39 Late Bloom, F40 Drift.
  * **Drums:** F41 FM Snare, F42 Deep Tom, F43 Hi-Hat, F44 Cowbell.
  * **Plucked, bowed and squeezed:** F45 Nylon Pluck, F46 Harp, F47 Accordion, F48 Cello.
* **Zoom, large print.** Hold GLO from anywhere. The knob you turn fills the screen, with what it is doing, for as long as you need
  to read it. Lessons, the Ear Trainer, saving and the settings are in large print too.
* **Sound cues,** off until you want them (GLO, SOUND CUES): quiet tones for a step done, a star, a miss and a finished save.
* **Start the lessons again:** SEL + SAVE in the Learning Hub, twice. Your sounds are not touched.
* **The Claude assistant has FM 101's version number** from now on, and says so when it and the FM-1 don't match.
* **Lessons name the sounds they lead to,** in their last words. The guide lists the sounds for every lesson.

### About FM 101

FM 101 turns the M-VAVE FM-1 into a three-operator FM synthesizer you can learn on: every control says what
is happening to the sound as you turn it.

**[Try it in your browser](https://bestchickcorea.github.io/fm-101/emu/)** ·
**[Install it](https://bestchickcorea.github.io/fm-101/install/)** (Chrome or Edge, on a computer) ·
**[Guide](https://bestchickcorea.github.io/fm-101/manual/)**

**Back up first.** Installing replaces the firmware on the FM-1 and can lose what it saved. The installer starts with a backup.

### What is in it

* **A live teacher.** Words and pictures for every control, at the very value you turn it to.
* **15 lessons** on the FM-1 itself, and an **Ear Trainer** with hints.
* **48 factory sounds,** among them eight keyboards: Night Keys, Reed Piano, Clav Bite, Toy Piano, Harpsichord, Jazz Organ,
  Chapel and Soft Grand. 64 places for your own.
* **A rhythm generator:** arpeggio, chords, Euclid and Turing. It keeps your chord, so both hands are free for the knobs.
* **Every control on one page,** live over USB: the installer page's Controls tab, and beside the emulator.
* **An assistant** for the Claude desktop app, `FM-101.mcpb`, that knows the lessons and helps when you are stuck.
* Saving never clicks: it waits for silence. Wait for SAVED before you switch off.

### Which file

| File | What |
| --- | --- |
| `FM-101-0.9-beta-Installer.html` | The installer as one page, to keep. Open it in Chrome or Edge |
| `FM-101-0.9-beta.zip` | Everything: installer, emulator, guide, assistant, firmware and licences |
| `FM-101.mcpb` | The assistant. Double-click it with the Claude desktop app installed |
| `fm-101-0.9-beta.fwsc` | The firmware by itself |
| `FM-101-0.9-beta-macOS.zip` | The plugin: VST3 and AU. Read me inside |
| `FM-101-0.9-beta-Windows.zip`, `-Linux.zip` | The plugin: VST3 |

### Tested on an FM-1

By one person, on one FM-1. The synth in 0.9 is the one in 0.8.1, with a new version number:

| Check | Build | Result |
| --- | --- | --- |
| PLAY in the lessons, pressed again and again | 0.8.1-beta | It plays every time |
| Clearing the lessons with SEL + SAVE, twice | 0.8.1-beta | Works |
| Every page, and all 75 controls: lowest, highest, middle and past each end | 0.8-dev | No problems |
| All 48 factory sounds, a chord on each | 0.8-dev | No problems, and they sounded fine |
| The rhythm generator, timed over USB at 120 and 180 BPM | 0.8-dev | All four in time, no note left sounding |
| The Ear Trainer, played over USB by the assistant | 0.8-dev | 3 levels, with hints, answers and a win, no problems |
| Every lesson, walked over USB as a learner would | 0.8-dev | All 68 steps open and finish |
| Zoom, by holding GLO | 0.8-dev | On, off and remembered. Reads very well |
| Sound cues, by ear | 0.8-dev | Heard, and quiet enough |
| The Controls tab: a slider dragged under a held note, Compare and back | 0.8-dev | Perfect |
| CPU with pads playing by themselves, 5 voices, Zoom on | 0.8-dev | 16% |
| Playing the generator by hand, and tapping the tempo | 0.5-dev | Good |
| Lesson progress after the update from 0.4.1-dev | 0.5-dev | Kept |
| CPU with F10 playing chords by itself, 3 voices | 0.5-dev | 12 to 13% |
| Starts, both cores at work | 0.4-dev | Yes |
| Starts, both cores, CPU with 6 voices of F10 | 0.3-dev | Yes, 2 CORES, 15% |
| Saving under a ringing sound | 0.3-dev | No click, no flash |
| Key velocity | 0.3-dev | Works roughly, evened out since |
| The kick on the built-in speaker | 0.3-dev | Just enough |

### Not yet tested on an FM-1

* The very package of 0.9.
* **The plugin in a DAW, by hand.** It passes its own tests, pluginval at its strictest on all three systems (on Linux without its window tests), and Apple's auval.
* The screen reader's fix in 0.8.1. It was tested in the simulator.
* The web pages with a screen reader, a touchscreen, or a browser other than Chrome.
* A MIDI keyboard in a lesson or feeding the rhythm generator.
* The newer FM-1s with the second kind of flash chip or screen. The firmware supports both.

### Coming from an earlier version

Sounds, settings and lesson progress stay. **If you use the Claude assistant, install this version's `FM-101.mcpb` too.** Going back to 0.7 or earlier loses settings
and lesson progress, but not your sounds.

Unofficial: not made or endorsed by M-VAVE. MPL-2.0.
