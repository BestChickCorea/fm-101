<!-- What this release has, what was tried on a real FM-1 and with which build, and what was not. The release workflow
publishes it from the heading on, and refuses a heading that is not the version. Update it before each release. -->
# FM 101 0.6.1-beta

New web pages for the controls. **The FM-1 itself plays and works exactly as in 0.6-beta:** if you have that, there is no need
to install this one. The new Controls tab works with it.

### New in 0.6.1

* **The Controls tab fits on one screen:** the main controls, a map of the sound that is also the menu, and an editor for the
  part you choose, with the live teacher's words beside it. **All controls** shows every one of them at once.
* **Undo, Compare and reset** on that page, envelopes you can drag, and everything by keyboard.
* **The emulator has the same controls beside it:** press Show controls. Change the sound from either side.
* After a save, the page says when it is really written.
* Fixed: before connecting, the sound picker did not match the values shown.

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
* **24 factory sounds,** eight of them new keyboards: Night Keys, Reed Piano, Clav Bite, Toy Piano, Harpsichord, Jazz Organ,
  Chapel and Soft Grand. 64 places for your own.
* **A rhythm generator:** arpeggio, chords, Euclid and Turing. It keeps your chord, so both hands are free for the knobs.
* **Every control on one page,** live over USB: the installer page's Controls tab, and beside the emulator.
* **An assistant** for the Claude desktop app, `FM-101.mcpb`, that knows the lessons and helps when you are stuck.
* Saving never clicks: it waits for silence. Wait for SAVED before you switch off.

### Which file

| File | What |
| --- | --- |
| `FM-101-0.6.1-beta-Installer.html` | The installer as one page, to keep. Open it in Chrome or Edge |
| `FM-101-0.6.1-beta.zip` | Everything: installer, emulator, guide, assistant, firmware and licences |
| `FM-101.mcpb` | The assistant. Double-click it with the Claude desktop app installed |
| `fm-101-0.6.1-beta.fwsc` | The firmware by itself |

### Tested on an FM-1

By one person, on one FM-1, with the development builds that led here:

| Check | Build | Result |
| --- | --- | --- |
| The rhythm generator, timed over USB at 120 and 180 BPM | 0.5-dev | All four in time, no note left sounding |
| Every page, the four rhythm pages among them | 0.5-dev | No problems |
| Playing the generator by hand, and tapping the tempo | 0.5-dev | Good |
| Lesson progress after the update from 0.4.1-dev | 0.5-dev | Kept |
| CPU with F10 playing chords by itself, 3 voices | 0.5-dev | 12 to 13% |
| The Ear Trainer, played over USB by the assistant | 0.4.1-dev | 9 rounds, 3 lost and 1 won, no problems |
| Starts, both cores at work | 0.4-dev | Yes |
| Every page button, checked over USB by the assistant | 0.4-dev | 14 presses, no problems |
| Every control: lowest, highest, middle and past each end | 0.4-dev | 55 controls, no problems |
| Every factory patch loads and is not EDITED | 0.4-dev | 16 patches, no problems. How they sounded: not reported |
| Every lesson, walked over USB as a learner would | 0.4-dev | 68 of 68 steps finished |
| Starts, both cores, CPU with 6 voices of F10 | 0.3-dev | Yes, 2 CORES, 15% |
| Saving under a ringing sound | 0.3-dev | No click, no flash |
| Key velocity | 0.3-dev | Works roughly, evened out since |
| The kick on the built-in speaker | 0.3-dev | Just enough |

### Not yet tested on an FM-1

* **0.6 and 0.6.1.** The firmware has passed every test on a computer. The eight new sounds were liked in a recording, but not yet played
  on an FM-1.
* The Controls tab over USB, old or new. It has been tested in Chrome against the firmware in the emulator. Not with a screen
  reader, a touchscreen or another browser.
* A MIDI keyboard in a lesson or feeding the rhythm generator.
* The newer FM-1s with the second kind of flash chip or screen. The firmware supports both.

### Coming from a development build

Sounds, settings and lesson progress stay. Going back from 0.5 or later to an earlier build loses settings and lesson
progress, but not sounds.

Unofficial: not made or endorsed by M-VAVE. MPL-2.0.
