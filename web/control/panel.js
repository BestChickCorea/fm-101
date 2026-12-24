// SPDX-License-Identifier: MPL-2.0
// FM 101 on one screen, live over USB: the installer page's Controls tab. The main controls, a map of the sound that is also
// its menu, and an editor for the part chosen there. "All controls" is the other layout: every one of them at once.
// The controls are the FM-1's own (fm.js asks it). Before one is connected the page shows controls.json, the firmware
// inside this page with its first sound. Nothing is kept on the FM-1 until Save.
// Each control says where it is on the FM-1 and what it is doing to the sound now. Neither is written here: the places are
// found by turning every knob of the firmware (tools/make_controls.mjs), the words are the firmware's (teacher.js).
// The emulator's page has it too, under the emulator (web/emulator.html): there window.fm101Emu is the FM-1.
import { FM, HUB, PAGES, nice } from './fm.js';
import { askAll } from '../../base/web/fm1ports.js';
import { teacher } from './teacher.js';

const SNAP = /*SNAP*/null;                                     // controls.json
const $ = (tag, props = {}, ...kids) => { const e = document.createElement(tag); for (const [k, v] of Object.entries(props)) k in e ? (e[k] = v) : e.setAttribute(k, v); e.append(...kids); return e; };
const S = (tag, props = {}, ...kids) => { const e = document.createElementNS('http://www.w3.org/2000/svg', tag); for (const [k, v] of Object.entries(props)) e.setAttribute(k, v); e.append(...kids); return e; };
const wait = ms => new Promise(r => setTimeout(r, ms));
const root = document.getElementById('fmc');
const EMU = window.fm101Emu ?? null;                           // { power(), send(bytes) }, and hear, alive set here
const T = EMU ? {
  connect: 'Turn on', off: 'It is off.', start: 'Turn it on, then move something: here it says what is happening to the sound.', wait: 'Starting…', on: 'On',
  where: 'in this browser', saved: 'Saved. You can close this page.', kept: 'Kept. It is written once the sound stops, and says SAVED: don’t close this page before that.' } : {
  connect: 'Connect', off: 'Not connected.', start: 'Connect, then move something: the FM-1 says here what is happening to the sound.', wait: 'Looking for the FM-1…', on: 'Connected',
  where: 'on the FM-1', saved: 'Saved. You can switch off.', kept: 'Kept. The FM-1 writes it once the sound stops, and says SAVED: don’t switch off before that.' };
const TEACH = teacher(Uint8Array.from(atob(/*TEACHER*/''), c => c.charCodeAt(0)), SNAP.controls);
/* the settings have no words on the FM-1 */
const SETTING = {
  theme: 'The colors of the FM-1’s screen. Two themes are high contrast.', key_velocity: 'The keys only estimate how hard you press. EVEN smooths that out, FULL RANGE leaves it, FIXED ignores it.',
  midi_channel: 'The channel it listens to from a MIDI keyboard.', tune: 'Tunes everything, in hundredths of a semitone.',
  ear_comfort: 'Softens the harshest highs, for long sessions.', low_motion: 'Slows the moving pictures on the FM-1’s screen.' };
const words_ = key => TEACH.words(key) || SETTING[key.replace('settings.', '')] || '';
/* where a control is: its knob, for beside its name; and the whole way to it */
const knobOf = key => { const p = SNAP.places[key]; return !p ? '' : typeof p.knob === 'string' ? p.knob : p.line ? `LINE ${p.line}` : `${p.sel ? 'SEL + ' : ''}KNOB ${p.knob}`; };
const wayTo = key => { const p = SNAP.places[key]; return !p ? '' : typeof p.knob === 'string' ? `On the FM-1: the ${p.knob} ${p.button ? 'button' : 'knob'}` : `On the FM-1: press ${p.button}${p.presses > 1 ? ` until ${p.page} shows` : ''}, ${p.op ? `PRESETS to operator ${p.op}, ` : p.line ? `SELECT to line ${p.line}, ` : ''}${p.sel ? 'hold SEL and ' : ''}turn KNOB ${p.knob}`; };
/* the buttons that open these controls, in order */
const buttonsOf = keys => [...new Set(keys.map(k => { const p = SNAP.places[k]; return p?.button && (p.presses === 2 && p.button === 'FX' ? 'FX twice' : p.button); }).filter(Boolean))].join(', ');
const STOPPED = 'The emulator stopped. Press Turn on.';
const MAIN = ['algorithm', 'brightness', 'feedback', 'mod_decay', 'output'];      // the FM-1's Home screen, in its knobs' order
const GENS = ['arp', 'chords', 'euclid', 'turing'];

/* the wiring of each algorithm: the operators from left to right, and what each one bends. In every one of them a modulator
 * can stand beside what it bends, so one row shows them all */
const WIRES = [[[1, 2, 3], {}], [[2, 1, 3], { 2: [1] }], [[2, 1, 3], { 2: [1], 3: [1] }], [[1, 3, 2], { 3: [1, 2] }], [[3, 2, 1], { 3: [2], 2: [1] }]];
const wires = () => WIRES[at('algorithm')] ?? [[1, 2, 3], {}];
const role = op => { const to = wires()[1][op]; return to ? `Bends ${to.join(' and ')}` : 'Heard'; };

/* the parts of the map, and what the editor shows for each */
const part = (id, name, keys) => ({ id, name, keys });
const PARTS = [
  part('rhythm', 'Rhythm', () => ['rhythm.generator', 'rhythm.tempo', ...spec.filter(c => c.key.startsWith(GENS[at('rhythm.generator')] + '.')).map(c => c.key)]),
  part('voices', 'Voices', () => ['voice.mono', 'voice.glide']),
  part('lfo', 'LFO', () => ['lfo.target', 'lfo.wave', 'lfo.rate', 'lfo.depth']),
  ...[1, 2, 3].map(n => part(`op${n}`, `Operator ${n}`, () => ['pitch_mode', 'wave', at(`op${n}.pitch_mode`) === 1 ? 'fixed_hz' : 'ratio', 'fine', 'level', 'velocity'].map(k => `op${n}.${k}`))),
  part('echo', 'Echo and chorus', () => ['delay.time', 'delay.mix', 'chorus']),
  part('reverb', 'Reverb', () => ['reverb.size', 'reverb.mix']),
  part('settings', 'Settings', () => spec.filter(c => c.key.startsWith('settings.')).map(c => c.key))];
