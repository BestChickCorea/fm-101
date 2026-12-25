#!/usr/bin/env node
// SPDX-License-Identifier: MPL-2.0
// FM 101's assistant: a Model Context Protocol server (stdio, JSON-RPC, one message a line) that knows the synth and its
// Learning Hub. It explains the lesson someone is in, helps with a step, explains the words of FM, and works the
// FM-1 with them: every control, button, knob, note and patch, and the screen in words. It can also check that every
// page, control, patch and lesson works (check_*).
//   node server.mjs                    the FM-1 on USB
//   node server.mjs --sim app.wasm     the firmware itself in its place (app/build/emu/app.wasm); it can also measure
//                                      what it plays
//   node server.mjs --tools            the tools, as JSON
// The messages: web/control/fm.js and app/remote.inc. As Subtract 101's tools/subtract-mcp.
import { createInterface } from 'node:readline';
import { readFileSync } from 'node:fs';
import { FM, HUB, BUTTONS, ENCODERS, PAGES } from '../../web/control/fm.js';
import { CHAPTERS, GLOSSARY, place } from './reference.mjs';

const PKG = JSON.parse(readFileSync(new URL('./package.json', import.meta.url), 'utf8')), VERSION = PKG.version;   // (firmware: only once packaged, make_mcpb.mjs)
const PLAN = JSON.parse(readFileSync(new URL('./lessons.json', import.meta.url), 'utf8')).chapters;
const TIERS = ['ONE THING', 'TWO OR THREE', 'WHOLE SOUND'];
const simAt = process.argv.indexOf('--sim');

/* ---- the FM-1 ---- */
let fm = null;
const sim = () => (fm && fm.link.level ? fm.link : null);
const wait = ms => (sim() ? (sim().run(ms), Promise.resolve()) : new Promise(r => setTimeout(r, ms)));
async function usbLinks() {
  let midi;
  try { const m = await import('@julusian/midi'); midi = m.default ?? m; } catch (e) { throw new Error(`USB MIDI isn't installed: run "npm install" in tools/fm101-mcp (${e.message}).`); }
  const probe = K => { const p = new K(), n = Array.from({ length: p.getPortCount() }, (_, i) => p.getPortName(i)); p.destroy?.(); return n; };
  const ins = probe(midi.Input), outs = probe(midi.Output), bare = s => s.replace(/\s+\d+$/, '').toLowerCase();
  const like = s => /fm ?101/i.test(s) ? 0 : /fm-?1|usb-?midi/i.test(s) ? 1 : 9;
  return ins.map((name, i) => ({ name, i, o: outs.indexOf(name) >= 0 ? outs.indexOf(name) : outs.findIndex(o => bare(o) === bare(name)) }))
    .filter(p => p.o >= 0 && like(p.name) < 9 && !/bluetooth/i.test(p.name)).sort((a, b) => like(a.name) - like(b.name))
    .map(p => () => {
      const input = new midi.Input(), output = new midi.Output();
      const link = { onmessage: null, send: d => output.sendMessage(d), close() { try { input.closePort(); output.closePort(); input.destroy?.(); output.destroy?.(); } catch (_) { /* unplugged */ } } };
      input.ignoreTypes(false, true, true);
      input.on('message', (_, d) => { if (d[0] === 0xF0 && link.onmessage) link.onmessage(d); });
      input.openPort(p.i); output.openPort(p.o);
      return link;
    });
}
async function fm1() {
  if (fm && !fm.lost) { try { await fm.read(); return fm; } catch (_) { /* gone: look again */ } }
  if (fm) { fm.link.close(); fm = null; }
  const links = simAt > 0 ? [(await import('./sim.mjs')).simLink.bind(null, process.argv[simAt + 1])] : await usbLinks();
  let why = '';
  for (const make of links) {
    let link = null;
    try { link = make(); const f = await new FM(link).open(); f.names_ = await f.names(); f.readings = new Map(); fm = f; return fm; } catch (e) { why = e.message; link?.close(); fm = null; }
  }
  throw new Error(links.length ? `An FM-1 is there, but FM 101 didn't answer (${why}). It needs FM 101 0.4 or later. On Windows only one program at a time can use its MIDI port, so close the installer page and the emulator.`
    : 'No FM-1 running FM 101 found on USB. Is it plugged in and switched on?');
}

/* ---- words ---- */
/* every value of a control as the screen writes it. A LEVEL reads as a loudness or as an index, by the wiring, so those
 * are kept for each algorithm apart */
async function words(c) {
  if (c.choices) return c.choices;
  const k = /\.level$/.test(c.key) ? `${c.key} ${fm.get('algorithm')}` : c.key;
  if (!fm.readings.has(k)) fm.readings.set(k, await fm.texts(c));
  return fm.readings.get(k);
}
const reads = async (c, v = fm.get(c)) => (await words(c))[v - c.lo];
/* the screen's numbers for these are the ones people mean: algorithm 4, ratio 3.5. Elsewhere a plain number is the
 * stored one */
const AS_SHOWN = c => c.key === 'algorithm' || /\.ratio$/.test(c.key);
/* a value as a person might give it: a stored number, a choice's name, or the words the screen shows */
async function valueOf(c, v) {
  if (typeof v === 'number' && Number.isInteger(v) && !AS_SHOWN(c)) return v;
  const tidy = t => t.toUpperCase().replace(/\s+/g, ''), s = tidy(String(v)), w = await words(c);
  let n = w.findIndex(t => tidy(t) === s);
  if (n < 0 && c.choices) n = w.findIndex(t => t.toUpperCase().split(' ').some(p => p === s));
  if (n < 0 && !c.choices) {
    if (/^-?\d+$/.test(s) && !AS_SHOWN(c)) return +s;
    /* the nearest reading, in the unit given (650 Hz, 1.2 s, x3.5, 2.4) */
    const size = t => { const m = tidy(t).match(/^X?([+-]?\d*\.?\d+)(MS|S|KHZ|HZ|CT|DB|%|)$/); return m ? +m[1] * (m[2] === 'S' || m[2] === 'KHZ' ? 1000 : 1) : NaN; };
    const want = size(s);
    if (!Number.isNaN(want)) n = w.reduce((best, t, i) => (Math.abs(size(t) - want) < Math.abs(size(w[best]) - want) ? i : best), 0);
  }
  if (n < 0) throw new Error(`${c.key}: "${v}" is not one of its values (${c.choices ? c.choices.join(', ') : `${w[0]} to ${w[w.length - 1]}`}).`);
  return c.lo + n;
}
const slotOf = x => {
  const s = String(x).trim().toUpperCase().match(/^([FU])\s*0*(\d+)$/), top = s && s[1] === 'F' ? fm.factory : fm.slots - fm.factory;
  if (!s || +s[2] < 1 || +s[2] > top) throw new Error(`"${x}" is no slot: F01 to F${fm.factory}, or U01 to U${fm.slots - fm.factory}.`);
  return (s[1] === 'U' ? fm.factory : 0) + +s[2] - 1;
};
const lessonName = c => `Lesson ${c + 1}, ${PLAN[c].title}`;
const status = async () => {
  const st = await fm.state();
  return [`FM 101 ${fm.version}${sim() ? ' (the firmware in the emulator, not an FM-1)' : ''}.`,
    PKG.firmware && !new RegExp(`^${PKG.firmware.replace('.', '\\.')}(\\D|$)`).test(fm.version) ? `This assistant was made for FM 101 ${PKG.firmware}, so it may be wrong about this one's lessons and sounds. The FM-101.mcpb that goes with the FM-1's version is on its release page: https://github.com/BestChickCorea/fm-101/releases` : '',
    st.hub ? 'The patch from before waits until the Learning Hub is closed.' : `Patch: ${fm.names_[st.slot]}${st.comparing ? ', playing A: as saved (SEL + FX goes back to the edit)' : st.edited ? ', EDITED (not saved)' : ''}.`,
    `Page: ${PAGES[st.page] ?? st.page}${st.page === 1 || st.page === 2 ? ` ${st.op}` : ''}${st.saving ? ', with the save page open' : ''}.`,
    st.hub === HUB.menu ? `In the Learning Hub's menu, on ${st.item < PLAN.length ? lessonName(st.item) : `the Ear Trainer, ${TIERS[st.item - PLAN.length]}`}.` : '',
    st.hub === HUB.lesson ? `In ${lessonName(st.chapter)}, step ${st.step + 1} of ${PLAN[st.chapter].steps.length}${st.done ? ', done' : ''}.` : '',
    st.hub === HUB.trainer ? `In the Ear Trainer, ${TIERS[st.chapter]}${st.done ? ', this round over' : `, ${3 - st.tries} tries left`}.` : '',
    `Notes sounding: ${st.voices}. CPU ${st.cpu}%, ${st.cores === 2 ? 'both cores' : 'one core'}. Octave ${st.octave > 0 ? '+' : ''}${st.octave}.`,
    st.playing ? `The rhythm generator is playing: ${await reads(fm.control('rhythm.generator'))}, ${await reads(fm.control('rhythm.tempo'))}. PLAY stops it.` : '',
    st.unwritten ? 'Something saved is waiting for silence before it is written: don\'t switch off yet.' : '',
    st.message ? `On screen: ${st.message}` : ''].filter(Boolean).join('\n');
};

