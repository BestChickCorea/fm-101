// SPDX-License-Identifier: MPL-2.0
// Every tool of the assistant, over the real protocol, against the firmware itself. It fails if a tool goes untested.
//   node test_mcp.mjs [app.wasm] [-v]
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { CHAPTERS, GLOSSARY } from './reference.mjs';
const here = fileURLToPath(new URL('.', import.meta.url)), wasm = process.argv.slice(2).find(x => x[0] !== '-') || here + '../../app/build/emu/app.wasm';
const p = spawn(process.execPath, [here + 'server.mjs', '--sim', wasm], { stdio: ['pipe', 'pipe', 'inherit'] });
const waiting = new Map(), used = new Set(); let id = 0, ok = 0, bad = 0, progress = 0;
createInterface({ input: p.stdout }).on('line', s => { const m = JSON.parse(s); if (m.method === 'notifications/progress') progress++; else waiting.get(m.id)?.(m); });
p.on('exit', c => { if (c) { console.log(`FAIL the server stopped (${c})`); process.exit(1); } });
const rpc = (method, params) => new Promise(r => { const i = ++id; waiting.set(i, r); p.stdin.write(JSON.stringify({ jsonrpc: '2.0', id: i, method, params }) + '\n'); });
const check = (good, what) => { good ? ok++ : (bad++, console.log(`FAIL ${what}`)); };
async function tool(name, args, want, { fails = false, not, _meta } = {}) {
  used.add(name);
  const m = await rpc('tools/call', { name, arguments: args, _meta }), t = m.result?.content[0].text ?? JSON.stringify(m.error);
  check(!!m.result?.isError === fails && want.test(t) && !not?.test(t), `${name} ${JSON.stringify(args)}\n  ${t}\n  expected ${want}${not ? ` and not ${not}` : ''}`);
  if (process.argv.includes('-v')) console.log(`> ${name} ${JSON.stringify(args)}\n${t}\n`);
  return t;
}

