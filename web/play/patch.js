'use strict';

// Read the same checked patch operations as the Android installer. Both input paths
// must match the inner game archive of the verified PortMaster release.
async function sha256(bytes) {
  const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
  return hex(hash);
}

function hex(bytes) {
  return Array.from(bytes, b => b.toString(16).padStart(2, '0')).join('');
}

async function applyDelta(port, patch, platform) {
  const view = new DataView(patch.buffer, patch.byteOffset, patch.byteLength);
  let position = 0;
  function take(count) {
    if (count < 0 || count > patch.length - position) throw Error('Invalid patch size.');
    position += count;
    return patch.subarray(position - count, position);
  }
  function int() {
    const value = view.getInt32(position);
    position += 4;
    return value;
  }
  async function check(bytes) {
    if (await sha256(bytes) !== hex(take(32))) throw Error('Patch verification failed. Reload and try again.');
  }

  if (int() !== 0 || int() !== beyondConfig.size || hex(take(32)) !== beyondConfig.sha256) {
    throw Error('The patch and installer versions differ. Reload the page.');
  }
  const assets = fflate.unzipSync(port, {
    filter: entry => entry.name.startsWith('assets/') && !entry.name.endsWith('/')
  });
  const original = assets['assets/game.droid'];
  if (int() !== original.length) throw Error('Unexpected game data size.');
  await check(original);
  const game = new Uint8Array(int());
  let old = 0, dest = 0;
  while (dest < game.length) {
    const add = int(), copy = int(), seek = int();
    const diff = take(add);
    for (let i = 0; i < add; ++i) game[dest++] = (original[old++] ?? 0) + diff[i];
    game.set(take(copy), dest);
    dest += copy;
    old += seek;
  }
  await check(game);
  // Checked 32-bit gmRunner substitutions, already serialized little-endian.
  for (let n = int(); n > 0; --n) {
    const offset = int();
    game.set(take(4), offset);
  }
  await check(game);
  const files = Object.create(null);
  files['data.win'] = game;
  // Keep the two small files without retaining the whole decompressed delta.
  files['patch-version.txt'] = take(int()).slice();
  files['gmrunner.ini'] = take(int()).slice();
  if (platform === 'switch') {
    files['gmrunner.ini'] = fflate.strToU8(fflate.strFromU8(files['gmrunner.ini']) + beyondConfig.switchConfig);
  }
  for (const [name, data] of Object.entries(assets)) {
    if (name !== 'assets/game.droid') files[name.slice('assets/'.length)] = data;
  }
  return files;
}

async function downloadPart(name) {
  const response = await fetch(beyondConfig.source + name, {credentials: 'omit'});
  if (!response.ok) throw Error('PortMaster download failed. Check your connection and try again.');
  return response;
}

async function downloadPort(status) {
  let size = 0, last = -1;
  status('Connecting to PortMaster…');
  // Fetch concurrently but preserve archive order even when part two arrives first.
  const parts = await Promise.all(['001', '002'].map(async part => {
    const response = await downloadPart('zeldadoi.port.part.' + part);
    const chunks = [];
    const reader = response.body.getReader();
    while (true) {
      const {value, done} = await reader.read();
      if (done) break;
      size += value.length;
      if (size > beyondConfig.portSize) {
        await reader.cancel();
        throw Error('Unexpected game download. Please check the PortMaster version.');
      }
      chunks.push(value);
      const percent = Math.floor(100 * size / beyondConfig.portSize);
      if (percent !== last) status('Downloading from PortMaster · ' + percent + '%');
      last = percent;
    }
    return new Blob(chunks);
  }));
  if (size !== beyondConfig.portSize) throw Error('Game download incomplete. Please try again.');
  return new Blob(parts);
}

async function downloadPatch() {
  const response = await fetch('patch.bin?v=' + beyondConfig.delta);
  if (!response.ok) throw Error('Could not load the patch. Check your connection and try again.');
  const delta = new Uint8Array(await response.arrayBuffer());
  if (await sha256(delta) !== beyondConfig.delta) throw Error('Patch download incomplete. Reload the page.');
  return delta;
}

async function prepare(file, platform, status, patch) {
  let port, licenses;
  if (file.size === beyondConfig.portSize) {
    port = new Uint8Array(await file.arrayBuffer());
  } else {
    const wrong = 'Choose the original zeldadoi.zip from PortMaster, version 1.1.6 VM. Keep it zipped.';
    if (file.size !== beyondConfig.size) throw Error(wrong);
    status('Checking your ZIP…');
    const zip = new Uint8Array(await file.arrayBuffer());
    if (await sha256(zip) !== beyondConfig.sha256) throw Error(wrong);
    const outer = fflate.unzipSync(zip, {
      filter: entry => entry.name === 'zeldadoi/zeldadoi.port' || entry.name.startsWith('zeldadoi/license/')
    });
    port = outer['zeldadoi/zeldadoi.port'];
    licenses = outer;
  }
  status('Checking the game…');
  if (await sha256(port) !== beyondConfig.portHash) throw Error('Game download incomplete. Please try again.');
  status('Loading the Beyond patch…');
  const delta = patch || await downloadPatch();
  status('Patching the game on this device…');
  const files = await applyDelta(port, fflate.gunzipSync(delta), platform);
  if (platform) {
    await Promise.all(Object.entries(beyondConfig.licenses).map(async ([name, digest]) => {
      const bytes = licenses ? licenses['zeldadoi/' + name] : new Uint8Array(await (await downloadPart(name)).arrayBuffer());
      if (await sha256(bytes) !== digest) throw Error('Could not verify ' + name);
      files[name] = bytes;
    }));
  }
  return files;
}

function exportZip(files, platform, player) {
  const folder = platform === 'switch' ? 'switch/gmrunner/games/Beyond/' : 'Beyond/';
  const output = {};
  for (const [name, data] of Object.entries(files)) output[folder + name] = data;
  if (platform === 'switch') output['switch/Dungeons of Infinity and Beyond/Beyond.nro'] = player;
  return fflate.zipSync(output, {level: 1});
}
