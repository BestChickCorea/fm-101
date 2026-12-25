// SPDX-License-Identifier: MPL-2.0
// The assistant as it is packaged: it carries the firmware's version, and says so when it was made for another one.
//   node tests/assistant_version.mjs app/build/emu/app.wasm
import { execFileSync } from 'node:child_process';
import { copyFileSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';

const wasm = resolve(process.argv[2]), out = mkdtempSync(join(tmpdir(), 'fm101-mcpb-')), dir = `${out}/server/tools/fm101-mcp`;
const made = v => {
  execFileSync(process.execPath, ['tools/fm101-mcp/make_mcpb.mjs', out, 'docs/img/screen-home.png'], { env: { ...process.env, FM_VERSION: v }, stdio: ['ignore', 'ignore', 'inherit'] });
  copyFileSync('tools/fm101-mcp/sim.mjs', `${dir}/sim.mjs`);
  const ask = JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'tools/call', params: { name: 'fm1_status', arguments: {} } }) + '\n';
  const text = JSON.parse(execFileSync(process.execPath, [`${dir}/server.mjs`, '--sim', wasm], { input: ask, encoding: 'utf8' }).split('\n')[0]).result.content[0].text;
  return { text, version: JSON.parse(readFileSync(`${out}/manifest.json`, 'utf8')).version };
};
let bad = 0;
const check = (ok, what) => { if (!ok) { bad++; console.log(`FAIL ${what}`); } };
const is = /FM 101 (\S+)/.exec(made('0.0-beta').text)[1], same = made(is.toLowerCase()), old = made('0.1-beta'), dev = made('0.8-dev');
check(!/was made for/.test(same.text), `with ${is} it was made for, it should say nothing: ${same.text}`);
check(/This assistant was made for FM 101 0\.1,/.test(old.text) && old.version === '0.1.0', `made for 0.1, it should say so: ${old.text}`);
check(dev.version === '0.8.0-dev', `its version for 0.8-dev is ${dev.version}`);
rmSync(out, { recursive: true, force: true });
console.log(bad ? `packaged assistant: ${bad} failed` : `packaged assistant: carries the firmware's version, and says when it doesn't match (${same.version})`);
process.exit(bad ? 1 : 0);
