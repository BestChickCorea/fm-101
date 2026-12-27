// SPDX-License-Identifier: MPL-2.0
// The plugin's sound is the browser emulator's, sample for sample: plugin/tests/core_test.cpp's tune, played by app.wasm itself.
//   node tests/plugin_core.mjs app/build/emu/app.wasm CORE_TEST
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';

const said = execFileSync(process.argv[3], { encoding: 'utf8' });
let mem, ns = 0n;
const wasi = { clock_time_get: (i, p, o) => (new DataView(mem.buffer).setBigUint64(o, ns, true), 0) };
const stub = new Proxy(wasi, { get: (o, k) => o[k] ?? ((...a) => { if (k === 'fd_write') new DataView(mem.buffer).setUint32(a[3], 0, true); return 0; }) });
const { instance: { exports: x } } = await WebAssembly.instantiate(readFileSync(process.argv[2]), { wasi_snapshot_preview1: stub });
mem = x.memory; x._initialize(); x.web_master(2800); x.web_boot();
let h = 2166136261;
const run = n => {
  for (let b = 0; b < n; b++) {
    x.web_render(128); ns += BigInt(Math.trunc(128 * 1e9 / (72000000 / 1632)));
    for (const p of [x.web_out_l(), x.web_out_r()]) for (const v of new Uint8Array(mem.buffer, p, 512)) h = Math.imul(h ^ v, 16777619);
  }
};
const midi = (s, a, b) => x.web_midi_in(0, (s >> 4 | s << 8 | a << 16 | b << 24) >>> 0);
run(300);
for (let slot = 0; slot < 48; slot++) {
  const f = [0xF0, 0x7D, 0x46, 0x4D, 6, 1, slot >> 7, slot & 127, 0xF7];
  new Uint8Array(mem.buffer, x.web_sx_in_buf(), f.length).set(f); x.web_sx_in(f.length); x.web_sx_out_clear();
  for (const n of [60, 64, 67, 71]) midi(0x90, n, 100);
  run(80);
  for (const n of [60, 64, 67, 71]) midi(0x80, n, 0);
  run(60);
}
const want = 'sound ' + (h >>> 0).toString(16).padStart(8, '0');
if (!said.includes(want)) { console.log(`FAIL the plugin's sound isn't the emulator's: ${want}, but\n${said}`); process.exit(1); }
console.log(said.trim().split('\n').pop() + '; its sound is the emulator\'s, sample for sample');
