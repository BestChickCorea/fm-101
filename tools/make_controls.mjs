#!/usr/bin/env node
// SPDX-License-Identifier: MPL-2.0
// web/control/controls.json from the firmware itself (the emulator's app.wasm, which answers as an FM-1 does): every
// control as app/remote.inc describes it, how each value reads (a LEVEL for each algorithm), and the names of the sounds.
// The installer's Controls tab shows it before an FM-1 is connected, and reads values with it.
//   node tools/make_controls.mjs app/build/emu/app.wasm            writes it
//   node tools/make_controls.mjs app/build/emu/app.wasm --check    fails if it is not what the firmware says
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { simLink } from './fm101-mcp/sim.mjs';
import { FM } from '../web/control/fm.js';

const [wasm, flag] = process.argv.slice(2);
const out = fileURLToPath(new URL('../web/control/controls.json', import.meta.url));
const fm = await new FM(simLink(wasm)).open(), algo = fm.control('algorithm'), a0 = fm.get(algo), texts = {};
const { slot } = await fm.state(), values = fm.values.slice();
for (const c of fm.controls) {
  if (c.choices) continue;
  if (/\.level$/.test(c.key)) for (let a = algo.lo; a <= algo.hi; a++) { await fm.set([[algo, a]]); texts[`${c.key} ${a}`] = await fm.texts(c); }
  else texts[c.key] = await fm.texts(c);
}
await fm.set([[algo, a0]]);
const json = JSON.stringify({ version: fm.version, factory: fm.factory, slot, controls: fm.controls, values, texts, names: await fm.names() }) + '\n';
const bare = s => s.replace(/"version":"[^"]*"/, '');
if (flag === '--check') {
  let had = '';
  try { had = readFileSync(out, 'utf8'); } catch (_) { /* none yet */ }
  if (bare(had) !== bare(json)) { console.error('web/control/controls.json is not what the firmware says: run node tools/make_controls.mjs app/build/emu/app.wasm'); process.exit(1); }
  console.log(`controls.json: matches the firmware (${fm.controls.length} controls)`);
} else { writeFileSync(out, json); console.log(`controls.json: ${fm.controls.length} controls, ${json.length} bytes`); }
process.exit(0);