const ABOUT = {
  rhythm: 'It plays by itself, so both hands are free. Play starts and stops it.', voices: 'How your keys play the sound.', lfo: 'A slow wave that moves something for you.',
  echo: 'Repeats, and a wider sound.', reverb: 'The room around the sound.', settings: 'For the FM-1 itself. They are not part of a sound.' };
/* the other layout: the FM-1's pages, as cards, and whatever this page has no place for */
const GROUPS = [
  ['The whole sound', /^(algorithm|brightness|feedback|mod_decay|output)$/], ['Operator 1', /^op1\./, 1], ['Operator 2', /^op2\./, 2], ['Operator 3', /^op3\./, 3],
  ['LFO', /^lfo\./], ['Echo and chorus', /^(delay\.|chorus$)/], ['Reverb', /^reverb\./], ['Voices', /^voice\./], ['Rhythm', /^rhythm\./], ['Arpeggio', /^arp\./, , 0], ['Chords', /^chords\./, , 1], ['Euclid', /^euclid\./, , 2], ['Turing', /^turing\./, , 3], ['Settings', /^settings\./]];

let fm = null, link = null, access = null, live = false, spec = SNAP.controls, values = SNAP.values.slice(), names = SNAP.names;
let timer = 0, busy = false, words = new Map(Object.entries(SNAP.texts)), byKey = new Map(spec.map(c => [c.key, c]));
let cells = [];                                                // { c, show, where }: everything on the page that shows a control
const waiting = new Map();                                     // control -> newest value, until sent
const ui = {}, asking = new Set(), boxes = new Map();
let chosen = 'op1', view = 'one', st = null;                   // the part in the editor; which layout; the FM-1's last state
const at = key => { const c = byKey.get(key); return c && values[c.i]; };
const has = key => byKey.has(key);

/* every control's words, as things are now: one may change what another does */
function explain() {
  cancelAnimationFrame(explain.f);
  explain.f = requestAnimationFrame(() => {
    TEACH.at(at);
    for (const e of cells) if (e.ex) { const t = words_(e.c.key); if (e.ex.textContent !== t) e.ex.textContent = t; }
  });
}
const say = (t, bad) => { ui.status.lesson = ui.status.keeping = false; ui.status.textContent = t; ui.status.classList.toggle('bad', !!bad); };
/* how a value reads. A LEVEL is a loudness or an index by the wiring, so its words are kept for each algorithm */
const wordsKey = c => (/\.level$/.test(c.key) ? `${c.key} ${at('algorithm')}` : c.key);
function reads(c, v = values[c.i]) {
  if (c.choices) return c.choices[v - c.lo] ?? String(v);
  const k = wordsKey(c), w = words.get(k);
  if (w) return w[v - c.lo] ?? String(v);
  if (live && !asking.has(k)) {                                // (another build's words: from the FM-1, once)
    asking.add(k);
    fm.texts(c).then(t => { words.set(k, t); if (wordsKey(c) === k) paint(c); }, () => {}).finally(() => asking.delete(k));
  }
  return '';
}

/* ---- undo: a step is one drag, one press, or a run of key presses on one control ---- */
let steps = [], held = 0, grips = 0;                           // held: the number of the drag under way, 0 if none
function remember(c, old, whole) {
  const now = performance.now(), last = steps[steps.length - 1];
  const same = last && !last.whole && !whole && (held ? last.held === held : !last.held && last.was.has(c) && now - last.t < 900);
  const s = same ? last : { was: new Map(), held, whole, t: now };
  if (!same) { steps.push(s); if (steps.length > 200) steps.shift(); }
  if (!s.was.has(c)) s.was.set(c, old);
  s.t = now;
}
function grip(e) {                                             /* a finger or the mouse took hold of something that drags */
  if (e.button) return;
  held = ++grips;
  const off = () => { held = 0; removeEventListener('pointerup', off); removeEventListener('pointercancel', off); };
  addEventListener('pointerup', off); addEventListener('pointercancel', off);
}
function undo() {
  const s = steps.pop();
  if (!s) return;
  for (const [c, v] of s.was) change(c, v);
  say(`Undone: ${[...s.was.keys()].map(nice).join(', ')}.`);
  marks();
}
function forget() { steps = []; marks(); }

/* ---- the sound as it was loaded or saved, to go back to ---- it is what the FM-1 has whenever it says the sound isn't
 * edited, or plays it to compare. Settings and the rhythm aren't in a sound: theirs are as they were on connecting */
let saved = null, first = SNAP.values.slice();
const before = c => (c.scope ? first[c.i] : saved?.[c.i]);
const isChanged = c => live && !st?.comparing && (before(c) === undefined ? !!st?.edited : before(c) !== values[c.i]);
async function toSaved(...cs) {
  if (cs.some(c => before(c) === undefined) && !await learn()) return;
  /* (a double click has just moved a slider twice: those aren't steps of their own) */
  const now = performance.now(), from = new Map(cs.map(c => [c, values[c.i]]));
  while (steps.length) {
    const s = steps[steps.length - 1];
    if (s.whole || now - s.t > 700 || [...s.was.keys()].some(c => !from.has(c))) break;
    for (const [c, v] of s.was) from.set(c, v);
    steps.pop();
  }
  for (const c of cs) if (from.get(c) !== before(c)) remember(c, from.get(c), cs.length === 1);
  if (steps.length && cs.length > 1) steps[steps.length - 1].whole = true;
  for (const c of cs) change(c, before(c));
  marks();
}
/* connected in the middle of an edit: the saved values are heard for a moment, and read */
async function learn() {
  if (!live) return false;
  say('Reading the saved sound from the FM-1…');
  if (!await compare(true)) return false;
  const ok = !!saved;
  await compare(false);
  if (ok) say('The saved sound is known now.');
  return ok;
}

