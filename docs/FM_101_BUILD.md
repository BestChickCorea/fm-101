# FM 101 — Living Build Document

**Version 6 — 24 December 2026.** Released: 0.9-beta. It runs on an FM-1. Status of every part is in section 9.

## 1. Overview & Targets
* **Goal:** Educational 3-operator FM synthesizer firmware for the M-VAVE FM-1, a companion to Subtract 101.
* **The idea that matters most:** it talks you through what you are doing *as you do it*, and shows it live (section 6). The lessons come second.
* **Earlier projects are guides, not rules.** Subtract 101, Hivegrind FM1 and Evenkeel are used where they already solved a problem. FM 101 has its own patch format, limits and engine.
* **Compiler & Base:** the open LLVM toolchain (`pi32v2-llvm`) on `fm1-base` (`felucca-bsp`).
* **Web Suite:** single-file offline pages, same sites and layouts as before, in FM 101's own colours:
  * **Installer:** Web MIDI flasher with backup and restore.
  * **USB Control Page:** live controls for every parameter (from Hivegrind FM1's design). It is the installer page's Controls tab (`web/control/`), and shows the live teacher's words. Two layouts: One screen (the main controls, a map of the sound that is also the menu, and an editor for the part chosen) and All controls (every control at once, `#controls/all`). Undo, reset and Compare need nothing new in the firmware: Compare presses its SEL + FX. The emulator's page has the same controls, open under it (`#controls`; Side by side puts both on one screen), talking to the firmware in the page with the same messages. **What the page and the guide say is the firmware's:** the words under each control are the live teacher itself, compiled into the page (`tools/make_teacher.sh`); where each control is was found by turning every knob (`tools/make_controls.mjs`); the guide's tables are made from both (`tools/facts.py`), which also checks the README's and the pages' counts, lessons and sounds. `tests/run_tests.sh` fails when any of it drifts. After changing words, controls, pages, lessons or sounds, run the first two.
  * **Browser Emulator:** the firmware's own C99, compiled to WebAssembly.
  * **How-To Guide:** screenshots taken by the simulator.

## 2. Visual Identity & Color System
"Lab Amber" is retired: Subtract 101's default screen and Hivegrind FM1 are both amber already.

* **Signature Palette ("Orchid"):**

| Role | Colour | Where |
| :--- | :--- | :--- |
| Background | Deep violet `#140F24` | Screens, dark web pages |
| Carrier: what you hear | Orchid `#F25AC4` (light: `#FF96DC`) | Operator boxes, curves, values |
| Modulator: what bends it | Mint `#8CFFEA` | Operator boxes, sidebands, their envelopes |
| Lesson target | Yellow `#FFD93B` | Learning Hub targets; "waiting to save" |
| Text | `#F6F1FF`, quiet `#A79CC4` | |
| Web accent | Violet `#7B2D8E`, on dark pages `#F58AD6` | Links, buttons, focus |

* Carrier, modulator and target were chosen to stay distinct under simulated red-, green- and blue-blindness.
* **6 Themes:** Orchid (default), High Dark, High Light, Blueprint, Phosphor, Teal Wax.

## 3. Engine
* **Sample rate & phase:** 44,117.647 Hz, 32-bit phase, interpolated 512-point tables.
* **True phase modulation:** `sin(phase + mod)`. Pitch stays locked under deep modulation and feedback. Tested against the Bessel functions: sidebands are right to 0.00003.
* **Feedback:** operator 3, through the mean of its last two samples. The knob is shaped so 80% is a saw and only the last fifth climbs into noise.
* **Waves:** Sine, Half, Abs, Odd. Band-limited, eight tables each.
* **Index guard (new):** band-limited waves can't stop FM from aliasing, because modulation makes new high frequencies. Each note therefore gets only as much index as fits under half the sample rate. Middle C at ratio 2 keeps its full index of 8; C6 at ratio 7 is held back. Folded energy at full index stays under −50 dB in every register tested.
* **Voices:** 8, polyphonic or mono with glide. A stolen voice, a new algorithm and a new patch all fade over one 2.9 ms block, so none of them click.
* **Velocity:** per operator. On a modulator, harder is brighter. The stock keys are switches, so `fm1-base` only estimates it from how firmly a key makes contact, and on an FM-1 it "kind of works". By default FM 101 evens it out (52 to 112); FULL RANGE and FIXED are in the settings, and the bottom line shows the value. MIDI velocity is used as it is. **Nothing may depend on fine control of velocity from the FM-1's own keys.**

### Both cores, balanced
| Step | Core 0 | Core 1 |
| :--- | :--- | :--- |
| 1 | Notes, envelopes, LFO; deals out the voices | — |
| 2 | Half of the sounding voices | The other half |
| 3 | Sum, chorus, delay | — |
| 4 | Reverb, left | Reverb, right |
| 5 | Levels, limiter, output | — |

* No added latency. The output is the same bit for bit on one core or two (tested on two threads, 12,000 blocks).
* If the second core ever stops answering, the FM-1 plays on with one.
* Cost on a computer: about 1,230 instructions a frame for 8 voices with all effects, before the split. Subtract 101's six voices with effects take about 1,680. **On an FM-1: 15% CPU with 6 voices of F10 Brass Stack** (0.3-dev).

## 4. Saving never interrupts the sound
A flash write stops the chip for a moment: a click or gap in the sound, and a flash from whichever lights were on.

1. **SAVE keeps the sound in memory at once.** It plays from there straight away. The screen says "KEPT. WRITES WHEN THE SOUND STOPS".
2. **The write waits** until no key is held, no note or echo has sounded for half a second, no MIDI note is waiting, and nothing has been touched for 0.7 s.
3. **The lights go out first,** for one full scan of the panel, so none can flash.
4. **Then it says "SAVED. SAFE TO SWITCH OFF".** A failed write is tried again, not lost.

The same rule covers settings, the last sound used and the octave. Switching off while it still says "KEPT" loses that save: the wait is the price of never clicking.

## 5. Operators, Algorithms & Patch
### Each operator
1. **Ratio** (48 steps, `0.50` to `16.00`: whole and half numbers, and the bell ratios 1.41, 2.76, 3.73, 5.40, 8.93, 13.34) or **Fixed Hz** (`20` to `4000`).
2. **Fine:** −50 to +50 cents.
3. **Level:** a carrier's volume, or a modulator's index (`0` to `8`).
4. **Velocity, Wave, Attack, Decay, Sustain, Release.**

### The 5 algorithms
1. **Add (`1 + 2 + 3`):** three carriers, no FM. Organ drawbars.
2. **Pair + 1 (`(2 → 1) + 3`):** electric pianos, bass and sub.
3. **Y-Sum (`(2 + 3) → 1`):** two sets of sidebands in one voice.
4. **Split (`3 → (1 + 2)`):** two carriers that move together.
5. **Stack (`3 → 2 → 1`):** brass, metal, noise.

### The patch: 96 bytes
* Own format, own magic (`FM01`), checksum, 24 bytes spare. 64 user sounds in two flash objects.
* **49 parameters.** Lessons keep their permissions in a full 64-bit mask, so all of them fit.
* **The Home macros are real, saved parameters:** Brightness (all indices), Feedback, Mod Decay (all modulator decays) and Output. Lessons can set and check them like any other.

## 6. The live teacher
### It says what is happening
* The line under the page describes the sound **at this value, in this wiring**. It is not a label for the knob.
  * Ratio 2.00: "Twice OP 1: only odd harmonics. Hollow, like a clarinet or a square."
  * Ratio 2.76: "Not a whole multiple: the harmonics don't line up with the key. This is how bells are made."
  * Index near 2.4: "OP 1's own pitch almost vanishes. All its energy is in the new harmonics."
    (said only at ratios where the engine shows it: a test checks all 48)
* It knows when a knob can't be heard yet and says why: "OP 2's index is 0, so this changes nothing yet."
* The screen reader speaks the same line.
* **Rule:** a new parameter isn't finished until the coach has something different to say across its range. A test checks every parameter, value and algorithm (45,380 states), and that every line fits the screen.

### It shows what is happening
Turning a control brings up the picture it affects, on any page, then returns after about two seconds.

| You turn | The screen shows, live |
| :--- | :--- |
| Algorithm | The wiring, each operator glowing as it sounds |
| Ratio, Fine, Level, Feedback, Brightness | The harmonics sounding now, with marks where this operator puts new ones |
| Wave | The operator's own shape |
| Attack to Release, Mod Decay | All three envelopes, with dots that follow the newest note |
| LFO | The wave, and where it is |
| Delay, Reverb, Glide | The echoes, the tail, the slide |

## 7. Panel
* **SELECT** sounds, **ALGORITHM** wiring, **PRESETS** which operator: these work from every page.
* **HOME:** Brightness, Feedback, Mod Decay, Output.
* **EDIT** (again: next operator): Ratio, Fine, Level, Wave. Hold **SEL**: Fixed pitch, Velocity.
* **ENV** (again: next operator): Attack, Decay, Sustain, Release.
* **LFO, FX** (echo and chorus, then reverb)**, SEQ** (voices, glide)**, GLO** (settings).
* **SAVE**; **SEL + SAVE** starts from one sine; **SEL + FX** compares A and B.

## 8. Learning Hub & Accessibility
### The 15 lessons (built): SEL + HOME
68 short steps on the normal pages. The words under the knobs say what to do. While a knob turns, the live teacher speaks there instead. When the step is done, the words say what you just heard.

| | Chapter | Steps | Teaches |
| :--- | :--- | :--- | :--- |
| 1 | Getting Around | 5 | The panel, and how the synth talks to you |
| 2 | Adding Sines | 5 | Organ harmonics and beating |
| 3 | The Index | 4 | One wave bends another: brightness from nothing |
| 4 | Ratios in Tune | 5 | Brass, clarinet and tines, from one knob |
| 5 | Bells | 4 | Ratios that clash on purpose |
| 6 | Loudness in Time | 4 | Attack, decay, sustain, release |
| 7 | Brightness in Time | 4 | Plucks, picks and brass swells |
| 8 | Touch and Glide | 4 | Velocity, mono and sliding |
| 9 | Feedback and Waves | 5 | Sine, saw and noise from one operator |
| 10 | Two into One | 3 | A mallet and its bell |
| 11 | One into Two | 3 | Doubling and vowel-like peaks |
| 12 | The Stack | 4 | Harmonics of harmonics, and taming them |
| 13 | Movement | 5 | Vibrato, wah, tremolo and a robot |
| 14 | Drums | 5 | A kick, then a snare |
| 15 | Finishing | 8 | Echo, chorus, reverb, level, and two sounds to mend |

* **The target is yellow:** on the knob, over the harmonics, and dotted on the envelopes. PLAY plays the target, then yours.
* **One thing at a time:** in a step with a target, only its own knob changes the sound. Pages, keys and SEL + FX always work.
* **OCT+** next or skip, **OCT−** back, **SEL + SAVE** starts the step again. Progress is saved by the wait-for-silence rule.
* **The last two steps are repairs by ear:** a broken Tube Bell and a broken Brass Stack, with hints for as long as they are needed.
* **Rule:** a new parameter isn't finished until a step teaches it.
* **Tested on every build:** all 27 kinds of parameter are taught; every step begins off its target; every change can be heard in the engine; every text fits; and all 68 steps are completed with the panel's own knobs and buttons.

### Ear Trainer (built): in the Hub, below the lessons
You hear a target, then your own sound, and rebuild the target on the normal pages.

| Tier | A round changes | Starts from |
| :--- | :--- | :--- |
| 1 One thing | One of 10 kinds: ratio, index, wiring, feedback, brightness decay, attack and release, wave, LFO target, LFO shape, beating | A simple sound |
| 2 Two or three | One of 6 groups: ratio + index, wiring + feedback, brightness in time, loudness in time, a movement, an organ | A simple sound |
| 3 Whole sound | Everything in a factory sound | One sine |

* **Controls:** PLAY listens, OCT+ checks (three tries), OCT− deals another, SEL + SAVE restarts the round, HOME leaves.
* **A miss teaches.** It says how the target differs in what you hear ("The target is brighter: it has more harmonics than yours."), never the answer.
* **The answer explains.** After a star or three tries, target values show in yellow on the knobs, envelopes and harmonics, with the live teacher's line for that value.
* **It scores the sound, not the knob.** An index matched with Brightness counts, and so do operators that swapped places in a wiring where they sound the same. Silent settings, velocity and output level are ignored. A stray change costs points.
* **At the last level the wiring and every part's pitch must be right,** or it stops at 80%. Without that, one wrong ratio hardly shows among 49 settings, and Glass EP passed for Warm Tines. Tested: no factory sound passes for another.
* **85% earns a star.** Stars are saved in the settings, by the same wait-for-silence rule.
* **Covered while the target plays:** pictures and scope, so the ears do the work.
* **Tested:** 1,200 dealt rounds each begin under 70%, and following the hints always reaches the target. In the engine, every kind of round can be told apart from its starting sound.

### Next
* **Parity with Subtract 101:** envelope sonification. (Zoom and sound cues are in from 0.8: `app/zoom.inc`, `app/cue.inc`. Its tests hold every word there is to the two larger faces.) Already in: screen reader text, Low Motion, ear comfort, high-contrast themes, scope, harmonics, CPU meter.

## 9. Status & build order
| | Part | State |
| :--- | :--- | :--- |
| 1 | Patch format, parameters, engine, effects, both cores | Done, tested on a computer |
| 2 | Live coach and live pictures | Done |
| 3 | Pages, themes, save-in-silence, A/B, MIDI in and out | Done, tested in the simulator |
| 4 | Firmware package, emulator, installer, short guide | Done |
| 5 | First run on an FM-1: load, both cores, velocity feel, saving | Done with 0.3-dev, results below |
| 6 | Factory sounds: 48, all there is for 1.0. Up to 64 later | Started |
| 7 | Ear Trainer | Done, tested in the simulator |
| 8 | The 15 lessons | Done, tested in the simulator |
| 9 | Rhythm generator (ARP, PLAY) | Done. In time on an FM-1 with 0.5-dev (section 11) |
| 10 | Zoom, earcons, sonification | |
| 11 | The controls over USB, and the assistant | Done. All its checks passed on an FM-1 with 0.4-dev (section 10) |
| 12 | USB Control Page | Done, as the installer's Controls tab. Tested in Chrome, and on an FM-1 with 0.8-dev |
| 13 | GitHub build and tests on every push | Done: 0.4-dev built and passed on GitHub |
| 14 | Releases, web site | Done (section 14) |

### First run on an FM-1 (0.3-dev, 23 December 2026)
| Check | Result |
| :--- | :--- |
| Starts, second core | Yes, 2 CORES |
| CPU, F10 | 15% with 6 voices |
| Saving under a ringing bell | No click, no flash |
| Key velocity | Works roughly: it is an estimate. Evened out in 0.3.1-dev |
| Built-in speaker, the kick lesson | Just enough. Leave its level alone |

**Still to check:** 8 keys held give VOICES 8 (they do in the simulator); how EVEN velocity feels.

## 10. The assistant
An extension for the Claude desktop app (`FM-101.mcpb`, from `tools/fm101-mcp/`) that knows this synth and its Learning Hub.

* **Learning first:** `lesson_guide` explains the lesson, `lesson_hint` says which knob, which way and about how far, `glossary` has the words of FM.
* **It teaches rather than does.** The learner turns the knobs. It can't hear the FM-1, so it says what to listen for and asks. It never saves unless asked.
* **It works the FM-1 too:** every control by name, buttons, knobs, notes, patches, and the screen in words.
* **It can check that everything works:** every page, control, patch and lesson. The lessons are walked as a learner would, from the lessons' own data.

### How it talks to the firmware
* `app/remote.inc` answers over USB SysEx (`F0 7D 46 4D`). The firmware describes its own controls, so nothing can drift from it.
* A computer does what a hand does: the same locks in a lesson, the same live picture and words for each change.
* If the computer goes quiet for 12 s, any button or note it holds is let go.

### Rules it added
* **Every note counts alike,** from the keys, a MIDI keyboard or a computer (`played()` in `panel.inc`). Lesson 1's first step had counted only the FM-1's own keys. PLAY's own phrase doesn't count.
* **A changed lesson needs `tools/make_lessons_json.sh`.** The tests fail if the assistant's copy differs, and a new chapter needs a note in `reference.mjs`.
* **The FM-1's C library is tiny** (no `strlen`): `tests/libc_check.py` finds what a computer's build would hide.
* **The checks were themselves checked:** a build with six faults put in on purpose had all six reported.

## 11. The rhythm generator
`app/dsp/fm_gen.[ch]`, from Subtract 101's: Arpeggio, Chords, Euclid, Turing. PLAY starts and stops it, ARP goes round its pages.

* **Why it is here:** FM is learned by turning a knob while something plays. The generator keeps the last chord after the keys are let go, so both hands are free. PLAY with nothing held plays a C chord, so there is always something to hear.
* **Its clock counts rendered samples,** in 256ths, in the audio interrupt. What is left over is carried, so the tempo can't drift. A step begins with its block (2.9 ms), never inside one.
* **Every keyboard feeds it alike:** `note_in()` in `panel.inc` takes the keys', MIDI's and the computer's notes.
* **Nothing is written while it runs.** Its settings and saved sounds wait until it stops and the sound has died away.
* **Its settings are not the patch's.** They live in the settings, version 2: version 1's 32 bytes unmoved, then 18 more. Older settings are read and carried over (`tests/data/settings-0.4.1.fm101bak`).
* **The rule for the live teacher holds:** every value has words, tested.
* Not taught in a lesson yet: the course is about the sound. To decide after 1.0.

## 12. After 1.0
What REC does. A lesson on the generator. MIDI clock in and out.

## 13. The factory bank
* **Grown at the end only.** Lessons 1 and 15 and the assistant's notes name sounds by number, so F01 to F16 never move.
* **A saved place is a number past the factory bank,** so the settings keep the bank's size as it was (`bank`) and move the place when it grows.
* **Every sound is measured** (`tests/engine/test_bank.c`): level within 0.6 dB of -17 (basses -20), balanced over the keyboard, at least 6 dB from its nearest neighbour. The first Night Keys failed that: it was Warm Tines again. And no two share a wiring and all their ratios, or the Ear Trainer could take one for the other: the first Growl Bass and Slap Bass failed that.
* **A new sound shows a lesson.** F25 to F28 are the index, brightness in time, feedback and the stack. F29 to F32 are movement, bells, two into one and ratios in tune. F33 to F48 fill in the rest, so every lesson has sounds that show it. The lesson's last words name the sound; `tools/fm101-mcp/reference.mjs` says what to try on it, and the guide's table is made from that.
* **Numbers can't say whether a sound is good.** Each group is listened to before the next.

## 14. Releases and the web page
* **The plugin** (`plugin/README.md`) is the firmware, not a second synth: nothing in it may work differently from the FM-1's. It is built for a
  release from the same tag, tested on each system, and signed by `release.yml`. Version numbers are shared.
1. Name the version in `docs/release-notes.md`'s heading, and say what was and was not tested.
2. On GitHub: Actions, Release, Run workflow. It makes the tag and starts itself again on it. There The Firmware Hub's shared builder (`zvenson/fm1-build`) builds with `tools/release_files.sh`, runs every test on those files and signs them, and they are published once the signatures are checked. If it fails, re-run the failed jobs of the run on the tag. A suffix makes it a pre-release.
3. The web page follows by itself, from the release's own files: https://bestchickcorea.github.io/fm-101/ (`tools/make_site.py`, `web/index.html`).

* **The identity goes up with X.Y.Z,** and the suffix is not in it: after 0.6-beta comes 0.6.1-beta or 0.7-beta, never a second 0.6.
* `app.h` holds the next development version, so a build of your own is never taken for a release.
