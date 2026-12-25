'use strict';

// The page brings the original game from PortMaster into this browser and starts the program (engine/). Everything after that,
// the buttons on a touch screen too, is drawn by the program itself.

const $ = id => document.getElementById(id);
const ours = name => name + '?' + document.documentElement.dataset.build;
const asked = new URLSearchParams(location.search);
// A beta lies beside the game itself in the same browser, and only reads what the game keeps there.
const GAME_SAVES = '/doi-beyond-saves', saves = document.documentElement.dataset.saves, beta = saves !== GAME_SAVES;
const installed = navigator.standalone || matchMedia('(display-mode: standalone), (display-mode: fullscreen)').matches;
const end = Math.max(...Object.values(ORIGINAL.files).map(([start, size]) => start + size));

// The new engine does not run on a Switch yet, so the page that makes its download has stayed (platforms/site.py).
if (asked.get('download') === 'switch' && !location.pathname.endsWith('/switch.html')) location.replace('switch.html' + location.search);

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

// The game's files stay in the browser's database, so that it is loaded once and then works without a network.
async function store(action) {
  const database = await openDatabase('doi-beyond-zip', 1, ({result}) => result.createObjectStore('games'));
  try {
    return await new Promise((resolve, reject) => {
      const transaction = database.transaction('games', 'readwrite');
      const answer = action(transaction.objectStore('games'));
      transaction.oncomplete = () => resolve(answer.result);
      transaction.onabort = () => reject(transaction.error);
    });
  } finally { database.close(); }
}

/** The files that an earlier visit has kept, or null. Up to version 2.2.4 that was the whole original. */
async function keptFiles() {
  const files = await store(games => games.get('files'));
  if (files && Object.entries(ORIGINAL.files).every(([name, [, size]]) => files[name]?.size === size)) return files;
  const original = await store(games => games.get('original'));
  return original?.size === ORIGINAL.size ? cut(original) : null;
}

function cut(original) {
  return Object.fromEntries(Object.entries(ORIGINAL.files).map(([name, [start, size]]) => [name, original.slice(start, start + size)]));
}

const halves = [1, 2].map(number => ({
  address: ORIGINAL.address + '00' + number, chunks: [], have: 0, size: Math.min(end - (number - 1) * ORIGINAL.half, ORIGINAL.half)
}));

/** Loads one half. What has arrived stays when the connection breaks, also for the next try. */
async function load(half, progress) {
  for (let failures = 0; half.have < half.size;) {
    const before = half.have;
    try {
      await read(half, progress);
    } catch (error) {
      if (error instanceof Problem) throw error;
      failures = half.have > before ? 1 : failures + 1;
      if (failures > 3) throw new Problem('The connection broke off. Check your network and try again.', 'network');
      await new Promise(resolve => setTimeout(resolve, 1000 * failures));
      // Not every browser lets a page ask for the rest of a file. Then it has to begin again.
      if (before && half.have === before && await answers(half.address)) half.chunks = [], half.have = 0;
    }
  }
}

async function read(half, progress) {
  const stop = new AbortController();
  try {
    const headers = half.have ? {Range: `bytes=${half.have}-`} : {};
    const response = await fetch(half.address, {credentials: 'omit', signal: stop.signal, headers});
    if (!response.ok) throw new Problem('PortMaster does not answer. Please try again later.', 'server');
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

/** The first start of a beta takes a copy of the saves that the game itself has. Emscripten's IDBFS keeps each file under its path. */
async function copySaves() {
  const game = await openDatabase(GAME_SAVES, undefined, ({transaction}) => transaction.abort()).catch(error => {
    if (error.name !== 'AbortError') throw error;  // that one only says that nobody has played it here
  });
  if (!game) return;
  const files = [];
  await new Promise((resolve, reject) => {
    const transaction = game.transaction('FILE_DATA');
    transaction.objectStore('FILE_DATA').openCursor().onsuccess = ({target: {result: file}}) => {
      if (file) files.push([file.value, file.key.replace(GAME_SAVES, saves)]), file.continue();
    };
    transaction.oncomplete = resolve;
    transaction.onabort = () => reject(transaction.error);
  }).finally(() => game.close());
  (await openDatabase(saves, 21, ({result}) => {
    const own = result.createObjectStore('FILE_DATA');
    own.createIndex('timestamp', 'timestamp');
    for (const file of files) own.put(...file);
  })).close();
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
  let files = await kept.catch(() => null);
  step('play-start', {kept: !!files, app: installed});
  try {
    if (!document.createElement('canvas').getContext('webgl')) {
      throw new Problem('This browser has no WebGL, which draws the game. Allow it in the settings or take another browser.', 'webgl');
    }
    if (!files) {
      files = await download();
      step('play-loaded');
      store(games => games.put(files, 'files')).then(() => beta || store(games => games.delete('original'))).catch(() => {});
    }
    show('Opening the dungeon…');
    const {FS, callMain} = await program;
    if (beta) await copySaves();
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
    callMain([...asked.getAll('option'), '--saves', saves, '/game']);
  } catch (error) {
    console.error(error);
    fullScreen(false);
    const lost = error.name === 'NotReadableError' || error.name === 'NotFoundError';
    step('play-failed', {what: error.word || (lost ? 'storage' : 'other')});
    if (lost) {
      // The browser has lost what it kept.
      kept = Promise.resolve(null);
      store(games => beta ? games.delete('files') : games.clear()).catch(() => {});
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
$('beta').hidden = !beta;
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

let kept = keptFiles();
$('start').onclick = play;
kept.catch(() => null).then(files => {
  // An installed app begins by itself, like any other.
  if ((installed || asked.has('play')) && !asked.has('left')) return play();
  show(files ? 'Ready to play.' : `The first start loads the original game, ${Math.ceil(end / 1e6)} MB.`);
  $('start').hidden = false;
});
