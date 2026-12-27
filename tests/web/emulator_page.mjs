// SPDX-License-Identifier: MPL-2.0
// The emulator's page in Chrome, and the controls under it (web/control/panel.js, as on the installer's page): one
// firmware, changed from either side. What the controls can do is controls_page.mjs's; here it is the two together.
//   node tests/web/emulator_page.mjs "site/FM 101 Emulator.html" [SHOTS_DIR]
import puppeteer from 'puppeteer-core';
import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';

const [page_, shots] = process.argv.slice(2), url = 'file://' + resolve(page_);
const SPEC = JSON.parse(readFileSync(new URL('../../web/control/controls.json', import.meta.url), 'utf8')).controls;
let fails = 0;
const check = (ok, what) => { console.log(`  ${ok ? 'ok  ' : 'FAIL'} ${what}`); if (!ok) fails++; };
const sleep = ms => new Promise(r => setTimeout(r, ms));
const b = await puppeteer.launch({ executablePath: process.env.CHROME || '/usr/bin/google-chrome', args: ['--no-sandbox'] });
const errs = [];
const open = async (before, hash = '') => {
  const p = await b.newPage(); await p.setViewport({ width: 1440, height: 800 });
  p.on('pageerror', e => errs.push(e.message)); p.on('dialog', d => d.accept());
  if (before) await p.evaluateOnNewDocument(before);
  await p.goto(url + hash); await sleep(500);
  return p;
};
let p = await open();
const text = q => p.$eval(q, e => e.textContent), row = k => `[data-key="${k}"]`;
const reads = k => p.$eval(row(k), r => (r.querySelector('output') ?? r.querySelector('input:checked + label')).textContent);
const press = async w => { const h = await p.evaluateHandle(w => [...document.querySelectorAll('#fmc button, .tools button, .btn')].find(x => x.offsetParent && (x.getAttribute('aria-label') === w || x.textContent === w)), w); await h.click(); await sleep(150); };
const live = () => p.waitForFunction(() => /^On: FM 101/.test(document.getElementById('fmc-status').textContent), { timeout: 15000 }).then(() => true, () => false);
const settle = () => sleep(1000);
const screen = () => p.$eval('#screen', c => { const d = c.getContext('2d').getImageData(0, 0, 240, 240).data; let h = 0; for (let i = 0; i < d.length; i += 4) h = (h * 31 + d[i] * 65536 + d[i + 1] * 256 + d[i + 2]) | 0; return h; });
/* a value as the firmware has it, asked beside the page of controls */
const inFM1 = async k => { await sleep(150); const i = SPEC.find(c => c.key === k).i, d = await p.evaluate(() => new Promise(r => { const E = window.fm101Emu, h = E.hear; E.hear = f => { h && h(f); if (f[4] === 0x43) { E.hear = h; r(Array.from(f)); } }; E.send([0xF0, 0x7D, 0x46, 0x4D, 3, 0xF7]); })); return (d[5 + i * 2] << 7 | d[6 + i * 2]) - 8192; };
const size = () => p.evaluate(() => [document.documentElement.scrollWidth, document.documentElement.scrollHeight, innerWidth, innerHeight]);
const shot = async n => { if (shots) await p.screenshot({ path: `${shots}/${n}.png` }); };

