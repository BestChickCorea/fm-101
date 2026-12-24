// SPDX-License-Identifier: MPL-2.0
// FM 101 from a computer: the messages (app/remote.inc). One copy, for everything that talks to it: the assistant
// (tools/fm101-mcp), the installer page's Controls tab (panel.js) and tools/make_controls.mjs.
//
// A link is { send(bytes), onmessage }: send takes a whole SysEx, F0 .. F7; onmessage is set here and called with each
// frame received.

export const PROTO = 1;
const HEAD = [0xF0, 0x7D, 0x46, 0x4D];
const CMD = { hello: 1, describe: 2, dump: 3, set: 4, state: 5, act: 6, names: 7, text: 8, screen: 9, says: 10 };
export const ACT = { load: 1, save: 2, note: 3, panic: 4, button: 5, turn: 6 };
export const BUTTONS = ['FX', 'SEL', 'ENV', 'LFO', 'EDIT', 'GLO', 'HOME', 'SAVE', 'ARP', 'SEQ', 'PLAY', 'REC', 'OCT-', 'OCT+'];
export const ENCODERS = ['SELECT', 'ALGORITHM', 'PRESETS', 'K1', 'K2', 'K3', 'K4'];
export const PAGES = ['Home', 'Operator', 'Envelope', 'LFO', 'Echo & chorus', 'Reverb', 'Voices', 'Settings',
  'Arpeggio', 'Chords', 'Euclid', 'Turing'];
export const HUB = { off: 0, menu: 1, trainer: 2, lesson: 3 };
/* (the screen has room for "DLY TIME"; the page for the word) */
const LONG = { 'delay.time': 'Echo time', 'delay.mix': 'Echo amount', 'reverb.size': 'Room size', 'reverb.mix': 'Reverb amount', 'lfo.target': 'What it moves', 'voice.mono': 'Chords or one note', 'rhythm.generator': 'What PLAY starts', 'chords.progression': 'Progression' };
const NAMES = { op: 'OP', lfo: 'LFO', midi: 'MIDI', hz: 'Hz' };
export const nice = c => LONG[c.key] ?? c.label.replace(/^OP \d /, '').toLowerCase().split(' ').map((w, n) => NAMES[w] ?? (n ? w : w.charAt(0).toUpperCase() + w.slice(1))).join(' ');
const two = v => [(v >> 7) & 127, v & 127], val = v => two(v + 8192), num = (d, i) => (d[i] << 7) | d[i + 1];
const str = d => String.fromCharCode(...d);
const cstrs = d => str(d).split('\0');

