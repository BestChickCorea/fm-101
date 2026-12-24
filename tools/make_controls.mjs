#!/usr/bin/env node
// SPDX-License-Identifier: MPL-2.0
// web/control/controls.json from the firmware itself (the emulator's app.wasm, which answers as an FM-1 does): every
// control as app/remote.inc describes it, how each value reads (a LEVEL for each algorithm), and the names of the sounds.
// And where each control is on the FM-1, found by trying: every page button pressed, every knob turned, with SEL and without,
// and what moved written down. So the page of controls and the guide say what the panel really does.
// The installer's Controls tab shows it before an FM-1 is connected, and reads values with it.
//   node tools/make_controls.mjs app/build/emu/app.wasm            writes it
//   node tools/make_controls.mjs app/build/emu/app.wasm --check    fails if it is not what the firmware says
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { simLink } from './fm101-mcp/sim.mjs';
import { FM, BUTTONS, PAGES, nice } from '../web/control/fm.js';

const [wasm, flag] = process.argv.slice(2);
const out = fileURLToPath(new URL('../web/control/controls.json', import.meta.url));
const link = simLink(wasm), fm = await new FM(link).open(), algo = fm.control('algorithm'), a0 = fm.get(algo), texts = {};
const { slot } = await fm.state(), values = fm.values.slice();
for (const c of fm.controls) {
  if (c.choices) continue;
  if (/\.level$/.test(c.key)) for (let a = algo.lo; a <= algo.hi; a++) { await fm.set([[algo, a]]); texts[`${c.key} ${a}`] = await fm.texts(c); }
  else texts[c.key] = await fm.texts(c);
}
await fm.set([[algo, a0]]);

/* ---- where they are ---- */
const press = async (b, sel) => { const m = 1 << BUTTONS.indexOf(b), s = sel ? 1 << BUTTONS.indexOf('SEL') : 0; if (s) { link.ex.web_buttons(s); link.run(60); } link.ex.web_buttons(s | m); link.run(60); link.ex.web_buttons(s); link.run(60); if (s) { link.ex.web_buttons(0); link.run(60); } };
const turned = async (enc, d, sel) => {
  if (sel) { link.ex.web_buttons(1 << BUTTONS.indexOf('SEL')); link.run(60); }
  const was = (await fm.read()).slice(); link.ex.web_enc(enc, d); link.run(60);
  const now = (await fm.read()).slice(), moved = fm.controls.filter((c, i) => was[i] !== now[i]);
  if (sel) { link.ex.web_buttons(0); link.run(60); }
  if (moved.length > 1) throw new Error(`one knob moved ${moved.map(c => c.key)}`);
  if (moved.length) await fm.set([[moved[0], was[moved[0].i]]]);
  return moved[0]?.key;
};
const what = async (enc, sel) => await turned(enc, 1, sel) ?? await turned(enc, -1, sel);       /* (one end of its range, or the other) */
const [SELECT, ALGORITHM, PRESETS, K1] = [0, 1, 2, 3], places = {}, pages = [];
const note = (key, p) => { if (key && !places[key]) places[key] = p; };
note(await what(ALGORITHM), { knob: 'ALGORITHM' });
const page = async (button, presses) => {
  const st = await fm.state(), op = [1, 2].includes(st.page) ? st.op : 0, says = await fm.says(), row = { name: PAGES[st.page], button, presses, knobs: [], sel: [] };
  if (op) row.op = op; else if (!says.control) row.says = says.text;
  for (const sel of [false, true]) for (let k = 0; k < 4; k++) {
    let key = await what(K1 + k, sel);
    if (key && !sel && key.endsWith('.ratio')) {                      /* (this knob is the frequency once the operator is fixed) */
      const mode = fm.control(key.replace('ratio', 'pitch_mode')); await fm.set([[mode, 1]]);
      const hz = await what(K1 + k, sel); await fm.set([[mode, 0]]);
      note(hz, { page: row.name, button, presses, knob: k + 1, op });
    }
    row[sel ? 'sel' : 'knobs'].push(sel && key === row.knobs[k] ? null : key ?? null);
    note(key, { page: row.name, button, presses, knob: k + 1, ...(sel && { sel }), ...(op && { op }) });
  }
  pages.push(row);
};
await press('HOME'); await page('HOME', 1);
for (const b of ['EDIT', 'ENV']) for (let op = 1; op <= 3; op++) { for (let o; (o = (await fm.state()).op) !== op;) { link.ex.web_enc(PRESETS, op > o ? 1 : -1); link.run(60); } if ((await fm.state()).page !== { EDIT: 1, ENV: 2 }[b]) await press(b); await page(b, 1); }
await press('LFO'); await page('LFO', 1);
for (const n of [1, 2]) { await press('FX'); await page('FX', n); }
await press('SEQ'); await page('SEQ', 1);
const gen = fm.control('rhythm.generator'); await fm.set([[gen, 0]]);
for (let n = 1; n <= 4; n++) { const was = (await fm.read())[gen.i]; await press('ARP'); if ((await fm.read())[gen.i] !== was) note(gen.key, { button: 'ARP', knob: 'ARP' }); await page('ARP', n); }
await press('HOME'); await press('GLO'); link.ex.web_enc(SELECT, -9); link.run(60);
for (let line = 1; line <= fm.controls.filter(c => c.scope === 1).length; line++) { note(await what(K1), { page: 'Settings', button: 'GLO', presses: 1, line, knob: 1 }); link.ex.web_enc(SELECT, 1); link.run(60); }
for (const c of fm.controls) if (places[c.key]) places[c.key].name = nice(c);
const lost = fm.controls.filter(c => !places[c.key]).map(c => c.key);
if (lost.length) { console.error(`no knob on the FM-1 moves ${lost.join(', ')}`); process.exit(1); }
const json = JSON.stringify({ version: fm.version, factory: fm.factory, slot, controls: fm.controls, values, texts, places, pages, names: await fm.names() }) + '\n';
const bare = s => s.replace(/"version":"[^"]*"/, '');
if (flag === '--check') {
  let had = '';
  try { had = readFileSync(out, 'utf8'); } catch (_) { /* none yet */ }
  if (bare(had) !== bare(json)) { console.error('web/control/controls.json is not what the firmware says: run node tools/make_controls.mjs app/build/emu/app.wasm'); process.exit(1); }
  console.log(`controls.json: matches the firmware (${fm.controls.length} controls)`);
} else { writeFileSync(out, json); console.log(`controls.json: ${fm.controls.length} controls, ${json.length} bytes`); }
process.exit(0);
