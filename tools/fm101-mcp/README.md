# FM 101's assistant

It knows this synth and its Learning Hub. Ask Claude about the lesson you're in, what a word means, or why a step won't
finish, and it can see what your FM-1 shows and help. It can also work the FM-1 with you, and check that every page,
control, patch and lesson works.

## Use it

1. Install FM 101 0.4 or later on the FM-1, and plug it in over USB.
2. Double-click `FM-101.mcpb` (in `site/`) with the Claude desktop app installed, and choose Install.
3. Hold SEL and press HOME, start a lesson, and ask: *"What is this lesson about?"* or *"I'm stuck."*

On Windows only one program at a time can use the FM-1's MIDI port, so close the installer page meanwhile.

| It can | Tools |
| --- | --- |
| Help you learn | `lesson_guide`, `lesson_hint`, `glossary` |
| See the FM-1 | `fm1_status`, `read_screen`, `list_parameters`, `describe_sound`, `list_patches` |
| Work it with you | `set_parameters`, `press_button`, `turn_knob`, `play_notes`, `load_patch`, `save_patch`, `panic` |
| Check that it all works | `check_pages`, `check_controls`, `check_patches`, `check_rhythm`, `check_lessons`, `check_ear_trainer`, `check_everything` |

It teaches rather than does: you turn the knobs, unless you ask it to. It can't hear the FM-1, so it asks what you hear. It
saves a sound only when you ask. The checks of patches and lessons load patches and mark lesson steps as done, and the Ear Trainer's adds a star. The sound you
had comes back afterwards, unsaved changes too.

## How it fits together

| File | What |
| --- | --- |
| `server.mjs` | The tools: a Model Context Protocol server |
| `reference.mjs` | The notes on each lesson, the glossary, and where each control is |
| `lessons.json` | The lessons as data, made from `app/dsp/fm_lessons.c` by `tools/make_lessons_json.sh`. The tests fail if they differ |
| `sim.mjs` | The firmware itself in place of an FM-1 |
| `../../web/control/fm.js`, `../../app/remote.inc` | The messages, on the computer and in the firmware |
| `test_mcp.mjs` | Every tool, over the real protocol. It fails if a tool goes untested |
| `../make_mcpb.sh` | Makes `FM-101.mcpb`. The same files give the same bytes |

Without an FM-1: `node server.mjs --sim ../../app/build/emu/app.wasm`. From a checkout with one: `npm install` here, then
`node server.mjs`.
