// SPDX-License-Identifier: MPL-2.0
// Every control of FM 101 at a glance, live over USB: the installer page's Controls tab. The controls are the FM-1's own
// (fm.js asks it); before one is connected the page shows controls.json, the firmware inside this page with its first
// sound. As a control moves, the FM-1's own words about it show here too. Nothing is kept on the FM-1 until Save.
// (From Subtract 101's web/control/panel.js.)
import { FM, HUB, PAGES } from './fm.js';
import { askAll } from '../../base/web/fm1ports.js';

const SNAP = /*SNAP*/null;                                     // controls.json
const $ = (tag, props = {}, ...kids) => { const e = document.createElement(tag); for (const [k, v] of Object.entries(props)) k in e ? (e[k] = v) : e.setAttribute(k, v); e.append(...kids); return e; };
/* (the screen has room for "DLY TIME"; the page for the word) */
const LONG = { 'delay.time': 'Echo time', 'delay.mix': 'Echo', 'reverb.size': 'Room size', 'lfo.target': 'LFO moves', 'voice.mono': 'Chords or one note', 'rhythm.generator': 'PLAY starts' };
const HOME = ['algorithm', 'brightness', 'feedback', 'mod_decay', 'output'];      // (its knobs' order)
const NAMES = { op: 'OP', lfo: 'LFO', midi: 'MIDI', hz: 'Hz' };
const nice = c => LONG[c.key] ?? c.label.replace(/^OP \d /, '').toLowerCase().split(' ').map((w, n) => NAMES[w] ?? (n ? w : w.charAt(0).toUpperCase() + w.slice(1))).join(' ');
const root = document.getElementById('fmc');
/* the FM-1's pages, as cards. An operator's card says what it does in this wiring */
const GROUPS = [
  ['The whole sound', /^(algorithm|brightness|feedback|mod_decay|output)$/], ['Operator 1', /^op1\./, 0], ['Operator 2', /^op2\./, 1], ['Operator 3', /^op3\./, 2],
  ['LFO', /^lfo\./], ['Echo and chorus', /^(delay\.|chorus$)/], ['Reverb', /^reverb\./], ['Voices', /^voice\./], ['Rhythm', /^rhythm\./], ['Arpeggio', /^arp\./, , 0], ['Chords', /^chords\./, , 1], ['Euclid', /^euclid\./, , 2], ['Turing', /^turing\./, , 3], ['Settings', /^settings\./]];
const ROLE = [['heard', 'heard', 'heard'], ['heard', 'bends 1', 'heard'], ['heard', 'bends 1', 'bends 1'], ['heard', 'heard', 'bends 1 and 2'], ['heard', 'bends 1', 'bends 2']];

let fm = null, link = null, access = null, live = false, spec = SNAP.controls, values = SNAP.values.slice(), names = SNAP.names;
let timer = 0, busy = false, dragging = null, words = new Map(Object.entries(SNAP.texts));
const cells = new Map(), rows = new Map(), roles = [], cards = [];         // control -> fn(value) that shows it; its row; the cards' roles
const waiting = new Map();                                     // control -> newest value, until sent
const ui = {}, asking = new Set();
const at = key => values[spec.find(c => c.key === key).i];

const say = (t, bad) => { ui.status.textContent = t; ui.status.classList.toggle('bad', !!bad); };
/* how a value reads. A LEVEL is a loudness or an index by the wiring, so its words are kept for each algorithm */
const wordsKey = c => (/\.level$/.test(c.key) ? `${c.key} ${at('algorithm')}` : c.key);
function reads(c, v) {
  if (c.choices) return c.choices[v - c.lo] ?? String(v);
  const k = wordsKey(c), w = words.get(k);
  if (w) return w[v - c.lo] ?? String(v);
  if (live && !asking.has(k)) {                                // (another build's words: from the FM-1, once)
    asking.add(k);
    fm.texts(c).then(t => { if (wordsKey(c) === k) { words.set(k, t); paint(c); } }, () => {}).finally(() => asking.delete(k));
  }
  return '';
}

