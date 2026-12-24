// SPDX-License-Identifier: MPL-2.0
// The installer's Controls tab against the firmware itself: Chrome's Web MIDI is stood in for by the emulator's app.wasm
// (tools/fm101-mcp/sim.mjs), so the page talks to FM 101 as it would to an FM-1 over USB.
// Both layouts, both sizes, and every way to change a control: mouse, keyboard, the FM-1's own knobs.
//   node tests/web/controls_page.mjs "site/FM 101 Installer.html" app/build/emu/app.wasm [SHOTS_DIR]
import puppeteer from 'puppeteer-core';
import { readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { resolve } from 'node:path';
import { simLink } from '../../tools/fm101-mcp/sim.mjs';

const [page_, wasm, shots] = process.argv.slice(2);
const link = simLink(resolve(wasm), { live: true });
let fails = 0;
const check = (ok, what) => { console.log(`  ${ok ? 'ok  ' : 'FAIL'} ${what}`); if (!ok) fails++; };
const sleep = ms => new Promise(r => setTimeout(r, ms));
const b = await puppeteer.launch({ executablePath: process.env.CHROME || '/usr/bin/google-chrome', args: ['--no-sandbox'] });
const p = await b.newPage();
await p.setViewport({ width: 1440, height: 800 });
const errs = [], asked = [];
p.on('pageerror', e => errs.push(e.message));
let yes = true;
p.on('dialog', d => { asked.push(d.message()); yes ? d.accept() : d.dismiss(); });
const sent = [];                                               // every SET that left the page: [[control, value] ..]
await p.exposeFunction('__toFM1', b => { if (b[4] === 4) { const l = []; for (let i = 5; i + 3 < b.length; i += 4) l.push([b[i] << 7 | b[i + 1], (b[i + 2] << 7 | b[i + 3]) - 8192]); sent.push(l); } link.send(b); });
link.onmessage = f => p.evaluate(d => window.__fromFM1(d), Array.from(f)).catch(() => {});
await p.evaluateOnNewDocument(() => {
  // one FM-1, its frames to and from the emulator's firmware (the screen reader's HELLO is the platform's on a real FM-1,
  // so it is answered here)
  const ears = new Set(), hear = d => ears.forEach(f => f({ data: new Uint8Array(d) }));
  window.__fromFM1 = hear;
  const input = { name: 'FM 101', id: 'in', state: 'connected', open: async () => {}, addEventListener: (t, f) => ears.add(f), removeEventListener: (t, f) => ears.delete(f) };
  const output = { name: 'FM 101', id: 'out', state: 'connected', open: async () => {},
    send: d => { d = Array.from(d); if (d[1] === 0x7D && d[2] === 0x53 && d[3] === 0x52) { if (d[4] === 1) setTimeout(() => hear([0xF0, 0x7D, 0x53, 0x52, 1, 1, ...[...'FM 101'].map(c => c.charCodeAt(0)), 0, 0xF7]), 5); } else window.__toFM1(d); } };
  const access = { inputs: new Map([['in', input]]), outputs: new Map([['out', output]]), addEventListener() {}, sysexEnabled: true };
  navigator.requestMIDIAccess = async () => access;
});
const text = q => p.$eval(q, e => e.textContent);
const settle = () => sleep(1000);
const row = key => `[data-key="${key}"]`;                       // (each control is on the page once, in either layout)
/* what a control reads: its words, or the choice pressed */
const reads = key => p.$eval(row(key), r => (r.querySelector('output') ?? r.querySelector('.fmc-val b') ?? r.querySelector('input:checked + label') ?? { textContent: r.querySelector('select')?.selectedOptions[0].textContent }).textContent);
const pick = async (key, word) => { const h = await p.evaluateHandle((q, w) => [...document.querySelectorAll(`${q} label`)].find(l => l.textContent === w), row(key), word); await h.click(); await sleep(400); };
const button = async word => { const h = await p.evaluateHandle(w => [...document.querySelectorAll('.fmc-bar button, .fmc-dialog button')].find(x => x.offsetParent && (x.getAttribute('aria-label') === w || x.textContent === w)), word); await h.click(); };
const enabled = word => p.evaluate(w => { const b = [...document.querySelectorAll('.fmc-bar button')].find(x => x.textContent === w); return !!b && !b.disabled; }, word);
const box = async name => { const h = await p.evaluateHandle(n => [...document.querySelectorAll('.fmc-box')].find(x => x.querySelector('.n').textContent === n), name); await h.click(); await sleep(150); };
const keys = () => p.$$eval('#fmc [data-key]', e => e.filter(x => x.offsetParent).map(x => x.dataset.key));
/* a slider dragged with the mouse, in several moves */
const drag = async (sel, dx, dy = 0, at = null) => {
  const r = await (await p.$(sel)).boundingBox(), f = at ?? await p.$eval(sel, e => (e.value - e.min) / (e.max - e.min)).catch(() => .5);
  const x = r.x + 11 + (r.width - 22) * f, y = r.y + r.height / 2;
  await p.mouse.move(x, y); await p.mouse.down();
  for (let k = 1; k <= 6; k++) { await p.mouse.move(x + dx * k / 6, y + dy * k / 6); await sleep(40); }
  await p.mouse.up(); await settle();
};
/* a value as the FM-1 has it: asked beside the page, which still gets every answer (one it didn't ask for is ignored) */
const inFM1 = async key => { const ask = [0xF0, 0x7D, 0x46, 0x4D, 3, 0xF7], keep = link.onmessage; let got; link.onmessage = f => { if (f[4] === 0x43) got = Array.from(f); keep(f); }; await sleep(120); link.send(ask); await sleep(150); link.onmessage = keep; const i = SPEC.find(c => c.key === key).i; return (got[5 + i * 2] << 7 | got[6 + i * 2]) - 8192; };
const SPEC = JSON.parse(readFileSync(new URL('../../web/control/controls.json', import.meta.url), 'utf8')).controls;
const height = () => p.evaluate(() => document.documentElement.scrollHeight), wide = () => p.evaluate(() => document.documentElement.scrollWidth <= innerWidth);
const small = () => p.evaluate(() => [...document.querySelectorAll('#fmc button, #fmc select, #fmc input, #fmc [role=slider], #fmc .env-hit')].filter(e => e.getClientRects().length).map(e => [e.getAttribute('aria-label') || e.textContent.slice(0, 20) || e.id || e.getAttribute('class'), e.getBoundingClientRect()]).filter(([, r]) => r.width < 43.5 || r.height < 43.5).map(([n, r]) => `${n} ${Math.round(r.width)}x${Math.round(r.height)}`));
const shot = async n => { if (shots) await p.screenshot({ path: `${shots}/${n}.png` }); };

/* ---- without an FM-1 ---- */
await p.goto('file://' + resolve(page_));
await sleep(500);
check(await p.$eval('#fmc', e => e.hidden) && await p.$eval('main', e => !!e.offsetHeight), 'the page opens on Install, as before');
await p.click('#tab-controls'); await sleep(300);
check(await p.$eval('#fmc', e => !e.hidden) && await p.$eval('main', e => !e.offsetHeight), 'the Controls tab opens in its place');
check(await p.$$eval('.fmc-main input, .fmc-fields input', e => e.length > 10 && e.every(x => x.disabled)) && !await enabled('Undo') && !await enabled('Compare'), 'its controls wait for an FM-1');
check(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent) === 'F02 GLASS EP' && /F02 GLASS EP/.test(await text('#fmc-status')), 'the sound it shows is the sound it names');
check(await height() <= 800 && await wide(), `at 1440 x 800 nothing scrolls (${await height()} px)`);
await shot('one-offline');

