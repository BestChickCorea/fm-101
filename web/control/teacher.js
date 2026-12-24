// SPDX-License-Identifier: MPL-2.0
// The live teacher in the page: teacher.wasm (tools/teacher.c), the firmware's own words for every control as it is now.
// at(value of a control by its key), then words(key). An unknown key has none.
export function teacher(bytes, controls) {
  const ex = new WebAssembly.Instance(new WebAssembly.Module(bytes), {}).exports;
  if (ex._initialize) ex._initialize();
  const s0 = controls.findIndex(c => c.scope === 1), g0 = controls.findIndex(c => c.scope === 2), byKey = new Map(controls.map(c => [c.key, c]));
  const text = p => { const m = new Uint8Array(ex.memory.buffer); let e = p; while (m[e]) e++; return String.fromCharCode(...m.subarray(p, e)); };
  return {
    at(value) { for (const c of controls) { const v = value(c.key); if (v !== undefined && c.scope !== 1) c.scope ? ex.t_gen(c.i - g0, v) : ex.t_patch(c.i, v); } },
    words(key) { const c = byKey.get(key); return !c ? '' : text(c.scope === 2 ? ex.t_gen_words(c.i - g0) : c.scope ? ex.t_set_words(c.i - s0) : ex.t_patch_words(c.i)); },
  };
}
