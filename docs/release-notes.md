<!-- What changed, what was tried on a real FM-1 and with which build, and what was not. Update it before each release. -->
# FM 101 0.6-dev

### New in 0.6-dev

* **Eight keyboard sounds,** F17 to F24: Night Keys, Reed Piano, Clav Bite, Toy Piano, Harpsichord, Jazz Organ, Chapel and
  Soft Grand. The first of 48.
* **Your place in the list is kept** when the factory bank grows: U01 stays U01.

### New in 0.5-dev

* **A rhythm generator.** PLAY starts it, ARP shows its four pages: Arpeggio, Chords, Euclid and Turing. It keeps your chord
  after you let go, so you can turn knobs with both hands and hear what they do. The live teacher explains its settings too.
* **Tempo** by knob (SEL + KNOB 4) or by tapping SEL + PLAY. Nothing is written to memory while it plays.
* The Controls page has all of it, with a Play button. The assistant can work it, and check that it keeps time.
* The teacher's decimals no longer use a 64-bit multiply beside memory loads, which this chip can get wrong now and then.

### New in 0.4.1-dev

* **Controls on the installer page.** A new tab with every control, live over USB, and the FM-1's own words about what you
  change. Turn a knob on the FM-1 and the page follows.
* **A wrong answer can no longer win in the Ear Trainer.** At its last level Glass EP passed for Warm Tines and the other way
  round, and Marimba for Warm Tines, because one wrong ratio barely showed among 49 settings. The wiring and every part's
  pitch must now be right.
* **The assistant can check the Ear Trainer** too: a round lost at each level, with its hints and answer, and one won.

### New in 0.4-dev

* **An assistant.** `FM-101.mcpb` lets Claude, in the Claude desktop app, follow you through the Learning Hub: what the lesson
  is about, what to listen for, a hint when a step is stuck, and what the words of FM mean. It can work the FM-1 with you too,
  and check that every page, control, patch and lesson works.
* **FM 101 answers a computer over USB.** Every control by name, the buttons, knobs and notes, and the screen in words.
* **A MIDI keyboard counts as playing.** Lesson 1's first step counted only the FM-1's own keys, so with a MIDI keyboard it
  never finished. A note from a keyboard now also stops a playing phrase, moves the pictures and shows its velocity, as a key does.

### Tested on a computer (0.6-dev)

* Every factory sound: level with the others within 0.6 dB, balanced from C3 to C6 (basses from C2), and unlike every other.
* The rhythm generator: a minute at each of 54 speeds, less than a fiftieth of a note out; every value of every setting; no
  note left sounding; nothing written while it plays.
* Settings and lesson progress saved by 0.4.1-dev, brought over by an update and by a backup.
* The Ear Trainer played 60 times over by the assistant's check, and every factory sound scored against every other.
* The Controls tab, in Chrome, against the firmware running in the emulator.
* The engine, the coach, the lessons, the Ear Trainer, the panel, saving, and MIDI notes in lessons.
* Through the assistant, on the firmware running in the emulator: 14 page button presses, 55 controls, 16 factory patches
  played and measured, and all 68 lesson steps done as a learner would. No problems.

### Tested on an FM-1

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

* 0.6-dev itself. The new sounds have been measured, not heard.
* A MIDI keyboard feeding the rhythm generator.
* The Controls tab.
* How the evened-out key velocity feels, and how the 16 patches sound beside each other.
* The lessons with real hands: the check used the same buttons and knobs, pressed over USB.
* A MIDI keyboard in a lesson.

### Your sounds and settings

They stay through the update from any earlier build. Going back from 0.5 to an earlier build loses settings and lesson
progress, but not sounds. Back up first all the same.
