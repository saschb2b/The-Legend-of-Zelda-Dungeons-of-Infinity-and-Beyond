'use strict';

// The page brings the original game from PortMaster into this browser and starts the program (engine/). Everything after that,
// the buttons on a touch screen too, is drawn by the program itself.

const $ = id => document.getElementById(id);
const ours = name => name + '?' + document.documentElement.dataset.build;
const asked = new URLSearchParams(location.search);
const SAVES = '/dungeons-of-infinity-and-beyond-saves';
const installed = navigator.standalone || matchMedia('(display-mode: standalone), (display-mode: fullscreen)').matches;
const end = Math.max(...Object.values(ORIGINAL.files).map(([start, size]) => start + size));

/** Something that the player can do something about, in words for them and in one word for the statistics. */
class Problem extends Error {
  constructor(message, word) {
    super(message);
    this.word = word;
  }
}

// How far a visitor gets, for statistics.js: each start ends with the open game or with a word for what went wrong. From then on the game
// itself asks whether it may tell anything (docs/STATISTICS.md).
let began;
function step(name, data) {
  if (name === 'play-start') began = performance.now();
  else if (began === undefined) return;
  else data = {seconds: (performance.now() - began) / 1000, ...data};
  window.tellUmami?.(name, data);
  if (name === 'play-open' || name === 'play-failed') began = undefined;
}

function show(text, part = null) {
  $('status').textContent = text;
  $('bar').hidden = part === null;
  $('bar').style.setProperty('--part', part);
}

/** `fill` gets a database that is not there yet. */
function openDatabase(name, version, fill) {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open(name, version);
    request.onupgradeneeded = () => fill(request);
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}

/** Nothing if there is no database with this name. */
const existing = name => openDatabase(name, undefined, ({transaction}) => transaction.abort()).catch(error => {
  if (error.name !== 'AbortError') throw error;
});

// The game's files stay in the browser's database, so that it is loaded once and then works without a network.
const own = () => openDatabase('dungeons-of-infinity-and-beyond', 1, ({result}) => result.createObjectStore('games'));
async function store(action, place = own(), name = 'games') {
  const database = await place;
  try {
    return await new Promise((resolve, reject) => {
      const transaction = database.transaction(name, 'readwrite');
      const answer = action(transaction.objectStore(name));
      transaction.oncomplete = () => resolve(answer.result);
      transaction.onabort = () => reject(transaction.error);
    });
  } finally { database.close(); }
}

/** The files that an earlier visit has kept, or null. */
async function keptFiles() {
  await bringFiles();
  const files = await store(games => games.get('files'));
  return files && Object.entries(ORIGINAL.files).every(([name, [, size]]) => files[name]?.size === size) ? files : null;
}

/** 3.0.0-beta.1 kept them in another database. This goes away with 3.0.0. */
async function bringFiles() {
  const before = await existing('doi-beyond-zip');
  if (!before) return;
  const files = await store(games => games.get('files'), before);
  if (!files) return;
  await store(games => games.put(files, 'files'));
  await store(games => games.delete('files'), existing('doi-beyond-zip'));
}

function cut(original) {
  return Object.fromEntries(Object.entries(ORIGINAL.files).map(([name, [start, size]]) => [name, original.slice(start, start + size)]));
}

const halves = [1, 2].map(number => ({
  address: ORIGINAL.address + '00' + number, chunks: [], have: 0, size: Math.min(end - (number - 1) * ORIGINAL.half, ORIGINAL.half)
}));

const NO_ANSWER = 'PortMaster does not answer. Please try again later.';

/** The server has no time at the moment. Some say for how many seconds. */
class Busy extends Error {
  constructor(answer) {
    super(answer.status);
    const seconds = Number(answer.headers.get('Retry-After'));
    this.seconds = seconds <= 20 ? seconds : 0;
  }
}

/** Loads one half. What has arrived stays when the connection breaks, also for the next try. */
async function load(half, progress) {
  for (let failures = 0; half.have < half.size;) {
    const before = half.have;
    try {
      await read(half, progress);
    } catch (error) {
      if (error instanceof Problem) throw error;
      const busy = error instanceof Busy;
      failures = half.have > before ? 1 : failures + 1;
      if (failures > 3) throw busy ? new Problem(NO_ANSWER, 'server') : new Problem('The connection broke off. Check your network and try again.', 'network');
      await new Promise(resolve => setTimeout(resolve, 1000 * (error.seconds || failures)));
      // Not every browser lets a page ask for the rest of a file. Then it has to begin again.
      if (!busy && before && half.have === before && await answers(half.address)) half.chunks = [], half.have = 0;
    }
  }
}