/* ---- sending: one message under way at a time, each control's newest value in the next ---- */
function put(c, v, whole) {
  v = Math.min(c.hi, Math.max(c.lo, v));
  if (!live || v === values[c.i]) return;
  remember(c, values[c.i], whole);
  change(c, v);
  marks();
}
function change(c, v) { values[c.i] = v; paint(c); if (live) { waiting.set(c, v); pump(); } }
async function pump() {
  if (busy || !live) return;
  busy = true;
  try {
    while (waiting.size) {
      const list = [...waiting.entries()];
      waiting.clear();
      const got = await fm.set(list);
      list.forEach(([c, v], n) => {
        if (got[n] !== v && c.scope === 0) {
          say(`${nice(c)} stays where it is: this lesson step leaves another knob free.`); ui.status.lesson = true;
          steps = steps.filter(s => { if (s.was.get(c) === got[n]) s.was.delete(c); return s.was.size; });
        }
        if (!waiting.has(c)) { values[c.i] = got[n]; if (!held || got[n] !== v) paint(c); }
      });
      await teach();
      marks();
    }
  } catch (e) { lost(e); }
  busy = false;
}
const idle = async () => { for (let n = 0; (busy || waiting.size) && live && n < 100; n++) await wait(20); };

/* ---- compare: the FM-1's own, SEL + FX, pressed for you. It keeps your edit while it plays the saved sound ---- */
let switching = false;
async function compare(on) {
  if (!live || switching) return false;
  switching = true; marks();
  let ok = false;
  try {
    await idle();
    st = await fm.state();
    if (st.comparing === on) ok = true;
    else {
      try {
        await fm.button('SEL', 1); await wait(60);
        await fm.button('FX', 1); await wait(80);
      } finally { await fm.button('FX', 0); await wait(40); await fm.button('SEL', 0); }
      for (let n = 0; n < 15 && !ok; n++) { await wait(40); st = await fm.state(); ok = st.comparing === on; }
    }
    if (ok) await take();
    else say('The FM-1 can’t compare now. Leave its save page or its menu first.', true);
  } catch (e) { lost(e); }
  switching = false;
  shown(); follow();
  return ok;
}

/* ---- showing ---- */
function paint(c) {
  for (const e of cells) if (e.c === c) e.show(values[c.i]);
  if (c.key === 'algorithm') cells.filter(e => /\.level$/.test(e.c.key)).forEach(e => e.show(values[e.c.i]));
  if (c.key === 'algorithm' || (c.key === 'rhythm.generator' && chosen === 'rhythm') || c.key === `${chosen}.pitch_mode`) edit();
  if (/pitch_mode$/.test(c.key)) inUse();
  map(); explain();
}
/* what depends on more than one control: the reset buttons, Undo, Compare */
function marks() {
  for (const e of cells) if (e.back) {
    const on = isChanged(e.c), b = before(e.c);
    if (!on && document.activeElement === e.back) e.focus?.focus();
    e.back.hidden = !on;
    if (on) e.back.setAttribute('aria-label', b === undefined ? `Reset ${nice(e.c)} to the saved sound` : `Reset ${nice(e.c)} to ${reads(e.c, b)}`);
  }
  ui.undo.disabled = !live || !steps.length || !!st?.comparing || switching;
  ui.compare.disabled = !live || switching || !(st?.edited || st?.comparing);
}
const drop = where => { cells = cells.filter(e => e.where !== where); };

/* ---- a control: a slider with its value in words, buttons for up to five choices, a menu for more ---- */
let ids = 0;
function control(c, where) {
  const id = `fmc-${++ids}`, name = nice(c), back = $('button', { type: 'button', className: 'fmc-back', title: 'Back to the saved value' }, '↺');
  back.onclick = () => toSaved(c);
  const ex = $('p', { className: 'fmc-ex', id: `${id}-x` }), tag = $('span', { className: 'fmc-at', title: wayTo(c.key) }, knobOf(c.key));
  const cell = { c, where, back, ex };
  let row;
  if (c.choices && c.choices.length <= 5) {
    const radios = c.choices.map((t, n) => $('input', { type: 'radio', name: id, value: c.lo + n, id: `${id}-${n}` }));
    radios.forEach(r => { r.onchange = () => put(c, +r.value, true); });
    row = $('div', { className: 'fmc-c pick', role: 'radiogroup', 'aria-labelledby': `${id}-l`, 'aria-describedby': ex.id },
      $('span', { className: 'fmc-l', id: `${id}-l` }, name), tag, back,
      $('div', { className: 'fmc-opts' }, ...radios.map((r, n) => $('span', {}, r, $('label', { htmlFor: r.id }, c.choices[n])))), ex);
    cell.show = v => radios.forEach(r => { r.checked = +r.value === v; r.tabIndex = 0; });
    cell.focus = { focus: () => (radios.find(r => r.checked) ?? radios[0]).focus() };
  } else if (c.choices) {
    const s = $('select', { id, 'aria-describedby': ex.id }, ...c.choices.map((t, n) => $('option', { value: c.lo + n }, t)));
    s.onchange = () => put(c, +s.value, true);
    row = $('div', { className: 'fmc-c' }, $('label', { className: 'fmc-l', htmlFor: id }, name), tag, back, s, ex);
    cell.show = v => { s.value = v; };
    cell.focus = s;
  } else {
    const r = $('input', { type: 'range', id, min: c.lo, max: c.hi, step: 1, 'aria-describedby': ex.id }), o = $('output', { htmlFor: id });
    r.onpointerdown = grip;
    r.oninput = () => put(c, +r.value);
    r.ondblclick = () => toSaved(c);
    row = $('div', { className: 'fmc-c' }, $('label', { className: 'fmc-l', htmlFor: id }, name), tag, back, o, r, ex);
    cell.show = v => { r.value = v; o.textContent = reads(c, v); r.setAttribute('aria-valuetext', o.textContent); r.style.setProperty('--at', `${(v - c.lo) / (c.hi - c.lo) * 100}%`); };
    cell.focus = r;
  }
  row.dataset.key = c.key;
  cells.push(cell);
  return row;
}

/* ---- the envelope: one shape for four values. Drag its three points, or use the four values under it by keyboard ----
 * Each stretch is as long as its knob is far round, not as its milliseconds: 1 ms and 6 s would never share a picture */
