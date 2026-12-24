// SPDX-License-Identifier: MPL-2.0
// The installer's Controls tab against the firmware itself: Chrome's Web MIDI is stood in for by the emulator's app.wasm
// (tools/fm101-mcp/sim.mjs), so the page talks to FM 101 as it would to an FM-1 over USB.
//   node tests/web/controls_page.mjs "site/FM 101 Installer.html" app/build/emu/app.wasm [SHOTS_DIR]
import puppeteer from 'puppeteer-core';
import { resolve } from 'node:path';
import { simLink } from '../../tools/fm101-mcp/sim.mjs';

const [page_, wasm, shots] = process.argv.slice(2);
const link = simLink(resolve(wasm), { live: true });
let fails = 0;
const check = (ok, what) => { console.log(`  ${ok ? 'ok  ' : 'FAIL'} ${what}`); if (!ok) fails++; };
const sleep = ms => new Promise(r => setTimeout(r, ms));
const b = await puppeteer.launch({ executablePath: process.env.CHROME || '/usr/bin/google-chrome', args: ['--no-sandbox'] });
const p = await b.newPage();
await p.setViewport({ width: 1180, height: 1000 });
const errs = [], asked = [];
p.on('pageerror', e => errs.push(e.message));
p.on('dialog', d => { asked.push(d.message()); d.accept(); });
await p.exposeFunction('__toFM1', bytes => link.send(bytes));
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
const row = (card, label) => p.evaluateHandle((card, label) => { const s = [...document.querySelectorAll('.fmc-sec')].find(x => x.querySelector('h2').textContent.startsWith(card)); return [...s.querySelectorAll('.fmc-c')].find(r => r.querySelector('label').textContent === label); }, card, label);
const words = async (card, label) => (await row(card, label)).evaluate(r => (r.querySelector('output') ? r.querySelector('output').textContent : r.querySelector('select').selectedOptions[0].textContent));
const move = async (card, label, v) => { await (await row(card, label)).evaluate((r, v) => { const i = r.querySelector('input,select'); i.value = v; i.dispatchEvent(new Event('input')); i.dispatchEvent(new Event('change')); }, v); await sleep(500); };
const shot = async n => { if (shots) await p.screenshot({ path: `${shots}/${n}.png` }); };