/* ---- the emulator full size, and every control open under it ---- */
check(await p.$eval('#dev', e => Math.round(e.getBoundingClientRect().width)) === 1000 && await p.$eval('.guide', e => !!e.offsetHeight), 'the page opens with the emulator full size');
check(await p.evaluate(() => { const f = document.getElementById('dev').getBoundingClientRect(), c = document.querySelector('.fmc-main').getBoundingClientRect(); return c.height > 0 && c.top > f.bottom; }) && !await p.$('#ctlBtn'), 'and its controls under it, open, with nothing to press first');
check(await p.$$eval('.fmc-main .fmc-ex', e => e.length === 5 && e.every(x => x.textContent.length > 12)) && await p.$$eval('.fmc-main .fmc-at', e => e.map(x => x.textContent).join()) === 'ALGORITHM,KNOB 1,KNOB 2,KNOB 3,KNOB 4', 'each says where it is on the FM-1 and what it is doing');
await p.click('.tools a');
check(await p.waitForFunction(() => { const t = document.getElementById('ctl-h').getBoundingClientRect().top; return t >= 0 && t < 200; }, { timeout: 3000 }).then(() => true, () => false), 'the link at the top goes to them');
check(await p.evaluate(() => { const b = document.querySelector('.fmc-bar').getBoundingClientRect(), e = document.querySelector('.fmc-editor').getBoundingClientRect(); return e.bottom - b.top <= innerHeight; }), 'and they fit one screen by themselves');
check(/^It is off\. This is F02/.test(await text('#fmc-status')) && await p.$$eval('.fmc-main input', e => e.every(x => x.disabled)), 'they wait until it is on, and say so');
await press('Turn on');
check(await live() && !await p.$('.powered-off'), `Turn on there starts the emulator (${await text('#fmc-status')})`);
await settle();
await p.evaluate(() => scrollTo(0, 0)); await press('Side by side'); await sleep(400);
{ const [w, h, W, H] = await size(), r = await p.$$eval('#dev, .fmc-main, .fmc-map, .fmc-editor', e => e.map(x => { const r = x.getBoundingClientRect(); return [r.left, r.top, r.right, r.bottom]; }));
  const apart = r.every((a, i) => r.every((c, j) => i >= j || a[2] <= c[0] + 1 || c[2] <= a[0] + 1 || a[3] <= c[1] + 1 || c[3] <= a[1] + 1));
  check(w <= W && h <= H && apart, `the emulator, the map, the main controls and the editor share one screen side by side (${h} px), none over another`); }

/* ---- one sound, changed from both sides ---- */
let pic = await screen();
await p.focus(`${row('brightness')} input`); for (let i = 0; i < 6; i++) await p.keyboard.press('ArrowRight'); await settle();
check(await inFM1('brightness') === 70 && await screen() !== pic && /BRIGHTNESS/.test(await text('.fmc-says b')), `a slider moves the firmware, and the emulator's screen jumps to it (${await reads('brightness')})`);
check(/^F02/.test(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent)), 'the arrow keys were the slider\'s: SELECT did not turn');
const turn = async (label, by) => { const r = await (await p.$(`.knob[aria-label^="${label}"]`)).boundingBox(); await p.mouse.move(r.x + r.width / 2, r.y + r.height / 2); for (let i = 0; i < Math.abs(by); i++) { await p.mouse.wheel({ deltaY: by > 0 ? -100 : 100 }); await sleep(30); } await settle(); };
await turn('KNOB 1', -4);
{ const v = await inFM1('brightness'); check(v < 70 && +await p.$eval(`${row('brightness')} input`, e => e.value) === v, `the emulator's KNOB 1 moves the same slider back (${await reads('brightness')})`); }
await turn('ALGORITHM', 1);
check(await reads('algorithm') === '3 Y-SUM' && await p.$$eval('.fmc-lane.ops .w', e => e.map(x => x.textContent).join()) === 'Bends 1,Heard,Bends 1', 'its ALGORITHM knob redraws the map');
await press('Undo'); await settle(); check(await inFM1('brightness') === 64 && await reads('algorithm') === '3 Y-SUM', 'Undo takes back what was done on the page, and leaves the knob\'s change');
await press('ENV'); await settle(); check(/Envelope page/.test(await text('.fmc-where')), 'its buttons work, and the page says which page it is on');
await shot('emulator-both');