function envelope(op, where) {
  const cs = ['attack', 'decay', 'sustain', 'release'].map(k => byKey.get(`op${op}.${k}`));
  if (cs.some(c => !c)) return $('div');
  const [A, D, Su, R] = cs, H = 104, L = 16, TOP = 18, FLOOR = 88;
  let W = 600, GAP, HOLD, LEN;                                  /* (one unit is one pixel, so a point is 44 of them on any screen) */
  const fit = w => { W = w; GAP = Math.min(34, W * .07); HOLD = W * .1; LEN = (W - L - 16 - GAP * 2 - HOLD) / 3; svg.setAttribute('viewBox', `0 0 ${W} ${H}`); };
  const len = c => (values[c.i] - c.lo) / (c.hi - c.lo) * LEN;
  const shape = S('path', { class: 'env-shape' }), line = S('path', { class: 'env-line' });
  const points = ['A', 'D', 'R'].map(t => S('g', { class: 'env-point' }, S('circle', { r: 22, class: 'env-hit' }), S('circle', { r: 9, class: 'env-dot' }), S('text', { y: 4, 'text-anchor': 'middle' }, t)));
  const svg = S('svg', { class: 'fmc-env', 'aria-hidden': 'true' }, S('line', { x1: L, x2: '100%', y1: FLOOR, y2: FLOOR, class: 'env-floor' }), shape, line, ...points);
  let spots = [];
  const draw = () => {
    const xa = L + len(A), xd = xa + GAP + len(D), ys = FLOOR - (values[Su.i] - Su.lo) / (Su.hi - Su.lo) * (FLOOR - TOP), xh = xd + HOLD, xr = xh + GAP + len(R);
    const p = `M${L} ${FLOOR} L${xa} ${TOP} C${xa + (xd - xa) * .25} ${ys - (ys - TOP) * .25} ${xa + (xd - xa) * .5} ${ys} ${xd} ${ys} L${xh} ${ys} C${xh + (xr - xh) * .25} ${FLOOR - (FLOOR - ys) * .25} ${xh + (xr - xh) * .5} ${FLOOR} ${xr} ${FLOOR}`;
    line.setAttribute('d', p); shape.setAttribute('d', `${p} Z`);
    spots = [[xa, TOP], [xd, ys], [xr, FLOOR]];
    points.forEach((g, n) => g.setAttribute('transform', `translate(${spots[n][0]} ${spots[n][1]})`));
  };
  const place = e => { const r = svg.getBoundingClientRect(); return [(e.clientX - r.left) * W / r.width, (e.clientY - r.top) * H / r.height]; };
  /* (short stretches put the points on top of each other: a touch takes the nearest) */
  const nearest = e => { const [x, y] = place(e), far = spots.map(([a, b]) => Math.hypot(a - x, b - y)); return far.indexOf(Math.min(...far)); };
  points.forEach(g => {
    g.onpointerdown = e => {
      if (!live || e.button || st?.comparing) return;
      e.preventDefault(); grip(e); g.setPointerCapture(e.pointerId);
      const n = nearest(e), [x0, y0] = place(e), from = cs.map(c => values[c.i]);
      const moved = (c, d, span) => put(c, Math.round(from[cs.indexOf(c)] + d / span * (c.hi - c.lo)));
      g.onpointermove = m => {
        const [x, y] = place(m);
        moved([A, D, R][n], x - x0, LEN);
        if (n === 1) moved(Su, y0 - y, FLOOR - TOP);
      };
      g.onpointerup = g.onpointercancel = () => { g.onpointermove = null; };
    };
    g.ondblclick = e => toSaved(...[[A], [D, Su], [R]][nearest(e)]);
  });
  /* one line of words for the four: the one moved or chosen last */
  const ex = $('p', { className: 'fmc-ex', id: 'fmc-envx' }), line_ = { c: cs.find(c => c === envelope.last) ?? D, where, ex }, was = new Map(cs.map(c => [c, values[c.i]]));
  const about = c => { if (line_.c !== c) { line_.c = envelope.last = c; explain(); } };
  cells.push(Object.assign(line_, { show: () => {} }));
  const fields = cs.map(c => {
    const o = $('b', {}), name = nice(c), back = $('button', { type: 'button', className: 'fmc-back', title: 'Back to the saved value' }, '↺');
    const f = $('div', { className: 'fmc-val', role: 'slider', tabIndex: 0, 'aria-label': `${name}, operator ${op}`, 'aria-valuemin': c.lo, 'aria-valuemax': c.hi, title: wayTo(c.key), 'aria-describedby': 'fmc-envx' }, $('span', {}, name, ' ', $('i', { className: 'fmc-at' }, knobOf(c.key))), o);
    f.addEventListener('focus', () => about(c));
    f.onkeydown = e => {
      const by = { ArrowRight: 1, ArrowUp: 1, ArrowLeft: -1, ArrowDown: -1, PageUp: 10, PageDown: -10 }[e.key], to = e.key === 'Home' ? c.lo : e.key === 'End' ? c.hi : by ? values[c.i] + by : null;
      if (to === null || st?.comparing) return;
      e.preventDefault(); put(c, to);
    };
    f.ondblclick = () => toSaved(c);
    back.onclick = () => toSaved(c);
    cells.push({ c, where, back, focus: f, show: v => { if (values[c.i] !== was.get(c)) { was.set(c, values[c.i]); about(c); } o.textContent = reads(c, v); f.setAttribute('aria-valuenow', v); f.setAttribute('aria-valuetext', o.textContent); draw(); } });
    const w = $('div', { className: 'fmc-valw' }, f, back);
    w.dataset.key = c.key;
    return w;
  });
  fit(W); envelope.size?.disconnect();
  envelope.size = new ResizeObserver(([e]) => { if (e.contentRect.width) { fit(e.contentRect.width); draw(); } });
  envelope.size.observe(svg);
  return $('div', { className: 'fmc-envw' }, svg, $('div', { className: 'fmc-vals' }, ...fields), ex);
}