/* ---- sending: one message under way at a time, each control's newest value in the next ---- */
function put(c, v) {
  v = Math.min(c.hi, Math.max(c.lo, v));
  values[c.i] = v; paint(c);
  if (live) { waiting.set(c, v); pump(); }
}
async function pump() {
  if (busy || !live) return;
  busy = true;
  try {
    while (waiting.size) {
      const list = [...waiting.entries()];
      waiting.clear();
      const got = await fm.set(list);
      list.forEach(([c, v], n) => {
        if (got[n] !== v && c.scope === 0) say(`${nice(c)} stays where it is: this lesson step leaves another knob free.`);
        if (!waiting.has(c)) { values[c.i] = got[n]; if (dragging !== c || got[n] !== v) paint(c); }
      });
      await teach();
    }
  } catch (e) { lost(e); }
  busy = false;
}
const paint = c => {
  cells.get(c)?.(values[c.i]);
  if (c.key === 'algorithm') wiring();
  if (c.key === 'rhythm.generator') cards.forEach((e, n) => e.classList.toggle('off', n !== values[c.i]));
  if (/pitch_mode$/.test(c.key)) pitch(c.key.slice(0, 3));
};
function wiring() {
  roles.forEach((e, o) => { const r = ROLE[at('algorithm')][o]; e.textContent = r; e.classList.toggle('heard', r === 'heard'); });
  spec.filter(c => /\.level$/.test(c.key)).forEach(c => cells.get(c)?.(values[c.i]));
}
function pitch(op) {                                            /* a ratio, or a fixed frequency: the one in use */
  const fixed = at(`${op}.pitch_mode`) === 1;
  for (const c of spec) if (c.key === `${op}.ratio` || c.key === `${op}.fixed_hz`) { const r = rows.get(c); if (r) r.hidden = (c.key === `${op}.ratio`) === fixed; }
}

/* ---- a control: a slider with its value in words, or a list of its choices ---- */
function control(c) {
  const id = `fmc-c${c.i}`, lab = $('label', { htmlFor: id }, nice(c));
  let row;
  if (c.choices) {
    const s = $('select', { id }, ...c.choices.map((t, n) => $('option', { value: c.lo + n }, t)));
    s.onchange = () => put(c, +s.value);
    cells.set(c, v => { s.value = v; });
    row = $('div', { className: 'fmc-c' }, lab, s);
  } else {
    const r = $('input', { type: 'range', id, min: c.lo, max: c.hi, step: 1 }), o = $('output', { htmlFor: id });
    r.oninput = () => { dragging = c; put(c, +r.value); };
    r.onchange = () => { dragging = null; };
    cells.set(c, v => { r.value = v; o.textContent = reads(c, v); r.setAttribute('aria-valuetext', o.textContent); });
    row = $('div', { className: 'fmc-c' }, lab, r, o);
  }
  rows.set(c, row);
  return row;
}