/* ---- connected: every control can be reached, in both layouts ---- */
await p.click('.fmc-connect');
await p.waitForFunction(() => /Connected/.test(document.getElementById('fmc-status').textContent), { timeout: 8000 }).catch(() => {});
check(/^Connected: FM 101 0\./.test(await text('#fmc-status')), `it connects to the firmware (${await text('#fmc-status')})`);
await settle();
const found = new Set(await keys());
let tall = 0;
for (const name of ['Rhythm', 'Voices', 'LFO', 'Operator 1', 'Operator 2', 'Operator 3', 'Echo and chorus', 'Reverb']) {
  await box(name);
  (await keys()).forEach(k => found.add(k)); tall = Math.max(tall, await height());
  if (/^Op/.test(name)) { await pick(`op${name.at(-1)}.pitch_mode`, 'FIXED'); (await keys()).forEach(k => found.add(k)); await pick(`op${name.at(-1)}.pitch_mode`, 'RATIO'); }
  if (name === 'Rhythm') { for (const g of ['CHORDS', 'EUCLID', 'TURING', 'ARP']) { await pick('rhythm.generator', g); (await keys()).forEach(k => found.add(k)); tall = Math.max(tall, await height()); } }
}
await button('Settings'); (await keys()).forEach(k => found.add(k)); await sleep(150); tall = Math.max(tall, await height());
const lost_ = SPEC.filter(c => !found.has(c.key)).map(c => c.key);
check(!lost_.length, `one screen: every control can be reached by the map and the gear (${found.size} of ${SPEC.length}${lost_.length ? `, not ${lost_}` : ''})`);
check(tall <= 800, `and no part of it makes the page scroll (at most ${tall} px)`);
await button('All controls'); await sleep(300);
const all = await p.$$eval('.fmc-all [data-key]', e => e.map(x => x.dataset.key));
check(all.length === SPEC.length && SPEC.every(c => all.includes(c.key)), `all controls: every one of the ${all.length} is there`);
check(/#controls\/all$/.test(p.url()) && await p.$eval('#fmc', e => e.getBoundingClientRect().width) === 1440, 'it is as wide as the window, and has an address of its own');
await shot('all');
check(!(await small()).length, `everything to press is at least 44 px (${await small()})`);
await button('One screen'); await box('Operator 1');
check(!(await small()).length, `on one screen too (${await small()})`);

/* ---- every control says where it is on the FM-1, and what it is doing ---- */
const SNAP = JSON.parse(readFileSync(new URL('../../web/control/controls.json', import.meta.url), 'utf8'));
await button('All controls'); await sleep(400);
const told = await p.$$eval('.fmc-all [data-key]', e => e.map(x => [x.dataset.key, x.querySelector('.fmc-at').textContent, x.querySelector('.fmc-ex').textContent]));
const mute = told.filter(([k, at, ex]) => !(typeof SNAP.places[k].knob === 'string' ? at === SNAP.places[k].knob : /\d$/.test(at) && !!SNAP.places[k].sel === /^SEL/.test(at)) || ex.length < 6).map(x => x[0]);
check(told.length === SPEC.length && !mute.length, `all of them say where they are on the FM-1 and what they are doing now${mute.length ? ` (not ${mute})` : ''}`);
await button('One screen');

/* ---- dragging: the right values, one step to undo, and the live teacher ---- */
for (let n = 0; n < 40 && await enabled('Undo'); n++) { await button('Undo'); await sleep(150); }
await settle();
check(!await enabled('Undo') && !/EDITED/.test(await text('.fmc-where')), 'Undo goes all the way back, through every switch pressed so far');
await box('Operator 2');
sent.length = 0;
const ratio0 = await inFM1('op2.ratio');
await drag(`${row('op2.ratio')} input`, -160);
const moves = sent.flat().filter(([i]) => i === SPEC.find(c => c.key === 'op2.ratio').i).map(x => x[1]), now = await inFM1('op2.ratio');
check(moves.length > 1 && moves.at(-1) === now && now < ratio0 && moves.every((v, i) => !i || v < moves[i - 1]) && sent.flat().every(([i]) => SPEC[i].key === 'op2.ratio'), `a drag sends that control's values and no other (${ratio0} to ${moves.join(', ')})`);
check(await p.$eval(`${row('op2.ratio')} .fmc-ex`, e => e.textContent) === await text('.fmc-says span'), 'under it are the very words the FM-1 says');
check(new RegExp(`RATIO ${(await reads('op2.ratio')).replace('.', '\\.')}`).test(await text('.fmc-says b')) && (await text('.fmc-says span')).length > 25, `the live teacher speaks beside it ("${await text('.fmc-says span')}")`);
check(/EDITED/.test(await text('.fmc-where')), 'the page says the sound is edited');
check(await enabled('Undo'), 'Undo is there after a change');
await button('Undo'); await settle();
check(await inFM1('op2.ratio') === ratio0 && !/EDITED/.test(await text('.fmc-where')) && !await enabled('Undo'), 'Undo takes the whole drag back in one step');
/* two drags, two steps */
const L0 = await reads('op2.level'), B0 = await inFM1('brightness');
await drag(`${row('op2.level')} input`, 60); const l1 = await inFM1('op2.level');
await drag(`${row('op2.level')} input`, 60);
await button('Undo'); await settle();
check(await inFM1('op2.level') === l1 && await enabled('Undo'), `two drags are two steps (${L0}, ${await reads('op2.level')})`);
/* the keyboard: a run of presses is one */
await p.focus(`${row('brightness')} input`); for (let i = 0; i < 5; i++) await p.keyboard.press('ArrowRight'); await settle();
const b5 = await inFM1('brightness'); await button('Undo'); await settle();
check(b5 === B0 + 5 && await inFM1('brightness') === B0, 'the arrow keys move a slider, and a run of them is one step');

/* ---- back to the saved value ---- */
check(await p.$eval(`${row('op2.level')} .fmc-back`, (e, w) => !e.hidden && e.getAttribute('aria-label') === `Reset Level to ${w}`, L0) && await p.$eval(`${row('op2.ratio')} .fmc-back`, e => e.hidden), 'a changed control has a reset button that names the saved value; an unchanged one has none');
await p.click(`${row('op2.level')} .fmc-back`); await settle();
check(await reads('op2.level') === L0 && !/EDITED/.test(await text('.fmc-where')), 'it goes back to the saved value');
await button('Undo'); await settle(); check(await inFM1('op2.level') === l1, 'and Undo takes the reset back');
{ const r = await (await p.$(`${row('op2.level')} input`)).boundingBox(); await p.mouse.click(r.x + r.width * .8, r.y + 22, { count: 2 }); await settle(); }
check(await reads('op2.level') === L0, 'a double click resets too');
await button('Undo'); await settle(); check(await inFM1('op2.level') === l1, 'as one step, for all that the clicks moved it');

/* ---- compare ---- */
await button('Compare'); await settle();
check(/PLAYING THE SAVED SOUND/.test(await text('.fmc-where')) && await reads('op2.level') === L0 && await inFM1('op2.level') !== l1 && await p.$$eval('.fmc-main input, .fmc-fields input', e => e.every(x => x.disabled)), 'Compare plays the saved sound, shows its values, and holds the controls');
await shot('compare');
await button('Back to edit'); await settle();
check(await inFM1('op2.level') === l1 && /EDITED/.test(await text('.fmc-where')) && await enabled('Undo') && await p.$eval(`${row('op2.level')} input`, e => !e.disabled), 'and then your edit is back, with its undo steps');

/* ---- the envelope ---- */
await box('Operator 1');
const a0 = await inFM1('op1.attack'), d0 = await inFM1('op1.decay'), s0 = await inFM1('op1.sustain');
await drag('.env-point:nth-of-type(1) .env-hit', 90, 0, .5);
check(await inFM1('op1.attack') > a0 + 30 && await inFM1('op1.decay') === d0, `the envelope's first point is the attack (${await reads('op1.attack')})`);
await drag('.env-point:nth-of-type(2) .env-hit', -30, -60, .5);
check(await inFM1('op1.decay') < d0 && await inFM1('op1.sustain') > s0 + 30, `its second is the decay and the sustain (${await reads('op1.decay')}, ${await reads('op1.sustain')})`);
await shot('envelope');
await button('Undo'); await settle();
check(await inFM1('op1.decay') === d0 && await inFM1('op1.sustain') === s0, 'both go back in one step');
await button('Undo'); await settle();
await p.focus(`${row('op1.release')} .fmc-val`); const r0 = await inFM1('op1.release'); await p.keyboard.press('ArrowUp'); await p.keyboard.press('PageUp'); await settle();
check(await inFM1('op1.release') === r0 + 11 && await p.$eval(`${row('op1.release')} .fmc-val`, e => e.getAttribute('aria-valuetext') === e.querySelector('b').textContent && e.getAttribute('aria-label') === 'Release, operator 1'), 'each of its values can be set by keyboard, and says what it is');
await button('Undo'); await settle();

/* ---- the map ---- */
const roles = () => p.$$eval('.fmc-lane.ops .fmc-box', b => b.map(x => `${x.querySelector('.n').textContent.at(-1)} ${x.querySelector('.w').textContent}`).join(', '));
const wiring = {};
for (const a of ['1 ADD', '3 Y-SUM', '4 SPLIT', '5 STACK', '2 PAIR+1']) { await pick('algorithm', a); wiring[a] = await roles(); }
check(wiring['1 ADD'] === '1 Heard, 2 Heard, 3 Heard' && wiring['2 PAIR+1'] === '2 Bends 1, 1 Heard, 3 Heard' && wiring['3 Y-SUM'] === '2 Bends 1, 1 Heard, 3 Bends 1' && wiring['4 SPLIT'] === '1 Heard, 3 Bends 1 and 2, 2 Heard' && wiring['5 STACK'] === '3 Bends 2, 2 Bends 1, 1 Heard', 'the map is redrawn for each algorithm, in words too');
await box('Operator 3'); check(await reads('op3.level') === '72%', 'operator 3 is heard here, so its level is a loudness');
await pick('algorithm', '5 STACK');
check(/^\d\.\d\d$/.test(await reads('op3.level')), 'in a stack it bends operator 2, and its level reads as an index');
await p.focus('.fmc-box[aria-pressed="false"]'); const to = await p.evaluate(() => document.activeElement.querySelector('.n').textContent); await p.keyboard.press('Enter'); await sleep(200);
check(await text('#fmc-title') === to && await p.$$eval('.fmc-box[aria-pressed="true"]', b => b.length === 1 && b[0].querySelector('.ed').checkVisibility()), `the map works by keyboard, and the part chosen says "Editing" (${to})`);
await box('Operator 1'); await pick('op1.pitch_mode', 'FIXED');
check(!(await keys()).includes('op1.ratio') && (await keys()).includes('op1.fixed_hz') && await p.evaluate(() => document.activeElement.closest('[data-key]')?.dataset.key) === 'op1.pitch_mode', 'a fixed operator shows its frequency instead of its ratio, and the focus stays');
await box('LFO'); await pick('lfo.target', 'INDEX'); await drag(`${row('lfo.depth')} input`, 120);
check(/Moves the index/.test(await p.$eval('.fmc-lane', e => e.textContent)) && await p.$$eval('.fmc-wires .lfo', e => e.length) === 2, 'the LFO points at what it moves: both modulators of a stack');
await shot('lfo');

/* ---- the FM-1's own knobs ---- */
const before = await reads('brightness');
link.ex.web_enc(3, 10); await settle();
check(await reads('brightness') !== before && await text('#fmc-title') === 'LFO', `a knob turned on the FM-1 shows on the page (${before} to ${await reads('brightness')}), which stays where you were`);
{ /* and while a slider is held, nothing from there moves it */
  const q = `${row('brightness')} input`, r = await (await p.$(q)).boundingBox(), x = r.x + r.width * .5;
  await p.mouse.move(x, r.y + 22); await p.mouse.down(); await p.mouse.move(x + 20, r.y + 22); await sleep(300);
  const mine = await p.$eval(q, e => e.value); link.ex.web_enc(3, -12); await sleep(1300);
  check(await p.$eval(q, e => e.value) === mine, 'and never fights a slider being dragged');
  await p.mouse.up(); await settle();
  check(+await p.$eval(q, e => e.value) === await inFM1('brightness'), 'let go, the two agree again');
}

/* ---- saving and loading ---- */
await button('Save'); await sleep(200);
await p.select('#fmc-to', '6'); await p.type('#fmc-name', 'my page');
check(/This replaces U07 INIT SINE/.test(await text('.fmc-over')), 'Save says what it would replace');
await shot('save');
await button('Cancel'); await sleep(200); check(!await p.$eval('.fmc-dialog', e => e.open), 'and can be left');
await button('Save'); await p.evaluate(() => document.querySelector('.fmc-dialog button[type=submit]').click()); await sleep(1500);
check(/U07 MY PAGE/.test(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent)) && !/EDITED/.test(await text('.fmc-where')) && !await enabled('Compare'), 'then the sound is there, and is the one to go back to');
await p.focus(`${row('feedback')} input`); await p.keyboard.press('ArrowRight'); await settle();
yes = false; await p.select('#fmc-slot', '6'); await sleep(700);
check(/aren’t saved/.test(asked.at(-1)) && /U07/.test(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent)), 'another sound asks first when this one has changes');
yes = true; await p.select('#fmc-slot', '6'); await sleep(1500); await box('Operator 2');
check(/F07 TUBE BELL/.test(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent)) && await reads('op2.ratio') === 'x3.50' && !/EDITED/.test(await text('.fmc-where')) && !await enabled('Undo'), 'a sound chosen on the page loads, with nothing to undo');