await p.goto('file://' + resolve(page_));
await sleep(500);
check(await p.$eval('#fmc', e => e.hidden) && await p.$eval('main', e => !!e.offsetHeight), 'the page opens on Install, as before');
await p.click('#tab-controls'); await sleep(200);
check(await p.$eval('#fmc', e => !e.hidden) && await p.$eval('main', e => !e.offsetHeight), 'the Controls tab opens in its place');
check(await p.$$eval('.fmc-c', r => r.length) === 73 && await p.$$eval('.fmc-body input, .fmc-body select', e => e.every(x => x.disabled)), 'all 73 controls are shown, and wait for an FM-1');
await shot('before');
await p.click('.fmc-link button');
await p.waitForFunction(() => /Connected/.test(document.getElementById('fmc-status').textContent), { timeout: 8000 }).catch(() => {});
check(/^Connected: FM 101 0\./.test(await text('#fmc-status')), `it connects to the firmware (${await text('#fmc-status')})`);
await move('Operator 2', 'Ratio', 17);
check(await words('Operator 2', 'Ratio') === 'x3.50', 'a slider reads as the FM-1 writes it (x3.50)');
check(/RATIO x3\.50/.test(await text('.fmc-says b')) && (await text('.fmc-says span')).length > 25, `the live teacher speaks on the page ("${await text('.fmc-says span')}")`);
await sleep(500);
check(/EDITED/.test(await text('.fmc-where')), 'the page says the sound is edited');
await shot('ratio');
check(/heard/.test(await text('.fmc-op:nth-of-type(4) .fmc-role')) && await words('Operator 3', 'Level') === '72%', 'operator 3 is heard here, so its level is a loudness');
await move('The whole sound', 'Algorithm', 4);
check(/bends 2/.test(await text('.fmc-op:nth-of-type(4) .fmc-role')) && /^\d\.\d\d$/.test(await words('Operator 3', 'Level')), 'in a stack it bends operator 2, and its level reads as an index');
await move('Operator 1', 'Pitch', 1);
check(await (await row('Operator 1', 'Ratio')).evaluate(r => r.hidden) && await (await row('Operator 1', 'Fixed Hz')).evaluate(r => !r.hidden), 'a fixed operator shows its frequency instead of its ratio');
const before = await words('The whole sound', 'Brightness');
link.ex.web_enc(3, 10); await sleep(1200);
check(await words('The whole sound', 'Brightness') !== before, `a knob turned on the FM-1 shows on the page (${before} to ${await words('The whole sound', 'Brightness')})`);
await p.type('.fmc-row input[type=text]', 'my page');
await p.select('.fmc-row select[aria-label="Save to"]', '6');
await p.evaluate(() => [...document.querySelectorAll('.fmc-row button')].find(x => x.textContent === 'Save').click()); await sleep(1500);
check(/Save the sound as U07 MY PAGE, over INIT SINE\?/.test(asked[0]) && /U07 MY PAGE/.test(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent)), 'Save asks first, and then the sound is there');
await p.select('#fmc-slot', '6'); await sleep(1200);
check(/F07 TUBE BELL/.test(await p.$eval('#fmc-slot', s => s.selectedOptions[0].textContent)) && await words('Operator 2', 'Ratio') === 'x3.50' && !/EDITED/.test(await text('.fmc-where')), 'a sound chosen on the page loads');
const play = () => p.evaluate(() => [...document.querySelectorAll('.fmc-row button')].find(x => /^(Play|Stop)$/.test(x.textContent)).click());
await play(); await sleep(1300);
check(await p.$$eval('.fmc-row button', b => b.some(x => x.textContent === 'Stop')) && (await words('Rhythm', 'PLAY starts')) === 'ARP', 'Play starts the rhythm generator, and the button turns to Stop');
await move('Arpeggio', 'Pattern', 1);
check(/PATTERN DOWN/.test(await text('.fmc-says b')) && /falling/.test(await text('.fmc-says span')), `its settings are explained too ("${await text('.fmc-says span')}")`);
await shot('rhythm');
await play(); await sleep(1300);
check(await p.$$eval('.fmc-row button', b => b.some(x => x.textContent === 'Play')), 'and Stop stops it');
/* in a lesson: the page says so, and can't move what the step locks */
link.ex.web_buttons(1 << 1); await sleep(150); link.ex.web_buttons(1 << 1 | 1 << 6); await sleep(150); link.ex.web_buttons(0); await sleep(300);
link.ex.web_buttons(1 << 13); await sleep(150); link.ex.web_buttons(0); await sleep(300); link.ex.web_buttons(1 << 13); await sleep(150); link.ex.web_buttons(0); await sleep(1200);
check(/Lesson 1, step 2/.test(await text('.fmc-where')), `it follows into a lesson (${await text('.fmc-where')})`);
await move('The whole sound', 'Feedback', 60); await sleep(300);
check(/lesson step leaves another knob free/.test(await text('#fmc-status')) && await words('The whole sound', 'Feedback') === '0%', 'a control the lesson locks goes back, and the page says why');
await shot('lesson');
await p.setViewport({ width: 390, height: 844 }); await sleep(200);
check(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth + 1), 'nothing runs off a narrow window');
await shot('narrow');
link.send = () => {}; await sleep(2600);
check(/The FM-1 is gone/.test(await text('#fmc-status')) && await p.$eval('.fmc-link button', e => !e.hidden && !e.disabled), 'unplugged: it says so and offers Connect again');
check(!errs.length, `no errors on the page${errs.length ? `: ${errs.join('; ')}` : ''}`);
await b.close(); link.close();
console.log(fails ? `controls page: ${fails} failed` : 'controls page: all checks passed');
process.exit(fails ? 1 : 0);