/* ---- the map ---- */
function box(id) {
  const p = PARTS.find(x => x.id === id), name = $('span', { className: 'n' }, p.name), what = $('span', { className: 'w' }), more = $('span', { className: 'm' }), key = $('span', { className: 'k', title: 'This part’s button on the FM-1' }, buttonsOf(p.keys().concat(/^op/.test(id) ? [`${id}.attack`] : [])));
  const b = $('button', { type: 'button', className: 'fmc-box', onclick: () => choose(id) }, name, what, more, key, $('span', { className: 'ed', 'aria-hidden': 'true' }, 'Editing'));
  boxes.set(id, { b, what, more });
  return b;
}
function buildMap() {
  boxes.clear();
  ui.wires = S('svg', { class: 'fmc-wires', 'aria-hidden': 'true' });
  ui.ops = $('div', { className: 'fmc-lane ops' }, ...[1, 2, 3].map(n => box(`op${n}`)));
  ui.map.replaceChildren(ui.wires,
    $('div', { className: 'fmc-lane' }, ...(has('rhythm.generator') ? [box('rhythm')] : []), box('voices'), box('lfo')),
    ui.ops, $('div', { className: 'fmc-lane' }, box('echo'), box('reverb'), $('p', { className: 'fmc-out' }, 'What you hear')));
}
function map() {
  if (view !== 'one' || !boxes.size) return;
  const t = (id, what, more) => { const e = boxes.get(id); if (e) { e.what.textContent = what; e.more.textContent = more; } };
  const r = k => (has(k) ? reads(byKey.get(k)) : '');
  t('rhythm', r('rhythm.generator'), st?.playing ? `Playing, ${r('rhythm.tempo')}` : r('rhythm.tempo'));
  t('voices', at('voice.mono') ? 'One note' : 'Chords', at('voice.glide') ? `Glide ${r('voice.glide')}` : 'No glide');
  t('lfo', at('lfo.depth') ? `Moves ${{ PITCH: 'pitch', INDEX: 'the index', LEVEL: 'loudness' }[r('lfo.target')] ?? r('lfo.target')}` : 'Off', at('lfo.depth') ? r('lfo.rate') : 'Depth 0%');
  t('echo', at('delay.mix') ? `Echo ${r('delay.mix')}` : 'No echo', at('chorus') ? `Chorus ${r('chorus')}` : 'No chorus');
  t('reverb', at('reverb.mix') ? r('reverb.mix') : 'None', at('reverb.mix') ? `Room ${r('reverb.size')}` : '');
  const [order] = wires(), focus = document.activeElement;
  for (const n of [1, 2, 3]) {
    const e = boxes.get(`op${n}`), pitch = r(at(`op${n}.pitch_mode`) === 1 ? `op${n}.fixed_hz` : `op${n}.ratio`);
    t(`op${n}`, role(n), pitch);
    e.b.classList.toggle('heard', role(n) === 'Heard');
  }
  if ([...ui.ops.children].some((e, n) => e !== boxes.get(`op${order[n]}`).b)) {
    ui.ops.append(...order.map(n => boxes.get(`op${n}`).b));
    if (ui.ops.contains(focus)) focus.focus();
  }
  for (const [id, e] of boxes) e.b.setAttribute('aria-pressed', id === chosen);
  cancelAnimationFrame(map.f); map.f = requestAnimationFrame(wire);
}
function wire() {                                               /* the lines, from where the boxes are */
  const o = ui.map.getBoundingClientRect(), [, to] = wires(), out = [];
  if (!o.width) return;
  const R = id => { const r = boxes.get(id)?.b.getBoundingClientRect(); return r && { l: r.left - o.left, r: r.right - o.left, t: r.top - o.top, b: r.bottom - o.top, x: (r.left + r.right) / 2 - o.left, y: (r.top + r.bottom) / 2 - o.top }; };
  const go = (d, cls = '') => out.push(S('path', { d, class: cls, 'marker-end': 'url(#fmc-tip)' }));
  const beside = (a, b, cls) => go(a.x < b.x ? `M${a.r} ${a.y} H${b.l - 3}` : `M${a.l} ${a.y} H${b.r + 3}`, cls);
  const ry = R('rhythm'), vo = R('voices'), lfo = R('lfo'), ec = R('echo'), rv = R('reverb');
  if (ry) beside(ry, vo, st?.playing ? '' : 'idle');
  for (const [m, cs] of Object.entries(to)) for (const c of cs) beside(R(`op${m}`), R(`op${c}`), 'bend');
  const heard = [1, 2, 3].filter(n => role(n) === 'Heard').map(n => R(`op${n}`)), rail = (heard[0].b + ec.t) / 2;
  out.push(S('path', { d: heard.map(h => `M${h.x} ${h.b} V${rail} H${ec.x}`).join(' ') }));
  go(`M${ec.x} ${rail} V${ec.t - 3}`);
  beside(ec, rv); go(`M${rv.r} ${rv.y} h${Math.max(8, (ec.x < rv.x ? rv.l - ec.r : 14) - 4)}`);
  /* the keys' line to every operator, and under it the LFO's to what it moves (clear of the word on the chosen box) */
  const spot = (n, f) => { const p = R(`op${n}`); return [p.x + (p.r - p.l) * f, p.t]; }, top = heard[0].t, lane = f => vo.b + (top - vo.b) * f;
  for (const n of [1, 2, 3]) { const [x, y] = spot(n, .34); go(`M${vo.x} ${vo.b} V${lane(.32)} H${x} V${y - 3}`, 'keys'); }
  if (at('lfo.depth')) {
    const aim = at('lfo.target') === 0 ? [1, 2, 3] : [1, 2, 3].filter(n => (role(n) === 'Heard') === (at('lfo.target') === 2));
    for (const n of aim) { const [x, y] = spot(n, .44); go(`M${lfo.x} ${lfo.b} V${lane(.62)} H${x} V${y - 3}`, 'lfo'); }
  }
  if (at('feedback')) { const p = R('op3'), x = p.x - (p.r - p.l) * .44, w = 14; go(`M${x + w} ${p.t} v-9 h${-w} v6`, 'bend'); }
  ui.wires.replaceChildren(S('defs', {}, S('marker', { id: 'fmc-tip', viewBox: '0 0 8 8', refX: 6, refY: 4, markerUnits: 'userSpaceOnUse', markerWidth: 11, markerHeight: 11, orient: 'auto-start-reverse' }, S('path', { d: 'M0 0 L8 4 L0 8 Z', class: 'tip' }))), ...out);
}
function choose(id) {
  chosen = id;
  edit(); map(); gear();
}
const gear = () => ui.gear.setAttribute('aria-pressed', view === 'one' && chosen === 'settings');