export class FM {
  constructor(link) {
    this.link = link;
    this.waiting = null;
    this.chain = Promise.resolve();
    this.lost = false;
    link.onmessage = d => {
      const w = this.waiting;
      if (w && d.length > 5 && HEAD.every((h, i) => d[i] === h) && (d[4] === (w.cmd | 0x40) || d[4] === 0x7F)) {
        this.waiting = null; clearTimeout(w.timer);
        d[4] === 0x7F ? w.no(new Error(`The FM-1 didn't understand message ${d[5]}.`)) : w.yes(Array.from(d.slice(5, -1)));
      }
    };
  }
  /* one at a time: each answer belongs to the message before it */
  ask(cmd, body = [], ms = 1500) {
    const go = () => new Promise((yes, no) => {
      this.waiting = { cmd, yes, no, timer: setTimeout(() => { this.waiting = null; this.lost = true; no(new Error('The FM-1 did not answer.')); }, ms) };
      try { this.link.send([...HEAD, cmd, ...body, 0xF7]); } catch (e) { clearTimeout(this.waiting.timer); this.waiting = null; this.lost = true; no(e); }
    });
    const p = this.chain.then(go);
    this.chain = p.catch(() => {});
    return p;
  }
  /* HELLO, then every control described, then their values */
  async open(ms = 700) {
    const d = await this.ask(CMD.hello, [], ms);
    this.proto = d[0];
    this.version = str(d.slice(8));
    if (this.proto !== PROTO) throw new Error(`this FM-1 runs FM 101 ${this.version}, which speaks another version of the controls: update it, or this program`);
    this.slots = num(d, 3); this.factory = num(d, 5); this.chapters = d[7];
    this.controls = [];
    for (let i = 0, n = num(d, 1); i < n; i++) {
      const q = await this.ask(CMD.describe, two(i)), s = cstrs(q.slice(8));
      this.controls.push({ i, scope: q[2], lo: num(q, 4) - 8192, hi: num(q, 6) - 8192, key: s[0], label: s[1], choices: q[3] ? s[2].split('\n') : null });
    }
    this.byKey = new Map(this.controls.map(c => [c.key, c]));
    await this.read();
    return this;
  }
  control(key) { const c = typeof key === 'string' ? this.byKey.get(key) : key; if (!c) throw new Error(`No control named ${key}.`); return c; }
  async read() { const d = await this.ask(CMD.dump); this.values = this.controls.map((c, i) => num(d, i * 2) - 8192); return this.values; }
  get(key) { return this.values[this.control(key).i]; }
  /* several at once, in order: [[key or control, value] ..] -> what each became */
  async set(list) {
    const cs = list.map(([k]) => this.control(k)), got = [];
    for (let at = 0; at < list.length; at += 60) {
      const d = await this.ask(CMD.set, list.slice(at, at + 60).flatMap(([, v], n) => [...two(cs[at + n].i), ...val(Math.round(v))]));
      cs.slice(at, at + 60).forEach((c, n) => got.push(this.values[c.i] = num(d, n * 2) - 8192));
    }
    return got;
  }
  /* how the screen writes every value of a control, lowest first */
  async texts(key) {
    const c = this.control(key), out = [];
    while (c.lo + out.length <= c.hi) {
      const d = await this.ask(CMD.text, [...two(c.i), ...val(c.lo + out.length)]), got = cstrs(d.slice(2)).slice(0, -1);
      if (!got.length) break;
      out.push(...got);
    }
    return out;
  }
  async state() {
    const d = await this.ask(CMD.state), s = cstrs(d.slice(14)), f = d[2];
    let at = 14; for (let k = 0; k < 3 && at < d.length; at++) if (!d[at]) k++;      // (after the three texts)
    return { slot: num(d, 0), edited: !!(f & 1), comparing: !!(f & 2), saving: !!(f & 4), done: !!(f & 8), phrase: !!(f & 16), cores: f & 32 ? 2 : 1,
      unwritten: !!(f & 64), page: d[3], op: d[4] + 1, hub: d[5], item: d[6], chapter: d[7], step: d[8], tries: d[9], score: d[10], voices: d[11],
      cpu: d[12], playing: !!d[at], notes: at + 2 < d.length ? num(d, at + 1) : 0, octave: d[13] - 64, name: s[0], message: [s[1] || '', s[2] || ''].filter(Boolean).join(': ') };
  }
  /* the live teacher: { control: 'RATIO x3.50' or '', text } */
  async says() { const s = cstrs(await this.ask(CMD.says)); return { control: s[0], text: s[1] }; }
  async screen() { return str(await this.ask(CMD.screen)); }
  /* every slot's name: "F01 INIT SINE" .. "U64 ..." */
  async names() {
    const out = [];
    while (out.length < this.slots) {
      const d = await this.ask(CMD.names, two(out.length)), got = cstrs(d.slice(2)).filter(Boolean);
      if (!got.length) break;
      out.push(...got);
    }
    return out;
  }
  async act(action, ...args) {
    const d = await this.ask(CMD.act, [action, ...args.map(a => a & 127)]);
    if (d[1] === 1) throw new Error('The FM-1 can\'t do that now: it is on the save page, backing up, or in the Learning Hub (HOME leaves it).');
    if (d[1] === 2) throw new Error('The FM-1 didn\'t take that.');
  }
  load(slot) { return this.act(ACT.load, ...two(slot)); }
  save(userSlot, name = '') { return this.act(ACT.save, userSlot, ...[...name.slice(0, 11)].map(ch => ch.charCodeAt(0))); }
  note(n, vel) { return this.act(ACT.note, n, vel); }
  panic() { return this.act(ACT.panic); }
  button(b, down) { return this.act(ACT.button, typeof b === 'string' ? BUTTONS.indexOf(b) : b, down ? 1 : 0); }
  turn(e, clicks) { return this.act(ACT.turn, typeof e === 'string' ? ENCODERS.indexOf(e) : e, 64 + clicks); }
}
