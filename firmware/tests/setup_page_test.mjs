//
// Copyright 2026 AUTOMATOUS.IO
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//

// setup_page_test.mjs
//
// Runs the script in setup.html against the firmware's parser
// (setup_board_sim.cpp), without a browser. Address and VRM ID are made up.
//
// Usage: node setup_page_test.mjs <compiled setup_board_sim>

import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { readFileSync } from 'node:fs';
import vm from 'node:vm';

const file = (path) => readFileSync(new URL(path, import.meta.url), 'utf8');
const html = file('../../setup.html');
const script = html.match(/<script>([\s\S]*)<\/script>/)[1].replace(/kAskEveryMs = 2000/, 'kAskEveryMs = 100').replace(/kSaveEveryMs = 2500/, 'kSaveEveryMs = 300');

// Messages the page parses. They must exist in the firmware.
const firmware = {
  'gx_setup.cpp': ['"%s host=%s id=********%s"', 'show("SAVED"', '"ERROR ', '"UNPAIR '],
  'gx_mqtt.cpp': ['"Found: battery monitor %s, solar charger %s, MultiPlus %s"', 'does not answer to this VRM ID', '"%s %.3f %s"', '"Battery power", "W"'],
  'gx_link.cpp': ['No answer from the Cerbo at', 'Waiting for a Thread border router'],
};
for (const [name, messages] of Object.entries(firmware)) {
  const source = file(`../main/${name}`);
  for (const message of messages) assert(source.includes(message), `${name} no longer has ${message}`);
}

// The page shows the firmware version, and links to its release.
const version = file('../CMakeLists.txt').match(/PROJECT_VER "([^"]+)"/)[1];
assert(html.includes(`/releases/tag/v${version}"`) && html.includes(`>v${version}</a>`), `setup.html does not show v${version}`);

const sleep = (ms) => new Promise((done) => setTimeout(done, ms));
async function until(check, what) { for (let i = 0; i < 100; ++i) { if (check()) return; await sleep(30); } assert.fail(`timed out: ${what}`); }

function openPage({ serial, dropFirstWrites = 0, confirmed = true } = {}) {
  const elements = {};
  const element = () => ({ value: '', textContent: '', className: '', placeholder: '', disabled: false, scrollTop: 0, clientHeight: 0, scrollHeight: 0, on: {}, addEventListener(type, f) { this.on[type] = f; }, focus() {} });
  for (const [, id] of html.matchAll(/\bid="([^"]+)"/g)) elements[id] = element();
  const board = { stored: '', sent: '' };
  if (serial) {
    const child = spawn(process.argv[2]);
    board.stop = () => child.kill();
    child.stderr.on('data', (d) => { board.stored += d; });
    let feed;
    const isBusy = serial === 'busy'; // `serial` is reassigned below.
    board.print = (text) => feed.enqueue(new TextEncoder().encode(text));
    const port = {
      open: async () => { if (isBusy) throw new Error('Failed to open serial port.'); },
      readable: new ReadableStream({ start(c) { feed = c; child.stdout.on('data', (d) => c.enqueue(new Uint8Array(d))); } }),
      writable: new WritableStream({ write(chunk) { board.sent += Buffer.from(chunk); if (dropFirstWrites-- <= 0) child.stdin.write(chunk); } }),
    };
    board.unplug = () => { port.readable = null; feed.close(); };
    serial = { requestPort: async () => port };
  }
  const context = { document: { getElementById: (id) => { assert(elements[id], `no element ${id}`); return elements[id]; } }, navigator: serial ? { serial } : {}, setTimeout, setInterval: () => 0, TextEncoder, TextDecoder, console, confirm: () => confirmed };
  vm.runInNewContext(script, context);
  return { e: elements, board, connect: () => elements.connect.on.click(), save: () => elements.form.on.submit({ preventDefault() {} }), unpair: () => elements.unpair.on.click() };
}