/* ---- the editor: the chosen part alone ---- */
function edit() {
  if (view !== 'one') return;
  const p = PARTS.find(x => x.id === chosen), op = /^op(\d)$/.exec(chosen)?.[1], keep = ui.editor.contains(document.activeElement) ? document.activeElement.closest('[data-key]')?.dataset.key : null;
  drop('editor');
  const about = op ? (role(+op) === 'Heard' ? 'You hear this one. Its envelope is the loudness.' : `Not heard by itself: it ${role(+op).toLowerCase()}. Its level adds harmonics.`) : ABOUT[chosen];
  ui.title.textContent = p.name;
  ui.sub.textContent = about;
  ui.way.textContent = op ? `On the FM-1: EDIT and ENV, and PRESETS picks the operator` : `On the FM-1: ${chosen === 'settings' ? 'GLO, and SELECT picks the line' : buttonsOf(p.keys())}`;
  ui.fields.className = `fmc-fields${op ? ' op' : ''}`;
  ui.fields.replaceChildren(...(op ? [envelope(op, 'editor')] : []), ...p.keys().filter(has).map(k => control(byKey.get(k), 'editor')));
  cells.filter(e => e.where === 'editor').forEach(e => e.show(values[e.c.i]));
  lock(); marks(); explain();
  if (keep) {                                                   /* (changing RATIO to FIXED redraws it: stay on that control) */
    const row = ui.fields.querySelector(`[data-key="${keep}"]`);
    (row?.querySelector('input:checked, input[type=range], select, [role=slider]'))?.focus();
  }
}

/* ---- the other layout ---- */
function buildAll() {
  drop('all');
  const placed = new Set();
  const cards = GROUPS.map(([title, re, op, gen]) => {
    const cs = spec.filter(c => re.test(c.key)).sort((a, b) => MAIN.indexOf(a.key) - MAIN.indexOf(b.key)), h = $('h2', {}, title);
    cs.forEach(c => placed.add(c));
    if (!cs.length) return null;
    const card = $('section', { className: 'fmc-sec' }, h, $('div', { className: 'fmc-grid' }, ...cs.map(c => control(c, 'all'))));
    const by = buttonsOf(cs.map(c => c.key)); if (by) h.append(' ', $('span', { className: 'fmc-by' }, by));
    if (op) card.dataset.op = op;
    if (gen !== undefined) card.dataset.gen = gen;
    if (op || gen !== undefined) h.append(' ', $('span', { className: 'fmc-role' }));
    return card;
  }).filter(Boolean);
  const rest = spec.filter(c => !placed.has(c));                /* (a newer firmware's: never lost) */
  if (rest.length) cards.push($('section', { className: 'fmc-sec' }, $('h2', {}, 'Other'), $('div', { className: 'fmc-grid' }, ...rest.map(c => control(c, 'all')))));
  ui.all.replaceChildren(...cards);
  cells.filter(e => e.where === 'all').forEach(e => e.show(values[e.c.i]));
  inUse(); lock(); marks(); explain();
}
function inUse() {
  if (view !== 'all') return;
  for (const card of ui.all.children) {
    const { op, gen } = card.dataset, tag = card.querySelector('.fmc-role');
    if (op) {
      tag.textContent = role(+op); tag.classList.toggle('heard', role(+op) === 'Heard');
      const fixed = at(`op${op}.pitch_mode`) === 1;
      for (const [k, off] of [['ratio', fixed], ['fixed_hz', !fixed]]) { const r = card.querySelector(`[data-key="op${op}.${k}"]`); if (r) r.hidden = off; }
    }
    if (gen) tag.textContent = +gen === at('rhythm.generator') ? 'in use' : 'not in use now';
  }
}

