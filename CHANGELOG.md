# Changelog

What changed in the code, from 0.8.1 on. What each release has, and what was tried on a real FM-1, is in
[docs/release-notes.md](docs/release-notes.md) and on the [releases page](https://github.com/BestChickCorea/fm-101/releases).

## 0.9-beta

The firmware's code is 0.8.2's.

* **FM 101 as a plugin** (`plugin/`): VST3 for macOS, Windows and Linux, AU for macOS. The emulator's `app.wasm` turned into C, so its
  sound is the emulator's, sample for sample. `.github/workflows/plugin.yml` builds and tests it; the release signs it and adds it.
* The release starts the web page's workflow itself.

## 0.8.2-beta

The firmware's code is 0.8.1's.

* **Releases are built and signed by The Firmware Hub's shared builder** (`.github/workflows/release.yml`, `tools/release_files.sh`).
  Every push builds and tests the same way.
* `fmhub.json`: FM 101's card on the hub.

## 0.8.1-beta

### Fixed

* **PLAY in the lessons and the Ear Trainer could play nothing.** Pressed at the wrong moment, the phrase was over before it
  began. Its start was stamped just after the screen's frame had read the clock, and subtracted unsigned that is 49 days ago.
* **A screen reader could be told a knob's value at the first click,** not once it had settled. The same cause.
* The other checks of how long ago something was are signed too, so a time just ahead of the clock counts as recent: the
  computer last heard (USB), the panel last touched, the lights put out before a save, and a lesson's target held. No fault
  is known from these in FM 101. The first is the one that let go of the computer's SEL in Ohmblobs.

### Tests

* `app/tests/computer.txt`: SEL + a button, SEL + a knob and PLAY, sent from the computer, at every millisecond of a frame, with
  the frame's clock late as it can be on an FM-1.
