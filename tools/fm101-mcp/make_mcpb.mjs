// SPDX-License-Identifier: MPL-2.0
// The folder that becomes FM-101.mcpb, the Claude desktop extension (tools/make_mcpb.sh installs its USB MIDI package
// and zips it):   node make_mcpb.mjs OUT ICON.png
import { mkdirSync, copyFileSync, writeFileSync, readFileSync, rmSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
const here = fileURLToPath(new URL('.', import.meta.url)), [out, icon] = process.argv.slice(2);
if (!out || !icon) { console.error('node make_mcpb.mjs OUT ICON.png'); process.exit(1); }
rmSync(out, { recursive: true, force: true });
const S = out + '/server/tools/fm101-mcp/', W = out + '/server/web/control/';
mkdirSync(S, { recursive: true }); mkdirSync(W, { recursive: true });
for (const f of ['server.mjs', 'reference.mjs', 'lessons.json', 'package.json']) copyFileSync(here + f, S + f);
for (const f of ['fm.js', 'package.json']) copyFileSync(here + '../../web/control/' + f, W + f);
copyFileSync(icon, out + '/icon.png'); copyFileSync(here + '../../LICENSE', out + '/LICENSE');
writeFileSync(out + '/THIRD-PARTY-NOTICES.txt', `FM 101's assistant (MPL-2.0, see LICENSE) carries these packages for USB MIDI, each under its own licence, whose text
is beside it in node_modules:
  @julusian/midi (MIT), with RtMidi (Copyright (c) 2003-2023 Gary P. Scavone, MIT-style)
  node-addon-api (MIT), pkg-prebuilds (MIT), and what they need
The source: https://github.com/BestChickCorea/fm-101 (tools/fm101-mcp).
`);
/* its version is the firmware's it was made with (0.8-beta: 0.8.0; 0.8-dev: 0.8.0-dev), so that a newer one updates an older,
 * and server.mjs can say when it and the FM-1 don't go together */
const pkg = JSON.parse(readFileSync(here + 'package.json', 'utf8'));
const fw = process.env.FM_VERSION || /APP_VERSION "([^"]+)"/.exec(readFileSync(here + '../../app/app.h', 'utf8'))[1], n = /^(\d+)\.(\d+)(?:\.(\d+))?/.exec(fw);
pkg.version = `${n[1]}.${n[2]}.${n[3] ?? 0}${/-dev$/.test(fw) ? '-dev' : ''}`; pkg.firmware = `${n[1]}.${n[2]}`;
writeFileSync(S + 'package.json', JSON.stringify(pkg, null, 2) + '\n');
writeFileSync(out + '/package.json', JSON.stringify({ name: pkg.name, version: pkg.version, private: true, type: 'module', dependencies: pkg.dependencies }, null, 2) + '\n');
const tools = JSON.parse(execFileSync(process.execPath, [here + 'server.mjs', '--tools'], { encoding: 'utf8' })).map(({ name, description }) => ({ name, description }));
writeFileSync(out + '/manifest.json', JSON.stringify({
  manifest_version: '0.3', name: 'fm-101', display_name: 'FM 101', version: pkg.version,
  description: 'An assistant that knows FM 101 and its lessons. It explains the lesson you\'re in, helps when a step is stuck, and works your FM-1 with you.',
  long_description: 'With an M-VAVE FM-1 running FM 101 0.4 or later plugged in over USB, Claude can follow you through the Learning Hub: what a lesson is about, what to listen for and where you\'ve heard it in music, a hint when a step is stuck (which knob, which way, about how far), and what the words of FM mean.\n\nIt can also work the FM-1 with you: read the screen in words, set any control by name, press buttons, turn knobs, play notes and load sounds. It saves a sound only when you ask.\n\nAnd it can check that every page, control, patch and lesson works. That loads patches and marks lesson steps as done.\n\nClaude can\'t hear your FM-1, so it will ask you what you hear.\n\nOn Windows, close the installer page meanwhile: one program at a time can use the FM-1\'s MIDI port.\n\nUnofficial: not made or endorsed by M-VAVE.',
  author: { name: 'BestChickCorea' }, repository: { type: 'git', url: 'https://github.com/BestChickCorea/fm-101' }, license: 'MPL-2.0', icon: 'icon.png',
  server: { type: 'node', entry_point: 'server/tools/fm101-mcp/server.mjs', mcp_config: { command: 'node', args: ['${__dirname}/server/tools/fm101-mcp/server.mjs'], env: {} } },
  tools, keywords: ['synthesizer', 'FM synthesis', 'FM-1', 'learning', 'sound design', 'MIDI'],
  compatibility: { platforms: ['darwin', 'win32'], runtimes: { node: '>=20.0.0' } },
}, null, 2) + '\n');
console.log(`mcpb     ${tools.length} tools, version ${pkg.version}`);
