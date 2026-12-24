<!-- What changed, what was tried on a real FM-1 and with which build, and what was not. Update it before each release. -->
# FM 101 0.4-dev

### New

* **An assistant.** `FM-101.mcpb` lets Claude, in the Claude desktop app, follow you through the Learning Hub: what the lesson
  is about, what to listen for, a hint when a step is stuck, and what the words of FM mean. It can work the FM-1 with you too,
  and check that every page, control, patch and lesson works.
* **FM 101 answers a computer over USB.** Every control by name, the buttons, knobs and notes, and the screen in words.
* **A MIDI keyboard counts as playing.** Lesson 1's first step counted only the FM-1's own keys, so with a MIDI keyboard it
  never finished. A note from a keyboard now also stops a playing phrase, moves the pictures and shows its velocity, as a key does.

### Tested on a computer (0.4-dev)

* The engine, the coach, the lessons, the Ear Trainer, the panel, saving, and MIDI notes in lessons.
* Through the assistant, on the firmware running in the emulator: 14 page button presses, 55 controls, 16 factory patches
  played and measured, and all 68 lesson steps done as a learner would. No problems.

### Tested on an FM-1

| Check | Build | Result |
| --- | --- | --- |
| Starts, both cores, CPU with 6 voices of F10 | 0.3-dev | Yes, 2 CORES, 15% |
| Saving under a ringing sound | 0.3-dev | No click, no flash |
| Key velocity | 0.3-dev | Works roughly, evened out since |
| The kick on the built-in speaker | 0.3-dev | Just enough |

### Not yet tested on an FM-1

* 0.4-dev itself: that it starts, and the evened-out velocity from 0.3.1-dev.
* The assistant over USB: pages, controls, patches, lessons.
* A MIDI keyboard in a lesson.

### Your sounds and settings

They stay through the update from 0.3-dev or 0.3.1-dev: nothing stored has changed. Back up first all the same.