/* ---- the page ---- */
function shell() {
  const plain = (text, onclick, props = {}) => $('button', { type: 'button', className: 'plain', onclick, ...props }, text);
  ui.status = $('p', { id: 'fmc-status', role: 'status', 'aria-live': 'polite' });
  ui.where = $('p', { className: 'fmc-where' });
  ui.connect = $('button', { type: 'button', className: 'fmc-connect', onclick: connect }, T.connect);
  ui.slot = $('select', { id: 'fmc-slot', 'aria-label': 'Sound' });
  ui.slot.onchange = () => load(+ui.slot.value);
  ui.play = plain('Play', async () => { await act(() => fm.button('PLAY', 1)); setTimeout(() => act(() => fm.button('PLAY', 0)), 80); });
  ui.undo = plain('Undo', undo);
  ui.compare = plain('Compare', () => compare(!st?.comparing), { 'aria-pressed': 'false', title: 'Hear the saved sound, then yours again' });
  ui.saveOpen = plain('Save', () => { place(); ui.dialog.showModal(); });
  ui.panic = plain('Notes off', () => act(() => fm.panic(), 'All notes off.'), { 'aria-label': 'All notes off' });
  ui.gear = plain('⚙', () => { if (view === 'all') { [...ui.all.children].find(e => /^Settings/.test(e.textContent))?.scrollIntoView(); } else choose('settings'); }, { 'aria-label': 'Settings', title: 'Settings', 'aria-pressed': 'false' });
  ui.gear.classList.add('gear');
  ui.views = ['One screen', 'All controls'].map((t, n) => plain(t, () => look(n ? 'all' : 'one', true), { 'aria-pressed': 'false' }));
  /* saving: where to, under which name, and what it would replace */
  ui.saveTo = $('select', { id: 'fmc-to' });
  ui.saveName = $('input', { type: 'text', id: 'fmc-name', maxLength: 11, autocapitalize: 'characters', autocomplete: 'off' });
  ui.over = $('p', { className: 'fmc-over' });
  ui.saveTo.onchange = place;
  ui.dialog = $('dialog', { className: 'fmc-dialog', 'aria-labelledby': 'fmc-dt' }, $('form', { method: 'dialog', onsubmit: save },
    $('h2', { id: 'fmc-dt' }, 'Save this sound'), $('label', { htmlFor: 'fmc-to' }, 'Place'), ui.saveTo, $('label', { htmlFor: 'fmc-name' }, 'Name'), ui.saveName, ui.over,
    $('div', { className: 'fmc-row' }, $('button', { type: 'submit' }, 'Save'), plain('Cancel', () => ui.dialog.close()))));
  ui.main = $('section', { className: 'fmc-main', 'aria-label': 'Main controls' });
  ui.map = $('section', { className: 'fmc-map', role: 'group', 'aria-label': 'Map of the sound: choose a part to edit it' });
  ui.title = $('h2', { id: 'fmc-title' }); ui.sub = $('p', { className: 'fmc-sub' }); ui.way = $('p', { className: 'fmc-way' });
  ui.about = $('b', {});
  ui.words = $('span', {}, T.start);
  ui.says = $('p', { className: 'fmc-says' }, ui.about, ui.words);
  ui.fields = $('div', { className: 'fmc-fields' });
  ui.editor = $('section', { className: 'fmc-editor', 'aria-labelledby': 'fmc-title' }, $('div', { className: 'fmc-head' }, ui.title, ui.sub, ui.way), ui.fields);
  ui.left = $('div', { className: 'fmc-left' }, ui.says, ui.map);
  ui.all = $('div', { className: 'fmc-all' });
  ui.one = $('div', { className: 'fmc-one' }, ui.main, $('div', { className: 'fmc-work' }, ui.left, ui.editor));
  ui.bar = $('div', { className: 'fmc-bar' },
    $('div', { className: 'fmc-link' }, ui.connect, $('div', {}, ui.status, ui.where)), ui.slot,
    $('div', { className: 'fmc-row' }, ui.play, ui.undo, ui.compare, ui.saveOpen, ui.panic),
    $('div', { className: 'fmc-row look', role: 'group', 'aria-label': 'Layout' }, ...ui.views), ui.gear);
  root.append($('h1', { className: 'fmc-h' }, 'Controls'), ui.bar, ui.one, ui.all, ui.dialog);
  new ResizeObserver(() => { cancelAnimationFrame(map.f); map.f = requestAnimationFrame(wire); }).observe(ui.map);
}
/* which layout: this page's address says it (#controls/all), else the one used last */
const KEPT = 'fm101-controls-layout';
const kept = () => { try { return localStorage.getItem(KEPT) === 'all' ? 'all' : 'one'; } catch (_) { return 'one'; /* (a private window) */ } };
function look(v, asked) {
  view = v; gear();
  if (asked) { try { localStorage.setItem(KEPT, v); } catch (_) { /* (a private window) */ } history.replaceState(null, '', v === 'all' ? '#controls/all' : '#controls'); }
  root.classList.toggle('all', v === 'all');
  if (EMU) document.body.classList.toggle('every', v === 'all');
  ui.one.hidden = v === 'all'; ui.all.hidden = v !== 'all';
  ui.views.forEach((b, n) => b.setAttribute('aria-pressed', (n === 1) === (v === 'all')));
  if (v === 'all') { drop('editor'); ui.bar.after(ui.says); buildAll(); } else { drop('all'); ui.all.replaceChildren(); ui.left.prepend(ui.says); edit(); map(); }
}
function slots() {
  ui.slot.replaceChildren(...names.map((n, i) => $('option', { value: i }, n)));
  ui.saveTo.replaceChildren(...names.slice(SNAP.factory).map((n, i) => $('option', { value: i }, n)));
}
function build() {
  byKey = new Map(spec.map(c => [c.key, c]));
  cells = [];
  ui.main.replaceChildren(...MAIN.filter(has).map(k => control(byKey.get(k), 'main')));
  buildMap(); slots(); look(view);
  if (!live) ui.slot.value = SNAP.slot;
  cells.forEach(e => e.show(values[e.c.i]));
  map(); lock(); marks(); explain();
}
/* nothing to turn without an FM-1, or while it plays the saved sound. The map and the layouts can be looked through always */
function lock() {
  const off = !live, a = off || !!st?.comparing;
  root.classList.toggle('off', off);
  for (const box of [ui.main, ui.fields, ui.all]) {
    box.querySelectorAll('input, select').forEach(e => { e.disabled = a; });
    box.querySelectorAll('[role=slider]').forEach(e => { e.setAttribute('aria-disabled', a); });
    box.classList.toggle('locked', a);
  }
  for (const e of [ui.slot, ui.saveOpen, ui.play]) e.disabled = off || !!st?.hub;
  ui.panic.disabled = off;
}

async function act(f, note) {
  if (!live) return;
  try { await f(); if (note) say(note); follow(); } catch (e) { fm.lost ? lost(e) : say(e.message, true); }
}
async function load(i) {
  if ((st?.edited || st?.comparing) && !confirm('The sound has changes that aren’t saved. Load another one and lose them?')) { ui.slot.value = st.slot; return; }
  await idle();
  await act(async () => { await fm.load(i); saved = null; forget(); }, `Loaded ${names[i]}.`);
}
function place() { const slot = names[SNAP.factory + +ui.saveTo.value]; ui.over.textContent = `This replaces ${slot} ${T.where}.`; ui.saveName.placeholder = 'As it is'; }
async function save(e) {
  e.preventDefault();
  const i = +ui.saveTo.value, name = ui.saveName.value.trim();
  ui.dialog.close();
  await idle();
  await act(() => fm.save(i, name), T.kept);
  ui.status.keeping = live && ui.status.textContent === T.kept;
  if (live) try { names = await fm.names(); slots(); follow(); } catch (x) { lost(x); }
}
/* the live teacher's words, as the FM-1 has them */
async function teach() {
  if (teach.no) return;
  try { const s = await fm.says(); if (s.text !== ui.words.textContent) ui.words.textContent = s.text; ui.about.textContent = s.control ? `${s.control}  ` : ''; }
  catch (e) { if (fm.lost) throw e; teach.no = true; ui.words.textContent = ''; }          // (a build from before it could be asked)
}

