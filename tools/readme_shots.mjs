// SPDX-License-Identifier: MPL-2.0
// The README's pictures, taken from the released pages in site/, so they show what a visitor gets. Run it after a release:
//   node tools/readme_shots.mjs        (needs what tests/web needs, and ffmpeg)
// hero.gif is the emulator: a note held, a ratio turned, and the screen saying what each value does.
import { readFileSync, writeFileSync, mkdtempSync } from 'node:fs';
import { createRequire } from 'node:module';
import { execFileSync } from 'node:child_process';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { simLink } from './fm101-mcp/sim.mjs';
const puppeteer = createRequire(resolve('tests/web/controls_page.mjs'))('puppeteer-core');

const OUT = 'docs/img/readme', url = n => 'file://' + encodeURI(resolve(`site/FM 101 ${n}.html`)), sleep = ms => new Promise(r => setTimeout(r, ms));
const tmp = mkdtempSync(join(tmpdir(), 'fm101-readme-'));
const b = await puppeteer.launch({ executablePath: process.env.CHROME || '/usr/bin/google-chrome', args: ['--no-sandbox'] });
const page = async (w, h, scale = 2) => { const p = await b.newPage(); await p.setViewport({ width: w, height: h, deviceScaleFactor: scale }); await p.emulateMediaFeatures([{ name: 'prefers-color-scheme', value: 'dark' }]); return p; };

/* ---- the emulator, playing ---- */
let p = await page(1120, 622, 2);
await p.goto(url('Emulator')); await sleep(500);
await p.click('.powered-off'); await p.waitForFunction(() => /^On: FM 101/.test(document.getElementById('fmc-status').textContent), { timeout: 20000 }); await sleep(3500);
const btn = async l => { await (await p.$(`.btn[aria-label^="${l}"]`)).click(); await sleep(120); };
const turn = async (l, d) => { const r = await (await p.$(`.knob[aria-label^="${l}"]`)).boundingBox(); await p.mouse.move(r.x + r.width / 2, r.y + r.height / 2); await p.mouse.wheel({ deltaY: d > 0 ? -100 : 100 }); await sleep(140); };
/* the FM-1's screen and the knobs beside it */
const near = async () => { const r = await (await p.$('#dev')).boundingBox(); return { x: r.x + r.width * .345, y: r.y + r.height * .035, width: r.width * .643, height: r.height * .49 }; };
const frames = [];
const frame = async ms => { const f = join(tmp, `f${String(frames.length).padStart(3, '0')}.png`); await p.screenshot({ path: f, clip: await near() }); frames.push([f, ms]); };
const words = () => p.$eval('.fmc-says', e => e.textContent);
const note = async () => { await p.keyboard.up('KeyA'); await sleep(60); await p.keyboard.down('KeyA'); await sleep(260); };
await p.evaluate(() => { document.activeElement.blur(); scrollTo(0, 0); });
for (let i = 0; i < 5; i++) { await turn('SELECT', 1); await sleep(250); }                       // F07 TUBE BELL
await sleep(1500); await p.keyboard.press('KeyG'); await p.keyboard.down('KeyA'); await p.keyboard.down('KeyD'); await sleep(300);
await p.screenshot({ path: `${OUT}/emulator.png` });
await p.keyboard.up('KeyA'); await p.keyboard.up('KeyD');
await note(); await frame(1600);
await btn('EDIT'); await turn('PRESETS', 1); await p.evaluate(() => document.activeElement.blur()); await sleep(400); await note(); await frame(2000);
/* down from x3.50, stopping where the words change most */
for (const stop of ['x3.00', 'x2.76', 'x2.00']) {
  for (let i = 0; i < 12 && !(await words()).startsWith(`RATIO ${stop}`); i++) { await turn('KNOB 1', -1); await sleep(550); console.log('  ', (await words()).slice(0, 12)); if (!(await words()).startsWith(`RATIO ${stop}`)) await frame(220); }
  await note(); await frame(2600); console.log(stop, await words());
}
for (let i = 0; i < 5; i++) { await turn('KNOB 3', 1); if (i % 2) await frame(160); }
await note(); await frame(2600); console.log(await words());
await p.keyboard.up('KeyA');
writeFileSync(join(tmp, 'list'), frames.map(([f, ms]) => `file '${f}'\nduration ${ms / 1000}\n`).join('') + `file '${frames.at(-1)[0]}'\n`);
execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'concat', '-safe', '0', '-i', join(tmp, 'list'), '-vf', 'scale=920:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=200:stats_mode=full[p];[b][p]paletteuse=dither=none:diff_mode=rectangle', '-fps_mode', 'vfr', '-loop', '0', `${OUT}/hero.gif`]);
await p.close();

/* ---- the controls, live: the installer's page with the firmware where the FM-1 would be ---- */
const wasm = join(tmp, 'app.wasm'); writeFileSync(wasm, Buffer.from(/WASM_B64 = "([^"]+)"/.exec(readFileSync('site/FM 101 Emulator.html', 'utf8'))[1], 'base64'));
const link = simLink(wasm, { live: true });
p = await page(1440, 800, 1.25);
await p.exposeFunction('__toFM1', d => link.send(d));
link.onmessage = f => p.evaluate(d => window.__fromFM1(d), Array.from(f)).catch(() => {});
await p.evaluateOnNewDocument(() => {
  const ears = new Set(), hear = d => ears.forEach(f => f({ data: new Uint8Array(d) })); window.__fromFM1 = hear;
  const io = { name: 'FM 101', state: 'connected', open: async () => {} };
  const input = { ...io, id: 'in', addEventListener: (t, f) => ears.add(f), removeEventListener: (t, f) => ears.delete(f) };
  const output = { ...io, id: 'out', send: d => { d = Array.from(d); if (d[1] === 0x7D && d[2] === 0x53) { if (d[4] === 1) setTimeout(() => hear([0xF0, 0x7D, 0x53, 0x52, 1, 1, ...[...'FM 101'].map(c => c.charCodeAt(0)), 0, 0xF7]), 5); } else window.__toFM1(d); } };
  navigator.requestMIDIAccess = async () => ({ inputs: new Map([['in', input]]), outputs: new Map([['out', output]]), addEventListener() {}, sysexEnabled: true });
});
await p.goto(url('Installer') + '#controls'); await sleep(500);
await p.click('.fmc-connect'); await p.waitForFunction(() => /^Connected/.test(document.getElementById('fmc-status').textContent), { timeout: 20000 });
await p.evaluate(() => [...document.querySelectorAll('.fmc-box')].find(e => /Operator 2/.test(e.textContent)).click());
await p.focus('[data-key="op2.ratio"] input'); await p.keyboard.press('ArrowLeft'); await p.keyboard.press('ArrowLeft'); await sleep(1500);
await p.evaluate(() => document.activeElement.blur());
await p.screenshot({ path: `${OUT}/controls.png` });
await p.close(); link.close();

/* ---- the installer and the guide, as they open ---- */
p = await page(720, 400, 2); await p.goto(url('Installer')); await sleep(600); await p.screenshot({ path: `${OUT}/installer.png` }); await p.close();
p = await page(1200, 667, 1.25);
await p.goto(url('Guide')); await sleep(500); await p.screenshot({ path: `${OUT}/guide.png` });
await b.close();
