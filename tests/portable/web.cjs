'use strict';
// Exercise the staged scripts against the same source as the Python exporter.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const play = path.resolve('.build/pages/play');
const expected = path.resolve('.build/web-game/Beyond');
globalThis.fflate = require(path.join(play, 'fflate.js'));
globalThis.crypto ??= require('node:crypto').webcrypto;
for (const name of ['config.js', 'patch.js']) {
  vm.runInThisContext(fs.readFileSync(path.join(play, name), 'utf8'), {filename: name});
}

async function main() {
  const zip = new Blob([fs.readFileSync('.build/port.zip')]);
  const patch = fs.readFileSync(path.join(play, 'patch.bin'));
  const network = globalThis.fetch;
  globalThis.fetch = async (url, options) => {
    if (url.startsWith('patch.bin?v=')) return new Response(patch);
    assert.ok(url.startsWith(beyondConfig.source));
    const response = await network(url, options);
    assert.equal(response.headers.get('access-control-allow-origin'), '*', url);
    return response;
  };
  const player = fs.readFileSync(path.join(play, 'Beyond.nro'));
  assert.equal(await sha256(player), beyondConfig.switchHash);
  assert.ok(player.includes('Dungeons of Infinity and Beyond') && player.includes('game.txt'));
  const status = () => {};
  const raw = await downloadPort(status);
  const automatic = await prepare(raw, 'android', status);
  const manual = await prepare(zip, 'switch', status);
  const names = fs.readdirSync(expected, {recursive: true})
    .filter(name => fs.statSync(path.join(expected, name)).isFile()).sort();
  for (const files of [automatic, manual]) assert.deepEqual(Object.keys(files).sort(), names);
  for (const name of names) {
    const bytes = fs.readFileSync(path.join(expected, name));
    assert.ok(bytes.equals(automatic[name]), name);
    const wanted = name === 'gmrunner.ini' ? Buffer.concat([bytes, Buffer.from(beyondConfig.switchConfig)]) : bytes;
    assert.ok(wanted.equals(manual[name]), name);
  }
  for (const [platform, root] of [['android', 'Beyond/'], ['ios', 'Beyond/'], ['switch', 'switch/gmrunner/games/Beyond/']]) {
    const result = fflate.unzipSync(exportZip({'data.win': manual['data.win']}, platform, player));
    if (platform === 'switch') assert.ok(player.equals(result['switch/Dungeons of Infinity and Beyond/Beyond.nro']));
    assert.deepEqual(result[root + 'data.win'], manual['data.win']);
  }
  await assert.rejects(prepare(zip.slice(1), null, status), /original zeldadoi/);
  const damaged = new Blob(['!', raw.slice(1)]);
  await assert.rejects(prepare(damaged, null, status), /Game download incomplete/);
  patch[0] ^= 1;
  await assert.rejects(prepare(raw, null, status), /Patch download incomplete/);
  console.log('Both installation paths match all ' + names.length + ' files. Damaged inputs rejected.');
}
main().catch(error => { console.error(error); process.exitCode = 1; });
