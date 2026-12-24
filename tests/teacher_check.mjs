// SPDX-License-Identifier: MPL-2.0
// What the page of controls says about a control (web/control/teacher.wasm) is what the FM-1 says once you turn it: every
// control, at several values, on several sounds, against the firmware itself.
//   node tests/teacher_check.mjs app/build/emu/app.wasm
import { readFileSync } from 'node:fs';
import { simLink } from '../tools/fm101-mcp/sim.mjs';
import { FM } from '../web/control/fm.js';
import { place } from '../tools/fm101-mcp/reference.mjs';
import { teacher } from '../web/control/teacher.js';

const fm = await new FM(simLink(process.argv[2])).open(), t = teacher(readFileSync(new URL('../web/control/teacher.wasm', import.meta.url)), fm.controls);
let n = 0, bad = 0;
for (const slot of [0, 1, 4, 6, 9, 11, 14, 17, 23]) {
  await fm.load(slot);
  for (const c of fm.controls) {
    if (c.scope === 1) { if (t.words(c.key).length < 12) { bad++; console.log(`  FAIL ${c.key} has no words`); } continue; }     // (its page's own: app/glo_words.h, one copy)
    const g = ['arp', 'chords', 'euclid', 'turing'].indexOf(c.key.split('.')[0]);
    if (g >= 0) await fm.set([['rhythm.generator', g]]);           // (it speaks only of the one that plays)
    const v0 = fm.get(c), step = Math.max(1, Math.floor((c.hi - c.lo) / 4));
    for (const v of new Set([c.lo, c.lo + step, c.lo + 2 * step, c.lo + 3 * step, c.hi, v0])) {
      await fm.set([[c, v === c.lo ? c.hi : c.lo]]); await fm.set([[c, v]]);
      const says = (await fm.says()).text, now = await fm.read(); t.at(k => now[fm.control(k).i]); const here = t.words(c.key);
      n++; if (says !== here && bad++ < 5) console.log(`  FAIL ${c.key} ${v}: the FM-1 says "${says}", the page "${here}"`);
    }
  }
}
/* and the assistant says the same places as the page and the guide (controls.json, found by turning every knob) */
const { places } = JSON.parse(readFileSync(new URL('../web/control/controls.json', import.meta.url), 'utf8'));
for (const [key, p] of Object.entries(places)) {
  const says = place(key) ?? '', knob = typeof p.knob === 'string' ? p.knob : `KNOB ${p.knob}`;
  const ok = says.includes(knob) && (!p.button || says.includes(p.button)) && !!p.sel === /SEL and/.test(says) && (!p.line || says.includes(`line ${p.line}`)) && (!p.op || says.includes(`operator ${p.op}`));
  if (!ok) { bad++; console.log(`  FAIL ${key} is at ${JSON.stringify(p)}, and the assistant says "${says}"`); }
}
console.log(bad ? `teacher: ${bad} of ${n} are wrong: run tools/make_teacher.sh, or mend tools/fm101-mcp/reference.mjs` : `teacher: the page says what the FM-1 says (${n} values), and the assistant knows where all ${Object.keys(places).length} controls are`);
process.exit(bad ? 1 : 0);