/* ---- hands ---- */
async function press(b, { ms = 80, held } = {}) {
  if (held) { await fm.button(held, 1); await wait(50); }
  await fm.button(b, 1); await wait(ms); await fm.button(b, 0); await wait(80);
  if (held) { await fm.button(held, 0); await wait(80); }
}
async function sound(notes, ms, vel = 100) {
  for (const n of notes) await fm.note(n, vel);
  let lv = null;
  try { if (sim()) lv = sim().level(ms); else await wait(ms); } finally { for (const n of notes) await fm.note(n, 0); }
  return lv;
}
async function until(test, ms) {
  for (let t = 0; ; t += 100) { const st = await fm.state(); if (test(st)) return st; if (t >= ms) return null; await wait(100); }
}
const patchControls = () => fm.controls.filter(c => c.scope === 0);

/* ---- the checks ---- each gives { text, bad }: what was done, and the problems found */
const verdict = bad => (bad.length ? `${bad.length} problem${bad.length > 1 ? 's' : ''}:\n${bad.map(b => `- ${b}`).join('\n')}` : 'No problems.');
async function outOfHub() {
  const st = await fm.state();
  if (st.hub) throw new Error('The FM-1 is in the Learning Hub, where a step locks most controls and patches can\'t be loaded. Leave it with HOME first (your place is kept).');
  if (st.playing) await press('PLAY');
  if (st.saving) await press('HOME');
  if (st.comparing) await press('FX', { held: 'SEL' });
}
/* the sound as it is now, and how to put it back, unsaved changes and all */
async function keepSound() {
  await outOfHub();
  await fm.read();
  const st = await fm.state(), vals = patchControls().map(c => [c, fm.get(c)]);
  return async () => {
    await fm.panic(); await fm.load(st.slot); await wait(60);
    if (st.edited) await fm.set(vals);
    return `${fm.names_[st.slot]} is back${st.edited ? ', with its unsaved changes' : ''}.`;
  };
}

async function checkPages() {
  await outOfHub();
  const bad = [], seen = [];
  await press('HOME');
  let st = await fm.state(), op = st.op;
  if (PAGES[st.page] !== 'Home') bad.push(`HOME opened ${PAGES[st.page]}, expected Home`);
  /* a page, and for the two that show an operator, which one: opened from elsewhere they keep the operator in hand,
   * pressed again they move to the next, round and round, so it is followed from wherever it starts */
  const next = () => (op % 3) + 1;
  const walk = [['EDIT', 'Operator'], ['EDIT', 'Operator', 1], ['EDIT', 'Operator', 1], ['EDIT', 'Operator', 1], ['ENV', 'Envelope'], ['ENV', 'Envelope', 1],
    ['LFO', 'LFO'], ['FX', 'Echo & chorus'], ['FX', 'Reverb'], ['FX', 'Echo & chorus'], ['SEQ', 'Voices'], ['GLO', 'Settings'], ['GLO', 'Home'], ['HOME', 'Home']];
  for (const [b, page, steps] of walk) {
    if (steps) op = next();
    await press(b);
    st = await fm.state();
    const got = PAGES[st.page] ?? `page ${st.page}`, text = await fm.screen(), n = page === 'Operator' || page === 'Envelope';
    seen.push(`${b} ${got}${n ? ` ${st.op}` : ''}`);
    if (got !== page) bad.push(`${b} opened ${got}, expected ${page}`);
    else if (n && st.op !== op) bad.push(`${b} showed operator ${st.op}, expected operator ${op}`);
    if (!text || text.length < 20) bad.push(`${got}: the screen has no words to read`);
    if (text.length > 330) bad.push(`${got}: the screen's words are cut short (${text.length} characters)`);
  }
  await press('SAVE');
  st = await fm.state();
  if (!st.saving || !/^KEEP THIS SOUND AS U\d\d/.test(await fm.screen())) bad.push('SAVE did not open the save page');
  await press('HOME');
  st = await fm.state();
  if (st.saving || st.page) bad.push('HOME did not leave the save page');
  /* ARP opens the page it showed last, then goes round the four: followed from wherever it starts */
  const four = PAGES.slice(8, 12), was = fm.get('rhythm.generator');
  await press('ARP');
  let g = four.indexOf(PAGES[(await fm.state()).page]);
  if (g !== was) bad.push(`ARP opened ${four[g] ?? 'another page'}, expected ${four[was]}, the one shown last`);
  for (let k = 0; k < 4 && g >= 0; k++) {
    const text = await fm.screen();
    seen.push(`ARP ${four[g]}`);
    if (text.length < 60 || text.length > 330 || !text.includes(four[g].toUpperCase())) bad.push(`${four[g]}: the screen doesn't read out as it should`);
    g = (g + 1) % 4;
    await press('ARP');
    const now = PAGES[(await fm.state()).page];
    if (now !== four[g]) { bad.push(`ARP opened ${now}, expected ${four[g]}`); break; }
  }
  await press('HOME'); await press('REC');
  st = await fm.state();
  if (st.page || !/LATER BUILD/.test(st.message)) bad.push('REC should say it comes in a later build, and stay on Home');
  await press('HOME', { held: 'SEL' });
  st = await fm.state();
  if (st.hub !== HUB.menu) bad.push('SEL + HOME did not open the Learning Hub');
  else { await press('HOME'); if ((await fm.state()).hub) bad.push('HOME did not leave the Learning Hub'); }
  return { bad, text: `Every page button pressed in turn from Home, each page's screen read: ${seen.join(', ')}. Then the save page (opened, nothing saved), REC, which has nothing on it yet, and the Learning Hub's menu.` };
}