/* ---- following the FM-1: what it shows, and any value turned on its panel ---- */
async function take() {                                         /* every value as it is there now */
  const now = (await fm.read()).slice();
  if (waiting.size || busy || held) return;
  const old = values;
  values = now;
  spec.forEach(c => { if (old[c.i] !== now[c.i]) paint(c); });
  /* the saved sound: when it says so before and after the values were read, no knob moved in between */
  if ((st.comparing || !st.edited) && (!saved || spec.some(c => !c.scope && saved[c.i] !== now[c.i]))) {
    const was = st;
    st = await fm.state();
    if (st.comparing === was.comparing && st.slot === was.slot && (st.comparing || !st.edited)) saved = now;
  }
}
let place_ = '', locked = '';
function shown() {                                              /* the state, on the page */
  if (!st) return;
  if (document.activeElement !== ui.slot) ui.slot.value = st.slot;
  ui.play.textContent = st.playing ? 'Stop' : 'Play';
  ui.compare.textContent = st.comparing ? 'Back to edit' : 'Compare';
  ui.compare.setAttribute('aria-pressed', st.comparing);
  if (ui.status.keeping && !st.unwritten) say(T.saved);         /* (it says so once every byte is written) */
  ui.where.textContent = [st.comparing ? 'PLAYING THE SAVED SOUND' : st.edited && !st.hub ? 'EDITED' : '',
    st.hub === HUB.lesson ? `Lesson ${st.chapter + 1}, step ${st.step + 1}${st.done ? ', done' : ''}` : st.hub === HUB.menu ? 'Learning Hub' : st.hub ? 'Ear Trainer' : `${PAGES[st.page] ?? ''} page`,
    st.unwritten ? 'waiting to save' : ''].filter(Boolean).join(' · ');
  const l = `${st.comparing} ${!!st.hub}`;
  if (l !== locked) { locked = l; lock(); }
  map(); marks();
}
async function follow() {
  clearTimeout(timer);
  if (!live) return;
  if (!document.hidden && !root.hidden && !switching) {
    try {
      st = await fm.state();
      const now = [st.slot, st.hub, st.chapter, st.step].join('/');       /* another sound, or another lesson step: a new start */
      if (now !== place_) { if (place_) steps = []; if (ui.status.lesson) say(`${T.on}.`); place_ = now; saved = null; }
      if (!waiting.size && !busy && !held && !switching) { await take(); await teach(); }
      shown();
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
/* the emulator beside this: the same messages, to the firmware in the page */
class EmuLink {
  constructor() { this.onmessage = null; EMU.hear = d => this.onmessage && this.onmessage(d); }
  send(b) { EMU.send(b); }
  close() { EMU.hear = null; }
}
let trying = false, was = false;
async function connect() {
  if (trying || live) return;
  if (!EMU && !navigator.requestMIDIAccess) return say('This browser can’t reach USB MIDI. Open this page in Chrome or Edge on a computer.', true);
  trying = true; ui.connect.disabled = true; say(T.wait);
  try {
    if (EMU) await EMU.power();
    else if (!access) {
      try { access = await navigator.requestMIDIAccess({ sysex: true }); } catch (_) { throw new Error('MIDI wasn’t allowed. Allow it in the site settings, beside the address, and press Connect again.'); }
      access.addEventListener('statechange', changed);
    }
    const found = EMU ? [EMU] : await askAll(access);
    if (!found.length) throw new Error('No FM-1 found. Plug it in by USB, switch it on, and press Connect again.');
    say('Reading its controls…');
    let why = '';
    fm = null;
    for (const p of found) {
      link = EMU ? new EmuLink() : new PortLink(p);
      try { fm = await new FM(link).open(1500); break; } catch (e) {
        link.close(); fm = null;
        why = EMU ? STOPPED : /did not answer/.test(e.message) ? `This FM-1 runs ${p.firmware}, which can’t be controlled from here. Install FM 101 0.4 or later on the Install tab.` : e.message;
      }
    }
    if (!fm) throw new Error(why);
    spec = fm.controls; values = fm.values.slice(); names = await fm.names();
    words = new Map(fm.version === SNAP.version ? Object.entries(SNAP.texts) : []);
    live = true; teach.no = false; waiting.clear(); busy = false; held = 0; switching = false;
    first = values.slice(); saved = null; steps = []; place_ = locked = ''; st = await fm.state();
    build();
    was = true; ui.connect.hidden = true;
    say(`${T.on}: FM 101 ${fm.version}.`);
    follow();
  } catch (e) { say(e.message, true); }
  trying = false; ui.connect.disabled = false;
}
function lost(e) {
  if (!live) return;
  live = false; link.close(); clearTimeout(timer); waiting.clear(); steps = []; st = null; held = 0;
  if (ui.dialog.open) ui.dialog.close();
  ui.where.textContent = ''; ui.compare.textContent = 'Compare'; ui.compare.setAttribute('aria-pressed', 'false');
  ui.connect.hidden = false; lock(); marks(); map();
  say(EMU ? STOPPED : `The FM-1 is gone${e && !/did not answer/.test(e.message) ? '' : ': it stopped answering'}. Plug it back in, or press Connect.`, true);
}
function changed() {
  if (live && link.p.output.state === 'disconnected') lost(new Error('unplugged'));
  else if (!live && !trying && was && !root.hidden) setTimeout(() => { if (!live) connect(); }, 1500);
}

/* ---- the two tabs ---- */
const tabs = EMU ? [] : ['install', 'controls'].map(n => document.getElementById(`tab-${n}`));
function tab() {
  if (EMU) {                                                   /* always there, under the emulator */
    look(/^#controls\/all$/.test(location.hash) || (!/^#controls/.test(location.hash) && kept() === 'all') ? 'all' : 'one'); follow();
    if (/^#controls/.test(location.hash)) document.getElementById('controls').scrollIntoView();
    return;
  }
  const on = /^#controls\b/.test(location.hash);
  document.body.classList.toggle('fmc-on', on); root.hidden = !on;
  if (on) look(/^#controls\/all$/.test(location.hash) ? 'all' : kept());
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
say(`${T.off} This is ${names[SNAP.slot]}.`);
if (EMU) {
  /* however the emulator was turned on, the controls are live by themselves */
  let last = 0;
  EMU.alive = () => { const now = performance.now(); if (!live && !trying && now - last > 1500) { last = now; connect(); } };
}
tab();