async function read(half, progress) {
  const stop = new AbortController();
  try {
    const headers = half.have ? {Range: `bytes=${half.have}-`} : {};
    const response = await fetch(half.address, {credentials: 'omit', signal: stop.signal, headers});
    if (response.status === 429 || response.status >= 500) throw new Busy(response);
    if (!response.ok) throw new Problem(NO_ANSWER, 'server');
    if (response.status !== 206) half.chunks = [], half.have = 0;
    const reader = response.body.getReader();
    while (half.have < half.size) {
      const {value, done} = await reader.read();
      if (done) throw new Error('broken off');
      half.chunks.push(value);
      half.have += value.length;
      progress();
    }
  } finally { stop.abort(); }
}

const answers = address => fetch(address, {method: 'HEAD', credentials: 'omit'}).then(response => response.ok, () => false);

async function download() {
  const progress = () => {
    const have = halves.reduce((sum, half) => sum + Math.min(half.have, half.size), 0);
    show(`Loading the original game · ${Math.floor(have / 1e6)} of ${Math.ceil(end / 1e6)} MB`, have / end);
  };
  progress();
  await Promise.all(halves.map(half => load(half, progress)));
  const files = cut(new Blob(halves.flatMap(half => half.chunks)));
  for (const half of halves) half.chunks = [], half.have = 0;
  for (const [name, [, , sha256]] of Object.entries(ORIGINAL.files)) {
    const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', await files[name].arrayBuffer()));
    if (Array.from(hash, byte => byte.toString(16).padStart(2, '0')).join('') !== sha256) {
      throw new Problem('What arrived is not the game we know. Please try again.', 'original');
    }
  }
  return files;
}

/** What the program has saved in this folder, each file with its path. Emscripten's IDBFS has a database for every such folder. */
async function savedFiles(folder) {
  const database = await existing(folder), files = [];
  if (database) await store(saved => {
    const file = saved.openCursor();
    file.onsuccess = () => { if (file.result) files.push([file.result.value, file.result.key]), file.result.continue(); };
    return file;
  }, database, 'FILE_DATA');
  return files;
}

/** When the players in these files were saved, or 0 if none of them has a name. The game packs them as JSON with zlib. */
async function lastPlayed(files) {
  const [users] = files.find(([, path]) => path.endsWith('/Users')) ?? [];
  const [, packed] = /\[UserData\]\s+data="([^"]+)"/.exec(new TextDecoder().decode(users?.contents)) ?? [];
  if (!packed) return 0;
  const bytes = Uint8Array.from(atob(packed), letter => letter.charCodeAt(0));
  const players = await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream('deflate'))).text();
  return JSON.parse(players.replace(/\0+$/, '')).some(player => player.Name) ? +users.timestamp : 0;
}

/** 3.0.0-beta.1 had other places for its saves, one for play/ and one for beta/. As long as nobody here has a name, the game goes on with
 * those that were played last. */
async function bringSaves() {
  if (await lastPlayed(await savedFiles(SAVES))) return;
  let latest = 0, saves;
  for (const folder of ['/doi-beyond-saves', '/doi-beyond-beta-saves']) {
    const files = await savedFiles(folder), time = await lastPlayed(files);
    if (time > latest) latest = time, saves = files.map(([file, path]) => [file, path.replace(folder, SAVES)]);
  }
  if (!saves) return;
  await store(own => {
    const cleared = own.clear();
    for (const file of saves) own.put(...file);
    return cleared;
  }, openDatabase(SAVES, 21, ({result}) => result.createObjectStore('FILE_DATA').createIndex('timestamp', 'timestamp')), 'FILE_DATA');
}

// The program is loaded while the player still reads the page.
const MISSING = 'The program could not be loaded. Check your network and reload the page.';
const lines = [];
const program = new Promise((resolve, reject) => {
  const say = text => { console.log(text); lines.push(text); lines.splice(0, lines.length - 200); };
  window.Module = {
    canvas: $('canvas'), noInitialRun: true, print: say, printErr: say,
    locateFile: ours,
    onRuntimeInitialized: () => resolve(window.Module),
    onAbort: () => finished(1),
    onExit: finished,
    onOpened: opened
  };
  const script = document.createElement('script');
  script.src = ours('beyond.js');
  script.onerror = () => reject(new Problem(MISSING, 'program'));
  document.head.append(script);
});
const pack = fetch(ours('beyond.pack')).then(answer => answer.ok ? answer.arrayBuffer() : Promise.reject()).catch(() => { throw new Problem(MISSING, 'program'); });
for (const part of [program, pack]) part.catch(() => {});  // play() tells the player

/** The program calls this when the first pictures of the game are on the screen. */
function opened() {
  step('play-open');
  document.body.classList.remove('opening');
}