/* ---- one screen, whatever the sound and however long the words ---- */
let most = 0, worst = '';
for (let i = 0; i < SNAP.factory; i++) {
  await p.select('#fmc-slot', String(i)); await sleep(900);
  for (const n of [1, 2, 3]) { await box(`Operator ${n}`); const h = await height(); if (h > most) { most = h; worst = `${SNAP.names[i]}, operator ${n}`; } }
}
check(most <= 800, `every factory sound fits one screen (at most ${most} px: ${worst})`);

/* ---- the rhythm generator ---- */
await box('Rhythm'); await button('Play'); await sleep(1300);
check(await enabled('Stop') && /Playing, 110 BPM/.test(await p.$eval('.fmc-box', e => e.textContent)), 'Play starts the rhythm generator, the button turns to Stop, and the map says so');
await pick('arp.pattern', 'DOWN'); await settle();
check(/PATTERN DOWN/.test(await text('.fmc-says b')) && /falling/.test(await text('.fmc-says span')) && !(await keys()).some(k => /^(chords|euclid|turing)/.test(k)), `its settings are explained too, and only those in use are shown ("${await text('.fmc-says span')}")`);
await shot('rhythm');
await button('Stop'); await sleep(1300); check(await enabled('Play'), 'and Stop stops it');

/* ---- in a lesson: the page says so, and can't move what the step locks ---- */
const tap = async m => { link.ex.web_buttons(m); await sleep(150); link.ex.web_buttons(0); await sleep(300); };
link.ex.web_buttons(1 << 1); await sleep(150); await tap(1 << 1 | 1 << 6); await tap(1 << 13); await tap(1 << 13); await settle();
check(/Lesson 1, step 2/.test(await text('.fmc-where')), `it follows into a lesson (${await text('.fmc-where')})`);
await p.focus(`${row('feedback')} input`); await p.keyboard.press('ArrowRight'); await settle();
check(/lesson step leaves another knob free/.test(await text('#fmc-status')) && await reads('feedback') === '0%' && !await enabled('Undo'), 'a control the lesson locks goes back, the page says why, and there is nothing to undo');
await shot('lesson');
await tap(1 << 6); await tap(1 << 6); await settle();
check(!/lesson/i.test(await text('#fmc-status')), 'and the note goes when the lesson does');