// First-time setup. The first messages are lost while the board boots.
{
  const page = openPage({ serial: true, dropFirstWrites: 2 });
  assert.equal(page.e.save.disabled, false); // Set in the HTML, not in the stub.
  page.connect();
  await until(() => page.e.status.textContent.includes('Enter the address'), 'first answer');
  for (const [host, id, message] of [['192.168.1', '0123456789ab', 'address'], ['192.168.1.300', '0123456789ab', 'address'], ['192.168.01.20', '0123456789ab', 'address'], ['192.168.1.20', '', 'Portal ID'], ['192.168.1.20', '123456', 'Portal ID'], ['192.168.1.20', '0123456789ag', 'Portal ID']]) {
    const before = page.board.sent;
    page.e.host.value = host; page.e.id.value = id;
    await page.save();
    assert(page.e.status.textContent.includes(message) && page.e.status.className === 'bad' && page.board.sent === before, `${host} ${id}`);
  }
  page.e.host.value = ' 192.168.1.20 '; page.e.id.value = '01:23:45:67:89:AB ';
  await page.save();
  assert(page.e.status.textContent.startsWith('Saved.'), page.e.status.textContent);
  await until(() => page.board.stored === '192.168.1.20 0123456789ab\n', 'stored on the board');
  assert(page.e.id.value === '' && page.e.id.placeholder === 'saved, ends in 89ab');

  const path = () => ['board', 'thread', 'cerbo'].filter((part) => page.e[`path-${part}`].className === 'on').join(' ');
  assert.equal(path(), 'board');
  page.board.print('I (1) gx_mqtt: Battery power -106.200 W\r\n');
  await until(() => path() === 'board thread cerbo', 'a reading lights up the path');
  page.board.print('W (1) gx_link: Waiting for a Thread border router with a NAT64 /96 route\r\n');
  await until(() => path() === 'board', 'Thread lost');

  // Board log, split mid-line as USB does.
  page.board.print('I (1) gx_mqtt: Found: battery moni'); page.board.print('tor 277, solar charger 279, MultiPlus 276\r\n');
  await until(() => page.e.status.textContent.startsWith('Cerbo found: '), 'found');
  assert(page.e.status.textContent.includes('battery monitor 277, solar charger 279, MultiPlus 276'));
  page.board.print('I (1) gx_mqtt: Found: battery monitor 277, solar charger none, MultiPlus none\r\n');
  await until(() => page.e.status.textContent.includes('Not detected: solar charger, MultiPlus'), 'missing devices');
  page.board.print('E (1) gx_mqtt: The Cerbo is there, but does not answer to this VRM ID. Check the ID in setup.html\r\n');
  await until(() => page.e.status.textContent.includes('does not answer to this VRM Portal ID'), 'wrong id');
  page.board.print('W (1) gx_link: No answer from the Cerbo at 192.168.1.20 (113). Check the address\r\n');
  await until(() => page.e.status.textContent.includes('not reachable'), 'wrong address');
  assert.equal(path(), 'board thread');

  // Address only, the ID stays.
  page.e.host.value = '10.0.0.5';
  await page.save();
  await until(() => page.board.stored.endsWith('10.0.0.5 0123456789ab\n'), 'address changed alone');

  page.board.unplug();
  await until(() => page.e.status.textContent.startsWith('Disconnected') && page.e.save.disabled && !page.e.connect.disabled, 'unplugged');
  assert.equal(path(), '');
  page.board.stop();
}
// Pairing reset: asks first, sent once, settings stay, status survives the
// restart.
{
  const page = openPage({ serial: true });
  page.connect();
  await until(() => page.e.status.textContent.includes('Enter the address') && !page.e.unpair.disabled, 'ready to reset');
  await page.unpair();
  assert(page.e.status.textContent.startsWith('Pairing reset') && page.e.unpair.disabled);
  await until(() => page.board.stored === 'unpaired\n', 'reset on the board');
  assert.equal(page.board.sent.split('unpair').length - 1, 1);
  page.board.unplug();
  await until(() => !page.e.connect.disabled, 'restarted');
  assert(page.e.status.textContent.startsWith('Pairing reset') && page.e.unpair.disabled);
  page.board.stop();
  const careful = openPage({ serial: true, confirmed: false });
  careful.connect();
  await until(() => careful.e.status.textContent.includes('Enter the address'), 'ready to cancel');
  await careful.unpair();
  assert(!careful.board.sent.includes('unpair') && !careful.e.unpair.disabled);
  careful.board.stop();
}
// No answer, port in use, no Web Serial.
{
  const silent = openPage({ serial: true, dropFirstWrites: 1000 });
  silent.connect();
  await until(() => silent.e.status.textContent.includes('No answer from the board'), 'silent board');
  silent.board.stop();
  const busy = openPage({ serial: 'busy' });
  await busy.connect();
  assert(busy.e.status.textContent.includes('in use'));
  busy.board.stop();
  const safari = openPage();
  assert(safari.e.connect.disabled && safari.e.status.textContent.includes('Chrome or Edge'));
}
console.log('setup_page_test: all passed');
process.exit(0);