function finished(code) {
  if (!document.body.classList.contains('playing')) return;
  // The player has left the game. An installed app would begin it again.
  if (!code && !asked.has('option')) return location.replace(location.pathname + '?left');
  if (code) step('play-failed', {what: 'stopped'});
  document.body.classList.remove('playing', 'opening');
  $('said').hidden = !asked.has('option');
  $('said').textContent = lines.join('\n');
  $('said').scrollTop = $('said').scrollHeight;  // the last lines say how fast it was
  show(code ? 'The game had to stop. Reload the page to start it again. ' + (lines.at(-1) || '') : 'The game has ended. This is what it said:');
}

// SDL would end the program as soon as the player leaves the page, and finished() would then take them elsewhere.
addEventListener('beforeunload', event => event.stopImmediatePropagation(), true);

async function play() {
  $('start').hidden = true;
  if (matchMedia('(pointer: coarse)').matches && !installed) fullScreen(true);
  let files = await there.catch(() => null);
  step('play-start', {kept: !!files, app: installed});
  try {
    if (!document.createElement('canvas').getContext('webgl')) {
      throw new Problem('This browser has no WebGL, which draws the game. Allow it in the settings or take another browser.', 'webgl');
    }
    if (!files) {
      files = await download();
      step('play-loaded');
      store(games => games.put(files, 'files')).catch(() => {});
    }
    show('Opening the dungeon…');
    const {FS, callMain} = await program;
    await bringSaves().catch(console.error);  // the game starts without them, too
    for (const [name, file] of Object.entries(files)) {
      const path = '/game/' + name;
      FS.mkdirTree(path.slice(0, path.lastIndexOf('/')));
      FS.writeFile(path, new Uint8Array(await file.arrayBuffer()), {canOwn: true});
    }
    FS.writeFile('/beyond.pack', new Uint8Array(await pack), {canOwn: true});
    document.body.classList.add('playing', 'opening');
    $('canvas').focus();
    stayAwake();
    // The message has to be on the screen before the program begins to read.
    await new Promise(resolve => requestAnimationFrame(() => setTimeout(resolve)));
    callMain([...asked.getAll('option'), '--saves', SAVES, '/game']);
  } catch (error) {
    console.error(error);
    fullScreen(false);
    const lost = error.name === 'NotReadableError' || error.name === 'NotFoundError';
    step('play-failed', {what: error.word || (lost ? 'storage' : 'other')});
    if (lost) {
      // The browser has lost what it kept.
      there = Promise.resolve(null);
      store(games => games.clear()).catch(() => {});
    }
    show(error instanceof Problem ? error.message : 'That did not work: ' + error.message);
    $('start').textContent = 'Try again';
    $('start').hidden = false;
  }
}

// Full screen, for browsers that allow it. An installed app has it anyway.
const root = document.documentElement;
const whole = () => document.fullscreenElement || document.webkitFullscreenElement;
async function fullScreen(on) {
  if (!!whole() === on) return;
  try {
    if (!on) await (document.exitFullscreen || document.webkitExitFullscreen).call(document);
    else if (root.requestFullscreen) await root.requestFullscreen({navigationUI: 'hide'});
    else await root.webkitRequestFullscreen?.();
  } catch { /* The button is still there. */ }
}
function screenChanged() {
  $('screen').title = whole() ? 'Leave full screen' : 'Full screen';
  $('screen').setAttribute('aria-pressed', String(!!whole()));
}
const wholeScreen = document.fullscreenEnabled || document.webkitFullscreenEnabled;
$('screen').hidden = installed || !wholeScreen;
$('home').hidden = navigator.standalone !== false || wholeScreen;  // an iPhone gives the whole screen only to apps
$('screen').onclick = () => { fullScreen(!whole()); $('canvas').focus(); };
document.addEventListener('fullscreenchange', screenChanged);
document.addEventListener('webkitfullscreenchange', screenChanged);
screenChanged();

/** Someone with a controller does not touch the screen, so a phone would switch it off. */
function stayAwake() {
  const ask = () => { if (!document.hidden) navigator.wakeLock?.request('screen').catch(() => {}); };
  document.addEventListener('visibilitychange', ask);
  ask();
}

$('canvas').addEventListener('contextmenu', event => event.preventDefault());
navigator.serviceWorker?.register('offline.js').catch(() => {});
if (installed) navigator.storage?.persist?.().catch(() => {});

let there = keptFiles();
$('start').onclick = play;
there.catch(() => null).then(files => {
  // An installed app begins by itself, like any other.
  if ((installed || asked.has('play')) && !asked.has('left')) return play();
  show(files ? 'Ready to play.' : `The first start loads the original game, ${Math.ceil(end / 1e6)} MB.`);
  $('start').hidden = false;
});