async function checkControls(_, say) {
  await outOfHub();
  const bad = [], before = (await fm.state()).edited, all = [...await fm.read()];
  let n = 0;
  try {
    for (const c of fm.controls) {
      say?.(n, fm.controls.length, c.label);
      n++;
      const was = fm.get(c), mid = Math.round((c.lo + c.hi) / 2);
      for (const [ask, want, what] of [[c.lo, c.lo, 'its lowest'], [c.hi, c.hi, 'its highest'], [mid, mid, 'its middle'], [c.lo - 1, c.lo, 'one below its lowest'], [c.hi + 1, c.hi, 'one above its highest']]) {
        const [got] = await fm.set([[c, ask]]);
        if (got !== want) bad.push(`${c.key}: set to ${what} (${ask}) it became ${got}, expected ${want}`);
      }
      await fm.set([[c, was]]);
      /* the words, in every wiring where they change with it */
      const algo = fm.control('algorithm'), a0 = fm.get(algo);
      for (const a of /\.level$/.test(c.key) ? algo.choices.map((_, i) => i) : [a0]) {
        if (a !== fm.get(algo)) await fm.set([[algo, a]]);
        const w = await words(c), odd = w.findIndex(t => !t || t.length > 11);
        if (w.length !== c.hi - c.lo + 1) bad.push(`${c.key}: ${w.length} readings for ${c.hi - c.lo + 1} values`);
        else if (odd >= 0) bad.push(`${c.key} at ${c.lo + odd}: ${w[odd] ? `"${w[odd]}" is longer than the 11 characters the screen has` : 'it has no words'}`);
      }
      if (fm.get(algo) !== a0) await fm.set([[algo, a0]]);
      if (fm.get(c) !== was) bad.push(`${c.key}: could not be put back to ${was} (it is ${fm.get(c)})`);
    }
  } finally { await fm.set(fm.controls.map((c, i) => [c, all[i]])); }
  if ((await fm.state()).edited !== before) bad.push(`the patch reads ${before ? 'as saved' : 'EDITED'} after everything was put back`);
  return { bad, text: `${fm.controls.length} controls (${patchControls().length} of the sound, ${fm.controls.filter(c => c.scope === 1).length} settings, ${fm.controls.filter(c => c.scope === 2).length} of the rhythm generator), each set to its lowest, highest and middle value and one past each end, and the words of every value read. All put back as they were.` };
}

async function checkPatches({ seconds = 0.8 } = {}, say) {
  const back = await keepSound(), bad = [], rows = [];
  let last = '';
  try {
    for (let i = 0; i < fm.factory; i++) {
      const name = fm.names_[i];
      say?.(i, fm.factory, name);
      await fm.load(i); await wait(60);
      const st = await fm.state();
      if (st.slot !== i || !name.endsWith(st.name)) bad.push(`${name} did not load: the FM-1 has ${fm.names_[st.slot]}`);
      if (st.edited) bad.push(`${name} shows EDITED straight after loading`);
      const lv = await sound([48, 55, 60], seconds * 1000);
      if (lv) rows.push({ name, ...lv });
      await fm.panic(); await wait(150);
    }
  } finally { last = await back(); }
  let text = `${fm.factory} factory patches loaded one after another, and a chord (C, G, C) played on each for ${seconds} s. ${last}`;
  if (sim()) {
    const db = rows.map(r => r.rms_db).sort((a, b) => a - b), mid = db[db.length >> 1];
    for (const r of rows) {
      if (r.rms_db < -60) bad.push(`${r.name} is silent (${r.rms_db} dB)`);
      if (r.peak_db > -0.3) bad.push(`${r.name} reaches full scale (peak ${r.peak_db} dB), so it may clip`);
    }
    const odd = rows.filter(r => r.rms_db >= -60 && Math.abs(r.rms_db - mid) > 6);
    text += `\nMeasured in the emulator: ${db[0]} to ${db[db.length - 1]} dB, ${mid} dB in the middle.${odd.length ? ` For listening, not wrong in themselves: ${odd.map(r => `${r.name} ${r.rms_db} dB`).join(', ')} (more than 6 dB from the middle over this short chord; drums and bells die away, pads take time to swell).` : ' None more than 6 dB from the middle.'}`;
  } else text += '\nThis can\'t hear an FM-1: did any sound silent, distorted, or much louder than the rest?';
  return { bad, text };
}

/* the rhythm generator: each of the four started with PLAY and timed by counting its notes, and stopped */
async function checkRhythm(_, say) {
  const back = await keepSound(), bad = [], mine = fm.controls.filter(c => c.scope === 2), was = mine.map(c => [c, fm.get(c)]), seen = [];
  let last = '';
  /* how many notes a beat each should begin: a chord counts its notes, and Euclid's hits play the one key held */
  const PLANS = [['ARP', { 'arp.rate': 3, 'arp.pattern': 0 }, 4], ['CHORDS', { 'chords.rhythm': 2, 'chords.voicing': 0 }, 3],
    ['EUCLID', { 'euclid.steps': 8, 'euclid.hits': 4, 'euclid.rate': 3 }, 2], ['TURING', { 'turing.rate': 1 }, 2]];
  try {
    await press('HOME');
    for (const [i, [name, set, beat]] of PLANS.entries()) {
      say?.(i, PLANS.length, name);
      for (const bpm of [120, 180]) {
        await fm.set([['rhythm.generator', i], ['rhythm.tempo', bpm], ...Object.entries(set)]);
        await press('PLAY');
        if (!(await fm.state()).playing) { bad.push(`${name}: PLAY did not start it`); continue; }
        await sound([60], 100);
        await wait(300);
        const t0 = sim() ? sim().ms : performance.now(), n0 = (await fm.state()).notes;
        await wait(5000);
        const st = await fm.state(), s = ((sim() ? sim().ms : performance.now()) - t0) / 1000, n = (st.notes - n0 + 16384) % 16384, want = s * bpm / 60 * beat;
        if (Math.abs(n - want) > beat * 0.6 + 1) bad.push(`${name} at ${bpm} BPM: ${n} notes in ${s.toFixed(1)} s, expected about ${want.toFixed(0)}`);
        if (bpm === 120) seen.push(`${name} ${n}`);
        if (!st.voices) bad.push(`${name}: it plays, but no note is sounding`);
        await press('PLAY');
        if ((await fm.state()).playing) bad.push(`${name}: PLAY did not stop it`);
        if (!await until(x => !x.voices, 9000)) bad.push(`${name}: a note was left sounding after it stopped`);
      }
    }
  } finally {
    if ((await fm.state()).playing) await press('PLAY');
    await fm.set(was);
    last = await back();
  }
  return { bad, text: `The four rhythm generators each started, timed over 5 seconds at 120 and 180 BPM, and stopped (notes begun at 120: ${seen.join(', ')}). ${last} Its settings are as they were.` };
}