/* ---- a phone ---- */
await p.setViewport({ width: 390, height: 750 }); await box('Operator 1'); await p.evaluate(() => scrollTo(0, 0)); await sleep(300);
const tops = await p.evaluate(() => ['.fmc-main', '.fmc-map', '.fmc-editor'].map(q => Math.round(document.querySelector(q).getBoundingClientRect().top)));
check(await wide() && tops[2] < 700 && !(await small()).length, `at 390 x 750 the main controls, the map and the start of the editor are on the first screen, all 44 px (${tops}; ${await small()})`);
await shot('one-phone');
await p.$eval('.fmc-env', e => e.scrollIntoView({ block: 'center' })); await sleep(200);
await drag('.env-point:nth-of-type(1) .env-hit', 40, 0, .5);
check(await inFM1('op1.attack') > 30, `the envelope works at this size too (attack ${await reads('op1.attack')})`);
await button('Undo'); await settle(); await p.evaluate(() => scrollTo(0, 0));
console.log(`  the page: ${await height()} px tall at 390 wide`);
await p.evaluate(() => scrollTo(0, 500)); await sleep(200);
check(await p.$eval('.fmc-bar', e => Math.abs(e.getBoundingClientRect().top) < 2), 'the top bar stays when the page scrolls'); await p.evaluate(() => scrollTo(0, 0));
await button('All controls'); await sleep(300); check(await wide(), 'nothing runs off the side in the other layout'); await shot('all-phone');
await p.setViewport({ width: 1440, height: 800 });
await p.goto('about:blank'); await p.goto('file://' + resolve(page_) + '#controls'); await sleep(500);
check(await p.$eval('.fmc-all', e => !e.hidden), 'the layout used last is the one it opens with');