/* ---- the page ---- */
function shell() {
  ui.status = $('p', { id: 'fmc-status', role: 'status', 'aria-live': 'polite' });
  ui.connect = $('button', { type: 'button', onclick: connect }, 'Connect');
  ui.slot = $('select', { id: 'fmc-slot' });
  ui.slot.onchange = () => load(+ui.slot.value);
  ui.where = $('p', { className: 'fmc-where' });
  ui.saveTo = $('select', { 'aria-label': 'Save to' });
  ui.saveName = $('input', { type: 'text', maxLength: 11, placeholder: 'NAME', 'aria-label': 'Name to save under', autocapitalize: 'characters' });
  ui.save = $('button', { type: 'button', className: 'plain', onclick: save }, 'Save');
  ui.play = $('button', { type: 'button', className: 'plain', onclick: async () => { await act(() => fm.button('PLAY', 1)); setTimeout(() => act(() => fm.button('PLAY', 0)), 80); } }, 'Play');
  ui.panic = $('button', { type: 'button', className: 'plain', onclick: () => act(() => fm.panic(), 'All notes off.') }, 'All notes off');
  ui.about = $('b', {});
  ui.words = $('span', {}, 'Connect, then move something: the FM-1 says here what is happening to the sound.');
  ui.body = $('div', { className: 'fmc-body' });
  root.append(
    $('div', { className: 'fmc-top' },
      $('div', {}, $('h1', {}, 'Controls'), $('p', { className: 'fmc-dim' }, 'Every control of FM 101, live over USB. What you move here you hear at once, and the FM-1 shows it. A sound is only kept when you save it.')),
      $('div', { className: 'fmc-link' }, ui.connect, ui.status)),
    $('div', { className: 'fmc-bar' },
      $('div', { className: 'fmc-row' }, $('label', { htmlFor: 'fmc-slot' }, 'Sound'), ui.slot, ui.play, ui.where, $('span', { className: 'gap' }), ui.saveTo, ui.saveName, ui.save, ui.panic),
      $('p', { className: 'fmc-says' }, ui.about, ui.words)),
    ui.body);
}
function slots() {
  ui.slot.replaceChildren(...names.map((n, i) => $('option', { value: i }, n)));
  ui.saveTo.replaceChildren(...names.slice(SNAP.factory).map((n, i) => $('option', { value: i }, n)));
}
function build() {
  cells.clear(); rows.clear(); roles.length = cards.length = 0;
  ui.body.replaceChildren(...GROUPS.map(([title, re, op, gen]) => {
    const h = $('h2', {}, title);
    if (op !== undefined) { roles[op] = $('span', { className: 'fmc-role' }); h.append(' ', roles[op]); }
    const card = $('section', { className: `fmc-sec${op !== undefined ? ' fmc-op' : ''}` }, h, $('div', { className: 'fmc-grid' }, ...spec.filter(c => re.test(c.key)).sort((a, b) => HOME.indexOf(a.key) - HOME.indexOf(b.key)).map(control)));
    if (gen !== undefined) cards[gen] = card;
    return card;
  }).filter(e => spec.length > 60 || e.querySelector('.fmc-c')));
  spec.forEach(paint);
  slots(); lock();
}
const lock = () => root.querySelectorAll('.fmc-body input, .fmc-body select, .fmc-bar select, .fmc-bar input, .fmc-bar button').forEach(e => { e.disabled = !live; });

async function act(f, note) {
  if (!live) return;
  try { await f(); if (note) say(note); follow(); } catch (e) { fm.lost ? lost(e) : say(e.message, true); }
}
let edited = false;
async function load(i) {
  if (edited && !confirm('The sound has changes that aren’t saved. Load another one and lose them?')) { follow(); return; }
  await act(() => fm.load(i), `Loaded ${names[i]}.`);
}
async function save() {
  const i = +ui.saveTo.value, name = ui.saveName.value.trim(), slot = names[SNAP.factory + i];
  if (!confirm(`Save the sound as ${slot.slice(0, 3)}${name ? ` ${name.toUpperCase()}` : ''}, over ${slot.slice(4)}?`)) return;
  await act(() => fm.save(i, name), 'Kept. The FM-1 writes it once the sound stops, and says SAVED: don’t switch off before that.');
  if (live) try { names = await fm.names(); slots(); follow(); } catch (e) { lost(e); }
}
/* the live teacher's words, as the FM-1 has them */
async function teach() {
  if (!fm.says || teach.no) return;
  try { const s = await fm.says(); if (s.text !== ui.words.textContent) ui.words.textContent = s.text; ui.about.textContent = s.control ? `${s.control}  ` : ''; }
  catch (e) { if (fm.lost) throw e; teach.no = true; ui.words.textContent = ''; }          // (a build from before it could be asked)
}

/* ---- following the FM-1: what it shows, and any value turned on its panel ---- */
async function follow() {
  clearTimeout(timer);
  if (!live) return;
  if (!document.hidden && !root.hidden) {
    try {
      const st = await fm.state();
      edited = st.edited && !st.hub;
      if (document.activeElement !== ui.slot) ui.slot.value = st.slot;
      ui.slot.disabled = !!st.hub; ui.save.disabled = !!st.hub; ui.play.disabled = !!st.hub; ui.play.textContent = st.playing ? 'Stop' : 'Play';
      ui.where.textContent = [st.hub === HUB.lesson ? `Lesson ${st.chapter + 1}, step ${st.step + 1}${st.done ? ', done' : ''}` : st.hub === HUB.menu ? 'Learning Hub' : st.hub ? 'Ear Trainer' : edited ? 'EDITED' : '',
        `${PAGES[st.page] ?? ''} page`, st.unwritten ? 'waiting to save' : ''].filter(Boolean).join(' · ');
      if (!waiting.size && !busy && dragging === null) {
        const old = values, now = (await fm.read()).slice();
        if (!waiting.size && !busy && dragging === null) { values = now; spec.forEach(c => { if (old[c.i] !== now[c.i]) paint(c); }); }
        await teach();
      }
    } catch (e) { return lost(e); }
  }
  clearTimeout(timer);
  timer = setTimeout(follow, 400);
}