/* how it presents itself */
const init = (await rpc('initialize', { protocolVersion: '2025-06-18', capabilities: {}, clientInfo: { name: 'test', version: '1' } })).result;
const { tools } = (await rpc('tools/list')).result;
check(init.serverInfo.name === 'fm-101', 'its name');
check(/Teach rather than do/.test(init.instructions) && /can't hear/.test(init.instructions) && /Never save a patch unless they ask/.test(init.instructions), 'its instructions');
check(!/\bQA\b|qa_|quality assurance/i.test(JSON.stringify([init, tools])), '"QA" in its instructions or tools');
check(tools[0].name === 'lesson_guide', 'learning comes first');
check((await rpc('nonsense')).error.code === -32601, 'an unknown method');
check((await rpc('tools/call', { name: 'nonsense' })).error.code === -32602, 'an unknown tool');

/* the FM-1 */
await tool('fm1_status', {}, /Patch: F02 GLASS EP\.\nPage: Home\.[^]*both cores/, { not: /EDITED|Learning Hub/ });
await tool('read_screen', {}, /^F02 GLASS EP\. HOME\. 2 PAIR\+1\. K1 BRIGHTNESS 100%/);
const list = await tool('list_parameters', {}, /op1\.ratio \(OP 1 RATIO\)[^]*settings\.low_motion/);
check(!/undefined|NaN/.test(list) && list.split('\n').length === 73, 'every control has words and a place');
await tool('list_parameters', { search: 'feedback' }, /^feedback \(FEEDBACK\): 0% now\. 0% to 100%, stored as 0 to 127\. Home page \(HOME\): KNOB 2\.$/);
await tool('list_parameters', { search: 'zebra' }, /Nothing matches/, { fails: true });
await tool('describe_sound', {}, /F02 GLASS EP\.[^]*Operator 2 \(bends 1\): ratio x14\.00[^]*brightness = 100%/);
/* values as people say them */
await tool('set_parameters', { changes: [{ name: 'op2.ratio', value: 'x3.5' }, { name: 'algorithm', value: 5 }, { name: 'op2.level', value: '2.4' }, { name: 'op1.decay', value: '1.2 s' }, { name: 'lfo.wave', value: 's&h' }, { name: 'feedback', value: 101 }] },
  /op2\.ratio is now x3\.50\nalgorithm is now 5 STACK\nop2\.level is now 2\.4\d?\nop1\.decay is now 1\.2 s\nlfo\.wave is now S&H\nfeedback is now 80%/);
await tool('set_parameters', { changes: [{ name: 'op3.ratio', value: 1.41 }, { name: 'algorithm', value: 'split' }, { name: 'op1.pitch_mode', value: 'FIXED' }, { name: 'op1.fixed_hz', value: '650 Hz' }] }, /op3\.ratio is now x1\.41\nalgorithm is now 4 SPLIT\nop1\.pitch_mode is now FIXED\nop1\.fixed_hz is now 6[2-7]\d Hz/);
await tool('describe_sound', {}, /EDITED[^]*Operator 1 \(heard\)[^]*level \d+%[^]*Operator 3 \(bends 1 and 2\)/);
/* a level reads as a loudness or an index by the wiring, and a value given in words follows it */
await tool('set_parameters', { changes: [{ name: 'op2.level', value: '50%' }, { name: 'algorithm', value: 2 }, { name: 'op2.level', value: '8' }] }, /op2\.level is now 50%\nalgorithm is now 2 PAIR\+1\nop2\.level is now 0\.0\d/);
await tool('set_parameters', { changes: [{ name: 'feedback', value: 500 }] }, /feedback is now 100% \(it goes no further\)/);
await tool('set_parameters', { changes: [{ name: 'op2.wave', value: 'banjo' }] }, /not one of its values \(SINE, HALF, ABS, ODD\)/, { fails: true });
await tool('set_parameters', { changes: [{ name: 'cutoff', value: 1 }] }, /No control named cutoff/, { fails: true });
await tool('set_parameters', {}, /"changes" is missing/, { fails: true });
await tool('read_screen', {}, /EDITED/);
await tool('fm1_status', {}, /F02 GLASS EP, EDITED \(not saved\)/);
await tool('play_notes', { notes: [60, 64, 67], seconds: 0.5 }, /Measured: -\d+(\.\d)? dB/);
await tool('press_button', { button: 'EDIT' }, /Page: Operator \d/);
await tool('press_button', { button: 'FX', with: 'SEL' }, /playing A: as saved/);
await tool('press_button', { button: 'FX', with: 'SEL' }, /EDITED/);
await tool('turn_knob', { knob: 'PRESETS', clicks: 2 }, /PRESETS turned \+2\.\n[^]*OPERATOR 3/);
await tool('press_button', { button: 'GLO' }, /Page: Settings/);
await tool('read_screen', {}, /SETTINGS\. > THEME/);
await tool('press_button', { button: 'HOME' }, /Page: Home/);
await tool('press_button', { button: 'ARP' }, /Page: Arpeggio/);
await tool('press_button', { button: 'PLAY' }, /The rhythm generator is playing: ARP, 110 BPM/);
await tool('read_screen', {}, /ARPEGGIO\.[^]*K1 PATTERN UP\.[^]*PLAYING AT 110 BPM/);
await tool('set_parameters', { changes: [{ name: 'rhythm.tempo', value: 90 }, { name: 'rhythm.generator', value: 'euclid' }, { name: 'euclid.hits', value: 5 }] }, /rhythm\.tempo is now 90 BPM\nrhythm\.generator is now EUCLID\neuclid\.hits is now 5/);
await tool('read_screen', {}, /EUCLID\.[^]*5 in 8: the cinquillo/);
await tool('press_button', { button: 'PLAY' }, /Page: Euclid/, { not: /is playing/ });
await tool('set_parameters', { changes: [{ name: 'rhythm.tempo', value: 110 }, { name: 'rhythm.generator', value: 'ARP' }] }, /ARP/);
await tool('press_button', { button: 'HOME' }, /Page: Home/);
await tool('list_patches', {}, /^F01 INIT SINE\n[^]*F16 STEEL HIT\nF17 NIGHT KEYS\n[^]*F28 METAL BASS\nU01 [^]*\nU64 /);
await tool('save_patch', { slot: 'F01' }, /can't be saved over/, { fails: true });
await tool('save_patch', { slot: 'U65' }, /no slot/, { fails: true });
await tool('save_patch', { slot: 'U05', name: 'my bell' }, /Kept as U05 MY BELL \(U05 INIT SINE was there\)/);
await tool('load_patch', { slot: 'F12' }, /Loaded F12 FORMANTS/);
await tool('load_patch', { slot: 'u05' }, /Loaded U05 MY BELL/);
await tool('load_patch', { slot: 'X9' }, /no slot/, { fails: true });
await tool('load_patch', { slot: 'F2' }, /Loaded F02 GLASS EP/);
await tool('panic', {}, /Silent/);

/* helping a learner */
await tool('lesson_guide', {}, /Not in a lesson now[^]*hold SEL and press HOME[^]*1 GETTING AROUND[^]*15 FINISHING/);
await tool('lesson_guide', { chapter: 5 }, /Lesson 5, BELLS\.[^]*The idea:[^]*Listen for:[^]*In music:[^]*F07 TUBE BELL[^]*Its steps[^]*4 Shorten it/, { not: /Now: step/ });
await tool('lesson_guide', { chapter: 16 }, /from 1 to 15/, { fails: true });
await tool('lesson_hint', {}, /Not in a lesson step/);
await tool('glossary', { word: 'Index' }, /bends its carrier/);
await tool('glossary', { word: 'carriers' }, /you hear/);
await tool('glossary', { word: 'flux' }, /not in the glossary/, { fails: true });
for (const w of ['carrier', 'modulator', 'ratio', 'index', 'operator', 'algorithm', 'feedback', 'envelope']) check(GLOSSARY[w], `the glossary has ${w}`);
await tool('press_button', { button: 'HOME', with: 'SEL' }, /In the Learning Hub's menu, on Lesson 1, GETTING AROUND/);
await tool('lesson_guide', {}, /The Hub's menu is open, on Lesson 1/);
await tool('check_controls', {}, /Leave it with HOME first/, { fails: true });
await tool('check_pages', {}, /Leave it with HOME first/, { fails: true });
await tool('load_patch', { slot: 'F01' }, /in the Learning Hub/, { fails: true });
await tool('press_button', { button: 'OCT+' }, /In Lesson 1, GETTING AROUND, step 1 of 5\./);
await tool('lesson_hint', {}, /Play any key, on the FM-1 or on a MIDI keyboard/);
await tool('play_notes', { notes: [60], seconds: 0.2 }, /Played 60/);
await tool('lesson_hint', {}, /It is done\.[^]*OCT\+ goes on/);
await tool('press_button', { button: 'OCT+' }, /step 2 of 5\./);
await tool('lesson_guide', {}, /Now: step 2 of 5\. The screen says:/);
await tool('lesson_hint', {}, /BRIGHTNESS\. Home page \(HOME\): KNOB 1\.[^]*100% now, and the step wants 156%[^]*up, clockwise, about 36 clicks/);
await tool('set_parameters', { changes: [{ name: 'feedback', value: 20 }] }, /it stayed there: this lesson step leaves another knob free/);
await tool('press_button', { button: 'EDIT' }, /Page: Operator/);
await tool('lesson_hint', {}, /They are on Operator 1 now, so open the right page/);
await tool('press_button', { button: 'HOME' }, /Page: Home\.\nIn Lesson 1/);
await tool('turn_knob', { knob: 'K1', clicks: 40 }, /K1 BRIGHTNESS 162%/);
await tool('lesson_hint', {}, /down, anticlockwise, about 4 clicks/);
await tool('turn_knob', { knob: 'K1', clicks: -4 }, /K1 BRIGHTNESS 156%/);
await tool('lesson_hint', {}, /That is on the target/);
await tool('play_notes', { notes: [60], seconds: 0.6 }, /Played/);
await tool('lesson_hint', {}, /It is done/);
await tool('press_button', { button: 'HOME' }, /menu/);
/* the last step: a sound to mend by ear, told only when asked */
await tool('turn_knob', { knob: 'SELECT', clicks: 14 }, /LESSON 15: FINISHING/);
await tool('press_button', { button: 'OCT+' }, /Lesson 15, FINISHING, step 1 of 8/);
for (let i = 2; i <= 7; i++) await tool('press_button', { button: 'OCT+' }, new RegExp(`step ${i} of 8`));
await tool('lesson_hint', {}, /TUBE BELL[^]*2 things were changed, on operator 2\./, { not: /in the real one/ });
await tool('lesson_hint', { show_answer: true }, /OP 2 RATIO: x2\.00 now, x3\.50 in the real one[^]*OP 2 LEVEL/);
await tool('press_button', { button: 'HOME' }, /menu/);
await tool('turn_knob', { knob: 'SELECT', clicks: 9 }, /EAR TRAINER: WHOLE SOUND/);
await tool('press_button', { button: 'OCT+' }, /In the Ear Trainer, WHOLE SOUND, 3 tries left/);
await tool('lesson_hint', {}, /In the Ear Trainer[^]*3 tries left/);
await tool('press_button', { button: 'HOME' }, /./);
await tool('press_button', { button: 'HOME' }, /Patch: F02 GLASS EP/);

/* the checks, on a sound with unsaved changes, which must be there afterwards */
await tool('set_parameters', { changes: [{ name: 'op2.level', value: 99 }] }, /op2\.level is now/);
await tool('check_pages', {}, /Every page button[^]*FX Reverb[^]*\nNo problems\.$/);
await tool('check_controls', {}, /^73 controls \(49 of the sound, 6 settings, 18 of the rhythm generator\)[^]*\nNo problems\.$/);
await tool('check_rhythm', {}, /^The four rhythm generators[^]*ARP 40, CHORDS 30, EUCLID 20, TURING 20[^]*unsaved changes[^]*\nNo problems\.$/);
await tool('check_patches', { seconds: 0.3 }, /^28 factory patches[^]*F02 GLASS EP is back, with its unsaved changes[^]*Measured in the emulator[^]*\nNo problems\.$/);
await tool('check_lessons', { chapters: [5, 15] }, /^2 lessons opened[^]*12 steps walked, 12 of them[^]*\nNo problems\.$/);
await tool('check_lessons', { chapters: [0] }, /from 1 to 15/, { fails: true });
await tool('check_ear_trainer', {}, /^\d+ rounds dealt[^]*6 hints[^]*one was won with F\d\d [^]*\nNo problems\.$/);
await tool('check_everything', {}, /^## Pages[^]*## Controls[^]*## Rhythm[^]*## Patches[^]*## Lessons\n15 lessons[^]*68 steps walked, 68 of them[^]*3 levels[^]*## Ear Trainer\n\d+ rounds[^]*\nNo problems\.$/, { _meta: { progressToken: 'x' } });
check(progress > 0, 'progress is told during a long check');
await tool('list_parameters', { search: 'op2.level' }, /4\.86 now/);
await tool('fm1_status', {}, /F02 GLASS EP, EDITED[^]*Page: Home[^]*Notes sounding: 0/);

/* the notes name only what is there: every F number with its own name, every word defined, a note for every lesson */
const names = (await tool('list_patches', {}, /./)).split('\n'), plan = JSON.parse(readFileSync(here + 'lessons.json', 'utf8')).chapters;
check(CHAPTERS.length === plan.length, 'a note for every lesson');
const notes = JSON.stringify([CHAPTERS, GLOSSARY]);
let named = 0;
for (const [, f, n] of notes.matchAll(/\b(F\d\d) ((?:[A-Z]{2,} ?)+)/g)) { named++; check(names.includes(`${f} ${n.trim()}`), `the notes call ${f} "${n.trim()}"`); }
check(named > 20 && [...notes.matchAll(/\bF\d\d\b/g)].length - named <= 2, 'every sound the notes name is named in full');

const missing = tools.map(t => t.name).filter(n => !used.has(n));
check(!missing.length, `not tested: ${missing.join(', ')}`);
p.stdin.end();
console.log(bad ? `assistant: ${bad} failed, ${ok} passed` : `assistant: all ${ok} checks passed (${tools.length} tools)`);
process.exit(bad ? 1 : 0);