/* ---- the computer keyboard serves both ---- */
await p.focus(`${row('feedback')} input`);
const lit = () => p.$$eval('.key', e => e.filter(k => k.classList.contains('down')).length);
await p.keyboard.down('KeyA'); await sleep(200); const held = await lit(); await p.keyboard.press('ArrowRight'); await settle();
check(held === 1 && await lit() === 1 && await inFM1('feedback') === 1, 'with a slider chosen the letters still play: a note is held while it moves');
await p.keyboard.up('KeyA'); await sleep(200); check(await lit() === 0, 'and ends when let go');
await press('Save'); await p.type('#fmc-name', 'ask me'); await sleep(200);
check(await lit() === 0 && /in this browser/.test(await text('.fmc-over')) && await p.$eval('#fmc-name', e => e.value) === 'ask me', 'typing a name plays nothing');
await p.click('.fmc-dialog button[type=submit]'); await sleep(2500);
check(/U01 ASK ME/.test(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent)), 'it saves');
check(await p.waitForFunction(() => /^Saved\./.test(document.getElementById('fmc-status').textContent), { timeout: 9000 }).then(() => true, () => false), 'and says when it is written');
await p.evaluate(() => document.activeElement.blur()); await p.keyboard.press('ArrowRight'); await settle();
check(/^U02/.test(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent)), 'with nothing chosen the arrow keys turn SELECT, as before, and the page follows');
await press('Play'); await settle(); check(/Playing/.test(await text('.fmc-box')) || await p.$eval('.btn[aria-label="PLAY STOP"]', e => e.classList.contains('lit')), 'Play starts its rhythm'); await press('Stop'); await settle();

/* ---- every control, a phone, and leaving ---- */
await press('All controls'); await sleep(300);
check(await p.$$eval('.fmc-all [data-key]', e => e.length) === SPEC.length, 'all controls: every one is there');
await p.evaluate(() => scrollTo(0, 900)); await sleep(200);
check(await p.$eval('#dev', e => { const r = e.getBoundingClientRect(); return r.top > 40 && r.bottom < innerHeight; }), 'and the emulator stays in sight as they scroll');
check(await p.evaluate(() => document.querySelector('.fmc-says').getBoundingClientRect().top >= document.querySelector('.fmc-bar').getBoundingClientRect().bottom - 1), 'with the words clear of the top bar');
await shot('emulator-all');
await p.evaluate(() => scrollTo(0, 0)); await press('One screen');
await p.setViewport({ width: 390, height: 750 }); await sleep(400);
{ const [w, , W] = await size(); check(w <= W, 'nothing runs off the side of a phone'); } await shot('emulator-phone');
await p.setViewport({ width: 1440, height: 800 }); await sleep(300);
check(await p.evaluate(() => document.body.classList.contains('side')), 'back on a wide screen they are side by side again');
await press('Side by side'); await sleep(300);
check(await p.$eval('#dev', e => Math.round(e.getBoundingClientRect().width)) === 1000 && await p.$eval('.guide', e => !!e.offsetHeight), 'Side by side again gives the emulator its size back, still running');
await turn('SELECT', 1); await sleep(600);
check(/^U03/.test(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent)), 'and the controls still follow it');

/* ---- from the address, turned on at the FM-1's own screen, with what was saved ---- */
await p.close(); p = await open(null, '#controls');
check(await p.evaluate(() => scrollY > 300), 'its address goes to the controls'); await p.evaluate(() => scrollTo(0, 0)); await p.click('.powered-off');
check(await live(), 'turned on at its screen, the controls come alive by themselves');
check(await p.$$eval('#fmc-slot option', e => e.some(x => x.textContent === 'U01 ASK ME')), 'and the saved sound is there after a reload');
/* ---- a browser that keeps the firmware on the page, with no audio thread ---- */
await p.close(); p = await open(() => { delete window.AudioWorkletNode; }, '#controls');
await press('Turn on');
check(await live(), 'without an audio thread it works too');
await p.focus(`${row('feedback')} input`); await p.keyboard.press('ArrowRight'); await settle(); check(await inFM1('feedback') > 0, 'and a slider moves the firmware there');
check(!errs.length, `no errors on the page${errs.length ? `: ${errs.join('; ')}` : ''}`);
await b.close();
console.log(fails ? `emulator page: ${fails} failed` : 'emulator page: all checks passed');
process.exit(fails ? 1 : 0);