class PortLink {
  constructor(p) { this.p = p; this.onmessage = null; this.hear = e => this.onmessage && this.onmessage(e.data); p.input.addEventListener('midimessage', this.hear); }
  send(b) { this.p.output.send(b); }
  close() { this.p.input.removeEventListener('midimessage', this.hear); }
}
let trying = false, was = false;
async function connect() {
  if (trying || live) return;
  if (!navigator.requestMIDIAccess) return say('This browser can’t reach USB MIDI. Open this page in Chrome or Edge on a computer.', true);
  trying = true; ui.connect.disabled = true; say('Looking for the FM-1…');
  try {
    if (!access) {
      try { access = await navigator.requestMIDIAccess({ sysex: true }); } catch (_) { throw new Error('MIDI wasn’t allowed. Allow it in the site settings, beside the address, and press Connect again.'); }
      access.addEventListener('statechange', changed);
    }
    const found = await askAll(access);
    if (!found.length) throw new Error('No FM-1 found. Plug it in by USB, switch it on, and press Connect again.');
    say('Reading its controls…');
    let why = '';
    fm = null;
    for (const p of found) {
      link = new PortLink(p);
      try { fm = await new FM(link).open(1500); break; } catch (e) {
        link.close(); fm = null;
        why = /did not answer/.test(e.message) ? `This FM-1 runs ${p.firmware}, which can’t be controlled from here. Install FM 101 0.4 or later on the Install tab.` : e.message;
      }
    }
    if (!fm) throw new Error(why);
    spec = fm.controls; values = fm.values.slice(); names = await fm.names();
    words = new Map(fm.version === SNAP.version ? Object.entries(SNAP.texts) : []);
    live = true; teach.no = false; waiting.clear(); busy = false;
    build();
    was = true; ui.connect.hidden = true;
    say(`Connected: FM 101 ${fm.version}.`);
    follow();
  } catch (e) { say(e.message, true); }
  trying = false; ui.connect.disabled = false;
}
function lost(e) {
  if (!live) return;
  live = false; link.close(); clearTimeout(timer); waiting.clear();
  ui.connect.hidden = false; lock();
  say(`The FM-1 is gone${e && !/did not answer/.test(e.message) ? '' : ': it stopped answering'}. Plug it back in, or press Connect.`, true);
}
function changed() {
  if (live && link.p.output.state === 'disconnected') lost(new Error('unplugged'));
  else if (!live && !trying && was && !root.hidden) setTimeout(() => { if (!live) connect(); }, 1500);
}

/* ---- the two tabs ---- */
const tabs = ['install', 'controls'].map(n => document.getElementById(`tab-${n}`));
function tab() {
  const on = /^#controls\b/.test(location.hash);
  document.body.classList.toggle('fmc-on', on); root.hidden = !on;
  tabs.forEach((t, n) => { const sel = !!n === on; t.setAttribute('aria-selected', sel); t.tabIndex = sel ? 0 : -1; });
  if (on) follow();
  if (on && !live && navigator.permissions) navigator.permissions.query({ name: 'midi', sysex: true }).then(p => { if (p.state === 'granted') connect(); }, () => {});
}
tabs.forEach((t, n) => {
  t.onclick = () => { history.replaceState(null, '', n ? '#controls' : '#install'); tab(); };
  t.onkeydown = e => { if (e.key === 'ArrowRight' || e.key === 'ArrowLeft') { tabs[1 - n].click(); tabs[1 - n].focus(); } };
});
addEventListener('hashchange', tab);
addEventListener('pagehide', () => { if (live) link.close(); });
shell(); build();
say(`Not connected. This is ${names[SNAP.slot]}, as the firmware inside this page has it.`);
tab();