/* the Learning Hub, walked as a learner would, by the lessons' own data (lessons.json). FM 101's steps don't go on by
 * themselves: a step that is finished says so (STATE's done), and OCT+ is the next one. So each must become done after
 * exactly what it asks for, and OCT+ must then lead to the next step, or after the last to the menu. */
async function toLesson(item) {
  for (let k = 0; k < 40; k++) {                          /* (one click at a time, each looked at) */
    const st = await fm.state();
    if (st.hub !== HUB.menu) return `the menu closed while looking for item ${item + 1}`;
    if (st.item === item) return '';
    const way = st.item < item ? 1 : -1;
    await fm.turn('SELECT', way); await wait(60);
    const now = (await fm.state()).item;
    if (now !== st.item + way) return `one click of SELECT moved the menu from item ${st.item + 1} to ${now + 1}`;
  }
  return `the menu never reached item ${item + 1}`;
}
async function checkLessons({ chapters } = {}, say) {
  const want = [...new Set(chapters?.length ? chapters.map(c => c - 1) : PLAN.map((_, i) => i))];
  if (want.some(c => !PLAN[c])) throw new Error(`The lessons go from 1 to ${PLAN.length}.`);
  const back = await keepSound(), bad = [], refs = new Map(), total = want.reduce((n, c) => n + PLAN[c].steps.length, 0);
  let steps = 0, good = 0, trainer = 0, last = '';
  try {
    /* the sounds to mend, as they should be: read now, since a lesson can't load a patch */
    for (const c of want) for (const s of PLAN[c].steps) if (s.type === 'mend' && !refs.has(s.factory)) {
      await fm.load(s.factory); await wait(60); await fm.read(); refs.set(s.factory, patchControls().map(x => fm.get(x)));
    }
    await press('HOME');
    await press('HOME', { held: 'SEL' });
    if ((await fm.state()).hub !== HUB.menu) { bad.push('SEL + HOME did not open the Learning Hub'); return { bad, text: 'Stopped there.' }; }
    for (const c of want) {
      const plan = PLAN[c], lost = await toLesson(c);
      if (lost) { bad.push(`${lessonName(c)}: ${lost}`); continue; }
      await press('OCT+');
      let st = await fm.state();
      if (st.hub !== HUB.lesson || st.chapter !== c) { bad.push(`${lessonName(c)}: OCT+ did not start it`); break; }
      for (let k = 0; st.step && k < 8; k++) { await press('OCT-'); st = await fm.state(); }      /* (it opens at the first step not done) */
      for (let i = 0; i < plan.steps.length; i++) {
        const s = plan.steps[i], name = `${lessonName(c)}, step ${i + 1}`, t = s.target, tc = t && fm.controls[t.p], was = bad.length;
        say?.(steps, total, name);
        steps++;
        st = await fm.state();
        if (st.hub !== HUB.lesson || st.chapter !== c || st.step !== i) { bad.push(`${name}: expected here, but the FM-1 is at step ${st.step + 1} of lesson ${st.chapter + 1}`); break; }
        if (st.page !== s.page) bad.push(`${name}: it should open the ${PAGES[s.page]} page, and opened ${PAGES[st.page]}`);
        if (s.page === 1 || s.page === 2) if (st.op !== s.op + 1) bad.push(`${name}: it should open on operator ${s.op + 1}, and opened on ${st.op}`);
        if (st.done) bad.push(`${name}: it was done before anything was done`);
        const text = await fm.screen();
        if (!text.includes(s.text)) bad.push(`${name}: the screen doesn't read out the step's words ("${s.text}")`);
        if (text.length > 330) bad.push(`${name}: the screen's words are cut short (${text.length} characters)`);
        await fm.read();
        let did = '';
        if (s.type === 'look') { await sound([60], 300); await press('OCT+'); did = 'a note, then OCT+'; }
        else if (s.type === 'target') {
          const lock = patchControls().find(x => !s.allow.includes(x.i) && fm.get(x) < x.hi), held = fm.get(lock), [moved] = await fm.set([[lock, held + 1]]);
          if (moved !== held) bad.push(`${name}: ${lock.key} moved, though this step should leave only ${tc.key} free`);
          const [got] = await fm.set([[tc, t.v]]);
          did = `${tc.key} set to ${await reads(tc, t.v)}`;
          if (got !== t.v) bad.push(`${name}: ${tc.key} was refused (asked for ${t.v}, it stayed ${got}): the step locks the control it asks for`);
        } else if (s.type === 'do') {
          if (s.act === 'key') { await sound([60], 200); did = 'a key played'; }
          else if (s.act === 'edit') { await press('EDIT'); did = 'EDIT'; }
          else if (s.act === 'op3') { for (let k = 0; k < 3 && (await fm.state()).op !== 3; k++) { await fm.turn('PRESETS', 1); await wait(60); } did = 'PRESETS turned to operator 3'; }
          else if (s.act === 'compare') { await fm.turn('K1', 5); await wait(80); await press('FX', { held: 'SEL' }); did = 'KNOB 1 turned, then SEL + FX'; }
          else bad.push(`${name}: this check doesn't know how to do "${s.act}"`);
        } else if (s.type === 'mend') {
          const all = refs.get(s.factory), pc = patchControls();
          const miss = s.changed.find(x => fm.get(fm.controls[x.p]) !== x.from);
          if (miss) bad.push(`${name}: ${fm.controls[miss.p].key} should begin broken, at ${miss.from}, and is ${fm.get(fm.controls[miss.p])}`);
          const got = await fm.set(pc.map((x, k) => [x, all[k]])), stuck = pc.filter((x, k) => got[k] !== all[k]);
          for (const x of stuck) bad.push(`${name}: ${x.key} was refused, so the sound can't be mended`);
          await press('OCT+');
          did = `the sound set as ${fm.names_[s.factory]} is, then OCT+ to check`;
        }
        if (s.type !== 'look') {
          const ok = await until(x => x.done, 4000);
          if (!ok) {
            const now = await fm.state();
            bad.push(`${name}: not done after ${did}${t ? ` (it is ${await reads(tc)}, and the step wants ${await reads(tc, t.v)})` : ''}${s.type === 'mend' ? ` (it scored ${now.score}%)` : ''}`);
            await press('OCT+', s.type === 'mend' ? { held: 'SEL' } : {});           /* skip it, and carry on */
          } else {
            const after = await fm.screen();
            if (!after.includes(s.done)) bad.push(`${name}: the screen doesn't read out what was heard ("${s.done}")`);
            await press('OCT+');
          }
        }
        const lastOne = i + 1 === plan.steps.length, on = await until(x => (lastOne ? x.hub === HUB.menu : x.hub === HUB.lesson && x.step === i + 1), 1500);
        if (!on) { bad.push(`${name}: OCT+ did not go on to ${lastOne ? 'the menu' : `step ${i + 2}`}`); break; }
        if (bad.length === was) good++;
      }
      if ((await fm.state()).hub !== HUB.menu) { await press('HOME'); if ((await fm.state()).hub === HUB.lesson) await press('HOME'); }
      const off = await toLesson(c), n = plan.steps.length;
      if (off) bad.push(`${lessonName(c)}: afterwards, ${off}`);
      else if (!(await fm.screen()).includes(`STEPS DONE: ${n} OF ${n}`)) bad.push(`${lessonName(c)}: the menu doesn't count all ${n} steps as done`);
    }
    if (!chapters?.length)                                /* the Hub's last three: a round of each is dealt, and left */
      for (let k = 0; k < TIERS.length; k++) {
        const lost = await toLesson(PLAN.length + k);
        if (lost) { bad.push(`Ear Trainer, ${TIERS[k]}: ${lost}`); continue; }
        await press('OCT+');
        const st = await fm.state();
        if (st.hub !== HUB.trainer || st.chapter !== k || !st.phrase || (await fm.screen()).length < 60) bad.push(`Ear Trainer, ${TIERS[k]}: OCT+ did not deal a round and play it`);
        else trainer++;
        for (let h = 0; h < 2 && (await fm.state()).hub === HUB.trainer; h++) await press('HOME');
      }
  } finally {
    for (let k = 0; k < 4 && (await fm.state()).hub; k++) await press('HOME');
    last = await back();
  }
  return { bad, text: `${want.length} lesson${want.length > 1 ? 's' : ''} opened from the Learning Hub's menu, ${steps} steps walked, ${good} of them finished exactly as they ask${trainer ? `, and a round of each of the Ear Trainer's ${trainer} levels opened` : ''}. The steps now count as done, as they do for a learner. ${last}` };
}
/* the Ear Trainer, played as a learner would. At each level, a round lost: three checks of the sound it began with, each a
 * miss with a hint, then the answer. At the last level, rounds until one is won: the target there is a factory sound, so
 * each is tried in turn, by its values. The answer must stay hidden until a round is over. */
async function checkEarTrainer(_, say) {
  const back = await keepSound(), bad = [], sounds = [], base = PLAN.length;
  let last = '', rounds = 0, won = '', hints = 0;
  const stars = async () => +(/STARS: (\d+)/.exec(await fm.screen())?.[1] ?? NaN);
  const hidden = async name => { if (/\(TARGET|It was/.test(await fm.screen())) bad.push(`${name}: the screen gives the answer away before the round is over`); };
  const dealt = async (name, how) => {
    const st = await fm.state();
    if (st.hub !== HUB.trainer || st.tries || st.done || !st.phrase) { bad.push(`${name}: ${how} did not deal a new round and play it`); return false; }
    rounds++; await hidden(name);
    return true;
  };
  try {
    for (let i = 1; i < fm.factory; i++) { await fm.load(i); await wait(60); await fm.read(); sounds.push([fm.names_[i], patchControls().map(c => fm.get(c))]); }
    await press('HOME');
    await press('HOME', { held: 'SEL' });
    if ((await fm.state()).hub !== HUB.menu) { bad.push('SEL + HOME did not open the Learning Hub'); return { bad, text: 'Stopped there.' }; }
    for (let k = 0; k < TIERS.length; k++) {
      const name = `Ear Trainer, ${TIERS[k]}`, lost = await toLesson(base + k);
      say?.(k, TIERS.length + 1, name);
      if (lost) { bad.push(`${name}: ${lost}`); continue; }
      const had = await stars();
      await press('OCT+');
      if (!await dealt(name, 'OCT+')) continue;
      if (!k && !await until(x => !x.phrase, 8000)) bad.push(`${name}: the target and then yours never finished playing`);
      if (!(await fm.state()).phrase) { await press('PLAY'); if (!(await fm.state()).phrase) bad.push(`${name}: PLAY did not play the target`); }
      await sound([60], 150);
      if ((await fm.state()).phrase) bad.push(`${name}: a note did not stop the target`);
      for (let t = 1; t <= 3; t++) {
        await press('OCT+');
        const st = await fm.state();
        if (st.tries !== t) { bad.push(`${name}: check ${t} counted as ${st.tries}`); break; }
        if (st.score >= 85) bad.push(`${name}: the sound it began with scored ${st.score}%, so the round was over before it began`);
        if (st.done !== (t === 3)) bad.push(`${name}: after ${t} misses the round is ${st.done ? 'over' : 'not over'}`);
        const text = await fm.screen();
        if (t < 3) { await hidden(name); if (!/One thing is different|Two or three things differ|A whole factory sound|They sound the same/.test(text)) hints++; else bad.push(`${name}: miss ${t} gave no hint`); }
        else {
          if (!/It was /.test(text)) bad.push(`${name}: after three misses the screen doesn't say what it was`);
          if (!/\(TARGET /.test(text)) bad.push(`${name}: after three misses no knob shows its target`);
        }
      }
      await press('OCT+');
      await dealt(name, 'OCT+ after a round');
      await fm.turn('K1', 5); await wait(60);
      if (!(await fm.state()).edited) bad.push(`${name}: KNOB 1 changed nothing`);
      await press('SAVE', { held: 'SEL' });
      if ((await fm.state()).edited) bad.push(`${name}: SEL + SAVE did not start the round again`);
      await press('OCT-');
      await dealt(name, 'OCT-');
      if (k === TIERS.length - 1) {
        /* three guesses a round. The factory sounds are in the FM-1's own order, so a different three each time */
        for (let n = 0; n < 60 && !won; n++) {
          for (let t = 0; t < 3 && !won; t++) {
            const [guess, vals] = sounds[(n * 3 + t) % sounds.length], pc = patchControls();
            await fm.set(pc.map((c, i) => [c, vals[i]]));
            await press('OCT+');
            const st = await fm.state();
            if (st.score >= 85) {
              won = guess;
              if (!st.done || !(await fm.screen()).includes(guess)) bad.push(`${name}: ${guess} scored ${st.score}% but the round didn't end by naming it`);
            }
          }
          if (!won) { await press('OCT+'); if (!await dealt(name, 'OCT+ after a round')) break; }
        }
        if (!won) bad.push(`${name}: no round could be won with the factory sounds' own values`);
      }
      for (let h = 0; h < 3 && (await fm.state()).hub === HUB.trainer; h++) await press('HOME');
      const now = (await fm.state()).item === base + k ? await stars() : NaN, due = had + (k === TIERS.length - 1 && won ? 1 : 0);
      if (now !== due) bad.push(`${name}: the menu shows ${now} stars, expected ${due}`);
    }
  } finally {
    for (let k = 0; k < 4 && (await fm.state()).hub; k++) await press('HOME');
    last = await back();
  }
  return { bad, text: `${rounds} rounds dealt over the Ear Trainer's ${TIERS.length} levels. At each, one was lost on purpose, with ${hints} hints in all and the answer after three misses${won ? `, and at the last level one was won with ${won}'s values, for one star` : ''}. ${last}` };
}
const report = f => async (args, say) => { const r = await f(args, say); return `${r.text}\n${verdict(r.bad)}`; };
async function checkEverything(_, say) {
  const out = [];
  let n = 0;
  for (const [title, f] of [['Pages', checkPages], ['Controls', checkControls], ['Rhythm', checkRhythm], ['Patches', checkPatches], ['Lessons', checkLessons], ['Ear Trainer', checkEarTrainer]]) {
    try { const r = await f({}, (i, of, what) => say?.(i, of, `${title}: ${what}`)); n += r.bad.length; out.push(`## ${title}\n${r.text}\n${r.bad.length ? verdict(r.bad) : 'All good.'}`); }
    catch (e) { n++; out.push(`## ${title}\nIt could not finish: ${e.message}`); }
  }
  return `${out.join('\n\n')}\n\n## In all\n${n ? `${n} problem${n > 1 ? 's' : ''}, listed above.` : 'No problems.'}`;
}

/* ---- for a learner: the lesson they are in, beside the FM-1's own words ---- */
async function lessonGuide({ chapter } = {}) {
  const st = await fm.state(), inside = st.hub === HUB.lesson, c = chapter ? chapter - 1 : inside ? st.chapter : -1;
  if (chapter && !PLAN[c]) throw new Error(`The lessons go from 1 to ${PLAN.length}.`);
  if (c < 0)
    return `Not in a lesson now. To start one: hold SEL and press HOME for the Learning Hub, pick a lesson with SELECT, and press OCT+. It opens at the first step not done yet. HOME leaves, and the sound from before comes back.${st.hub === HUB.menu ? `\nThe Hub's menu is open, on ${st.item < PLAN.length ? lessonName(st.item) : `the Ear Trainer, ${TIERS[st.item - PLAN.length]}`}.` : ''}${st.hub === HUB.trainer ? '\nThey are in the Ear Trainer: lesson_hint has its controls.' : ''}\nThe lessons:\n${PLAN.map((x, i) => `${i + 1} ${x.title}: ${x.about}`).join('\n')}\nBelow them, the Ear Trainer: ${TIERS.join(', ')}.`;
  const plan = PLAN[c], ref = CHAPTERS[c];
  const out = [`${lessonName(c)}. ${plan.about}`, `The idea: ${ref.idea}`, `Listen for: ${ref.listen}`, `In music: ${ref.music}`, `To try after it: ${ref.next}`,
    `Its steps, as the screen gives them:\n${plan.steps.map((s, i) => `${i + 1} ${s.text}`).join('\n')}`];
  if (inside && st.chapter === c) out.push(`Now: step ${st.step + 1} of ${plan.steps.length}${st.done ? ', done: OCT+ goes on' : ''}. The screen says: ${await fm.screen()}`);
  return out.join('\n\n');
}
async function lessonHint({ show_answer = false } = {}) {
  const st = await fm.state();
  if (st.hub === HUB.trainer)
    return `In the Ear Trainer, ${TIERS[st.chapter]}. ${st.done ? 'This round is over: the target is in yellow, PLAY compares, and OCT+ deals the next sound.' : `${3 - st.tries} tries left. PLAY gives the target, then theirs. Work in this order: is the pitch of the clash the same (ratio, algorithm), the amount of brightness (index, feedback), and how it moves in time (envelopes, LFO)? OCT+ checks, and a miss says in words how the two differ. 85% earns a star.`}\nThe screen says: ${await fm.screen()}`;
  if (st.hub !== HUB.lesson) return 'Not in a lesson step now. lesson_guide says how to start one.';
  const s = PLAN[st.chapter].steps[st.step], out = [`${lessonName(st.chapter)}, step ${st.step + 1}: ${s.text}`];
  if (st.done) out.push(`It is done. What they heard: ${s.done} OCT+ goes on, OCT- goes back.`);
  else if (s.type === 'target') {
    const t = s.target, c = fm.controls[t.p], now = fm.get(c), goal = await reads(c, t.v), have = await reads(c), d = t.v - now, n = Math.abs(d);
    out.push(`The knob: ${c.label}. ${place(c.key)}.`);
    out.push(`It is at ${have} now, and the step wants ${goal}${t.near ? ' (within a click or two is enough)' : ''}.`);
    if (n <= t.near) out.push('That is on the target. Let go for half a second and the step is done. If it isn\'t, SEL + FX may be playing A, the sound from the start: press it again.');
    else out.push(`Turn it ${d > 0 ? 'up, clockwise' : 'down, anticlockwise'}, about ${n} click${n > 1 ? 's' : ''}${c.choices || t.near === 0 ? `, until it says ${goal}` : ''}.`);
    const op = /^op(\d)/.exec(c.key)?.[1], away = c.key !== 'algorithm' && (st.page !== s.page || (op && +op !== st.op));
    if (away) out.push(`They are on ${PAGES[st.page]}${st.page === 1 || st.page === 2 ? ` ${st.op}` : ''} now, so open the right page${op ? ' and operator' : ''} first.`);
    out.push('The target is yellow on the knob and in the picture. Only this knob turns the sound in this step. PLAY gives the target, then theirs.');
  } else if (s.type === 'look') out.push('Nothing to reach. Play a few keys, low and high, then OCT+ goes on.');
  else if (s.type === 'do') out.push({ key: 'Play any key, on the FM-1 or on a MIDI keyboard.', edit: 'Press the EDIT button once.', op3: `Turn the PRESETS knob clockwise until the screen says OPERATOR 3 (it is on ${st.op} now).`, compare: 'Turn KNOB 1 a little while playing. Then hold SEL and press FX: that is A, the sound before. The same again is B, theirs.' }[s.act]);
  else if (s.type === 'mend') {
    out.push(`${st.tries ? `Tried ${st.tries} time${st.tries > 1 ? 's' : ''}, ${st.score}% last time. ` : ''}85% mends it, with as many tries as it takes. PLAY gives the real sound, then theirs. Ask what is different: which harmonics (a ratio), how bright (a modulator's level), or how it moves (an envelope).`);
    if (show_answer) for (const x of s.changed) { const c = fm.controls[x.p]; out.push(`${c.label}: ${await reads(c)} now, ${await reads(c, x.v)} in the real one. ${place(c.key)}.`); }
    else out.push(`${s.changed.length} things were changed, on operator${new Set(s.changed.map(x => fm.controls[x.p].key[2])).size > 1 ? 's' : ''} ${[...new Set(s.changed.map(x => fm.controls[x.p].key[2]))].join(' and ')}. (show_answer names them, for when they ask to be told.)`);
  }
  if (!st.done) out.push(`To pass over it for now: ${s.type === 'mend' ? 'SEL + OCT+' : 'OCT+'}.`);
  return out.join('\n');
}

/* ---- the tools ---- */
const SAVES = 'It loads patches and marks lesson steps as done on the FM-1, so tell the person that first and get their yes.';
const TOOLS = [
  { name: 'lesson_guide', title: 'About this lesson', read: true, description: `For a learner: the lesson they are in (or the one given, 1 to ${PLAN.length}) in plain words: the idea, what to listen for, where it is heard in music, what to try after, its steps, and the step now with what the screen says. Not in a lesson: how to start one, and the list.`,
    props: { chapter: { type: 'integer', minimum: 1, maximum: PLAN.length, description: 'The lesson\'s number, as on the screen' } }, run: lessonGuide },
  { name: 'lesson_hint', title: 'A hint for this step', read: true, description: 'For a learner stuck on a step: which knob on which page, its value now, what the step wants, which way to turn and about how far; or what else the step waits for. Guide them with it rather than setting the value for them. In a step mended by ear, show_answer names what to change: only when they ask to be told.',
    props: { show_answer: { type: 'boolean' } }, run: lessonHint },
  { name: 'glossary', title: 'What a word means', read: true, description: `A word of FM or of synths in plain language. Words: ${Object.keys(GLOSSARY).join(', ')}.`, props: { word: { type: 'string' } }, need: ['word'],
    async run({ word }) {
      const k = word.toLowerCase().trim().replace(/s$/, ''), keys = Object.keys(GLOSSARY);
      const g = keys.find(x => x === word.toLowerCase().trim()) ?? keys.find(x => x === k) ?? keys.find(x => new RegExp(`\\b${x}\\b`).test(k)) ?? (k.length > 3 ? keys.find(x => x.startsWith(k)) : undefined);
      if (!g) throw new Error(`"${word}" is not in the glossary. Words: ${keys.join(', ')}.`);
      return `${g}: ${GLOSSARY[g]}`;
    } },
  { name: 'fm1_status', title: 'What the FM-1 is doing', read: true, description: 'The patch and whether it is edited, the page, the lesson and step, notes sounding, CPU, and the message on screen.', props: {}, run: status },
  { name: 'read_screen', title: 'Read the screen', read: true, description: 'What the FM-1\'s screen shows, in words, with the line that says what is happening to the sound.', props: {}, run: () => fm.screen() },
  { name: 'list_parameters', title: 'Every control', read: true, description: 'Every control by name, with where it is on the panel, its range in words and its value now. search narrows it (part of a name).', props: { search: { type: 'string' } },
    async run({ search = '' }) {
      const s = search.toLowerCase(), cs = fm.controls.filter(c => !s || c.key.includes(s) || c.label.toLowerCase().includes(s)), out = [];
      if (!cs.length) throw new Error(`Nothing matches "${search}". The names begin: op1, op2, op3, algorithm, feedback, brightness, mod_decay, lfo, voice, delay, reverb, chorus, output, settings, rhythm, arp, chords, euclid, turing.`);
      for (const c of cs) { const w = await words(c); out.push(`${c.key} (${c.label}): ${await reads(c)} now. ${c.choices ? c.choices.join(' | ') : `${w[0]} to ${w[w.length - 1]}${AS_SHOWN(c) ? '' : `, stored as ${c.lo} to ${c.hi}`}`}. ${place(c.key)}.`); }
      return out.join('\n');
    } },
  { name: 'describe_sound', title: 'The sound now', read: true, description: 'The sound as it is now: how the operators are wired, and every value in words.', props: {},
    async run() {
      const algo = fm.get('algorithm'), to = [['heard', 'heard', 'heard'], ['heard', 'bends 1', 'heard'], ['heard', 'bends 1', 'bends 1'], ['heard', 'heard', 'bends 1 and 2'], ['heard', 'bends 1', 'bends 2']][algo];
      const st = await fm.state(), out = [st.hub ? 'The sound of this lesson or round.' : `${fm.names_[st.slot]}${st.edited ? ', EDITED' : ''}.`, `algorithm = ${await reads(fm.control('algorithm'))}`];
      for (const n of [1, 2, 3]) {
        const cs = fm.controls.filter(c => c.key.startsWith(`op${n}.`)), bits = [];
        for (const c of cs) bits.push(`${c.key.slice(4)} ${await reads(c)}`);
        out.push(`Operator ${n} (${to[n - 1]}): ${bits.join(', ')}`);
      }
      for (const c of patchControls()) if (!/^op\d|^algorithm/.test(c.key)) out.push(`${c.key} = ${await reads(c)}`);
      return out.join('\n');
    } },
  { name: 'set_parameters', title: 'Change controls', description: 'Sets controls by name, several at once, in the order given; the FM-1\'s screen shows each change and says what it does. Only when the person asks you to set something: a learner should turn the knob. A value can be the words the screen shows ("650 Hz", "x3.50", "2.4", "80%"), a choice\'s name ("STACK", "S&H"), or the number the FM-1 stores. For algorithm and ratio a plain number is the one on the screen (4, 3.5). The nearest reading is used. In a lesson, controls the step locks stay as they were.',
    props: { changes: { type: 'array', minItems: 1, items: { type: 'object', properties: { name: { type: 'string' }, value: { type: ['number', 'string'] } }, required: ['name', 'value'] } } }, need: ['changes'],
    async run({ changes }) {
      const list = changes.map(ch => [fm.control(ch.name), ch.value]), out = [];
      for (const [c, v] of list) await valueOf(c, v);                       /* (all of them make sense, or none is set) */
      for (const [c, v] of list) {
        const ask = await valueOf(c, v), [got] = await fm.set([[c, ask]]);
        out.push(`${c.key} is now ${await reads(c, got)}${got === ask ? '' : ask < c.lo || ask > c.hi ? ' (it goes no further)' : ' (it stayed there: this lesson step leaves another knob free, not this one)'}`);
      }
      return out.join('\n');
    } },
  { name: 'list_patches', title: 'The patches', read: true, description: 'Every place a sound can be: F01 onwards (factory) and U01 to U64 (theirs).', props: {},
    async run() { fm.names_ = await fm.names(); return fm.names_.join('\n'); } },
  { name: 'load_patch', title: 'Load a patch', description: 'Loads a patch (F01 onwards, or U01 to U64: list_patches has them). Changes to the sound that aren\'t saved are lost, so ask first if fm1_status says EDITED. Not in a lesson.',
    props: { slot: { type: 'string' } }, need: ['slot'],
    async run({ slot }) { const i = slotOf(slot); await fm.load(i); await wait(60); return `Loaded ${fm.names_[i]}.`; } },
  { name: 'save_patch', title: 'Save the sound', destroy: true, description: 'Saves the sound to U01 to U64, over what is there. Only when the person asked for it, and to the place they chose.',
    props: { slot: { type: 'string', description: 'U01 to U64' }, name: { type: 'string', maxLength: 11, description: 'Letters, figures and - + & . /' } }, need: ['slot'],
    async run({ slot, name = '' }) {
      const i = slotOf(slot); if (i < fm.factory) throw new Error('A factory patch can\'t be saved over: give U01 to U64.');
      const was = fm.names_[i]; await fm.save(i - fm.factory, name.trim()); await wait(100); fm.names_ = await fm.names();
      return `Kept as ${fm.names_[i]} (${was} was there). The FM-1 writes it for good once it is silent and says SAVED: don't switch off before that.`;
    } },
  { name: 'play_notes', title: 'Play notes', description: 'Plays notes together for a while (MIDI numbers, 60 is middle C), then lets go. They come out of the FM-1, and you can\'t hear them: ask what the person heard. With the emulator\'s firmware it measures how loud they were.',
    props: { notes: { type: 'array', minItems: 1, maxItems: 8, items: { type: 'integer', minimum: 0, maximum: 127 } }, seconds: { type: 'number', minimum: 0.05, maximum: 8 }, velocity: { type: 'integer', minimum: 1, maximum: 127 } }, need: ['notes'],
    async run({ notes, seconds = 1, velocity = 100 }) { const lv = await sound(notes, seconds * 1000, velocity); return `Played ${notes.join(', ')} for ${seconds} s.${lv ? ` Measured: ${lv.rms_db} dB, peak ${lv.peak_db} dB.` : ''}`; } },
  { name: 'press_button', title: 'Press a button', description: `Presses a button as a finger would. with: another button held down meanwhile (SEL + HOME opens the Learning Hub, SEL + FX compares). PLAY starts and stops the rhythm generator, ARP shows its pages. Buttons: ${BUTTONS.join(', ')}.`,
    props: { button: { type: 'string', enum: BUTTONS }, with: { type: 'string', enum: BUTTONS }, hold_ms: { type: 'integer', minimum: 20, maximum: 5000 } }, need: ['button'],
    async run({ button, with: held, hold_ms = 80 }) { await press(button, { ms: hold_ms, held }); return `${held ? `${held} + ` : ''}${button} pressed.\n${await status()}`; } },
  { name: 'turn_knob', title: 'Turn a knob', description: `Turns a knob by clicks, + is clockwise. Knobs: ${ENCODERS.join(', ')} (K1 to K4 are the four under the screen).`,
    props: { knob: { type: 'string', enum: ENCODERS }, clicks: { type: 'integer', minimum: -63, maximum: 63 } }, need: ['knob', 'clicks'],
    async run({ knob, clicks }) { for (let i = 0; i < Math.abs(clicks); i++) { await fm.turn(knob, Math.sign(clicks)); await wait(40); }   /* (a switch moves once a turn, however far) */
      await wait(40); return `${knob} turned ${clicks > 0 ? '+' : ''}${clicks}.\n${await fm.screen()}`; } },
  { name: 'panic', title: 'Silence', description: 'Stops every note at once.', props: {}, async run() { await fm.panic(); return 'Silent.'; } },
  { name: 'check_pages', title: 'Check that every page opens', description: 'Presses every page button in turn from Home and checks that each opens the page it should, with words to read on its screen. Changes nothing. Not in a lesson.', props: {}, run: report(checkPages) },
  { name: 'check_controls', title: 'Check that every control works', description: 'Sets every control to its lowest, highest and middle value and one past each end, checks that it takes each and stops at its ends and that every value has words that fit the screen, then puts it back. Not in a lesson. About a minute on an FM-1.', props: {}, run: report(checkControls) },
  { name: 'check_patches', title: 'Check that every factory patch plays', description: 'Loads every factory patch, checks it, and plays a chord on it. With the emulator\'s firmware it also measures each. The sound from before comes back at the end. Not in a lesson.',
    props: { seconds: { type: 'number', minimum: 0.2, maximum: 4 } }, run: report(checkPatches) },
  { name: 'check_rhythm', title: 'Check that the rhythm generator plays in time', description: 'Starts each of the four generators, counts its notes against the tempo, and checks that it stops with no note left sounding. The sound and settings from before come back. Not in a lesson. About two minutes on an FM-1.', props: {}, run: report(checkRhythm) },
  { name: 'check_lessons', title: 'Check that every lesson can be finished', description: `Walks the whole Learning Hub (or the lessons given) as a learner would and checks that every step opens, reads out, and is done by exactly what it asks for. ${SAVES} A few minutes on an FM-1.`,
    props: { chapters: { type: 'array', items: { type: 'integer', minimum: 1, maximum: PLAN.length } } }, run: report(checkLessons) },
  { name: 'check_ear_trainer', title: 'Check that the Ear Trainer works', description: 'Plays the Ear Trainer as a learner would: at each level a round lost, with its hints and its answer, and at the last a round won. It loads patches and adds one star to the last level, so tell the person that first and get their yes. A few minutes on an FM-1.', props: {}, run: report(checkEarTrainer) },
  { name: 'check_everything', title: 'Check that everything works', description: `Checks that every page, control, patch, rhythm and lesson and the Ear Trainer work, one after another. ${SAVES} It also adds one Ear Trainer star. Several minutes on an FM-1: if it is moved to the background, wait for its result rather than starting it again.`, props: {}, run: checkEverything },
];
const toolList = () => TOOLS.map(t => ({ name: t.name, title: t.title, description: t.description,
  inputSchema: { type: 'object', properties: t.props, ...(t.need ? { required: t.need } : {}), additionalProperties: false },
  annotations: { title: t.title, readOnlyHint: !!t.read, destructiveHint: !!t.destroy, openWorldHint: false } }));

/* ---- JSON-RPC ---- */
const INSTRUCTIONS = `FM 101 is a three-operator FM synth with a course built in, on an M-VAVE FM-1 plugged in over USB. You are its assistant: you know this synth and its Learning Hub.
Helping someone learn comes first. lesson_guide explains the lesson they are in, lesson_hint helps when a step is stuck, glossary explains words, and read_screen and describe_sound show what they have in front of them. Teach rather than do: let them turn the knobs, and set values for them only when they ask. You can't hear the FM-1, so say what to listen for, then ask what they hear and go on from their answer. Keep it to one idea at a time.
You can work the FM-1 with them too: controls, buttons, knobs, notes, patches, and the rhythm generator (PLAY), which keeps a chord going so that they have both hands for the knobs. Never save a patch unless they ask. Ask before loading over a sound that is EDITED.
If they want to know that their FM-1 is working, check_everything checks that every page, control, patch and lesson works. It and check_lessons load patches and mark lesson steps as done, and it and check_ear_trainer add a star, so say so before you run them. They can take minutes: if one is moved to the background, wait for its result rather than starting it again.`;
const out = m => process.stdout.write(JSON.stringify({ jsonrpc: '2.0', ...m }) + '\n');
let chain = Promise.resolve();
async function call(id, { name, arguments: args = {}, _meta }) {
  const t = TOOLS.find(x => x.name === name), token = _meta?.progressToken;
  if (!t) return out({ id, error: { code: -32602, message: `No tool "${name}"` } });
  let sent = 0;
  const say = token === undefined ? undefined : (i, of, message) => { if (Date.now() - sent > 1000) { sent = Date.now(); out({ method: 'notifications/progress', params: { progressToken: token, progress: ++say.n, message: `${message} (${i + 1} of ${of})` } }); } };
  if (say) say.n = 0;
  try {
    for (const k of t.need || []) if (args[k] === undefined) throw new Error(`"${k}" is missing.`);
    await fm1();
    out({ id, result: { content: [{ type: 'text', text: await t.run(args, say) }] } });
  } catch (e) { out({ id, result: { content: [{ type: 'text', text: e.message }], isError: true } }); }
}
function serve() {
  createInterface({ input: process.stdin }).on('line', s => {
    if (!s.trim()) return;
    let m; try { m = JSON.parse(s); } catch (_) { return out({ id: null, error: { code: -32700, message: 'Not JSON' } }); }
    if (m.id === undefined) return;                            /* (a notification) */
    if (m.method === 'initialize') return out({ id: m.id, result: { protocolVersion: m.params?.protocolVersion ?? '2025-06-18', capabilities: { tools: {} }, serverInfo: { name: 'fm-101', title: 'FM 101', version: VERSION }, instructions: INSTRUCTIONS } });
    if (m.method === 'ping') return out({ id: m.id, result: {} });
    if (m.method === 'tools/list') return out({ id: m.id, result: { tools: toolList() } });
    if (m.method === 'tools/call') { chain = chain.then(() => call(m.id, m.params || {})); return; }   /* one at a time: it is one instrument */
    out({ id: m.id, error: { code: -32601, message: `No method ${m.method}` } });
  }).on('close', () => chain.then(() => { if (fm) fm.link.close(); process.exit(0); }));
}
if (!process.argv.includes('--tools')) serve(); else console.log(JSON.stringify(toolList()));