/* ---- connecting in the middle of an edit: the saved values are fetched when they are first needed ---- */
await button('One screen'); link.ex.web_enc(3, 9);
await p.click('.fmc-connect'); await sleep(2500);
check(await p.$eval(`${row('brightness')} .fmc-back`, e => !e.hidden && /to the saved sound/.test(e.getAttribute('aria-label'))), 'connected in the middle of an edit, a reset is still offered');
await p.click(`${row('brightness')} .fmc-back`); await sleep(2500);
check(await reads('brightness') === '100%' && !/EDITED|SAVED/.test(await text('.fmc-where')), 'and finds the saved value');

/* ---- a control this page has never heard of ---- */
link.send = () => {}; await sleep(2600);
check(/The FM-1 is gone/.test(await text('#fmc-status')) && await p.$eval('.fmc-connect', e => !e.hidden && !e.disabled) && !await enabled('Undo'), 'unplugged: it says so and offers Connect again');
{ const html = readFileSync(page_, 'utf8').replace('"key":"chorus","label":"CHORUS"', '"key":"newer.thing","label":"NEWER THING"'), f = `${tmpdir()}/fm101-odd.html`;
  writeFileSync(f, html); await p.goto('about:blank'); await p.goto(`file://${f}#controls/all`); await sleep(500);
  check(html.includes('newer.thing') && await p.$$eval('.fmc-sec', e => e.some(x => /^Other/.test(x.textContent) && x.querySelector('[data-key="newer.thing"]'))), 'a control it doesn\'t know still appears, under Other'); }
check(!errs.length, `no errors on the page${errs.length ? `: ${errs.join('; ')}` : ''}`);
await b.close(); link.close();
console.log(fails ? `controls page: ${fails} failed` : 'controls page: all checks passed');
process.exit(fails ? 1 : 0);
