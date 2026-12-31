'use strict';

// The page brings the original game from PortMaster into this browser and starts the program (engine/). Everything after that,
// the buttons on a touch screen too, is drawn by the program itself.

const $ = id => document.getElementById(id);
const ours = name => name + '?' + document.documentElement.dataset.build;
const asked = new URLSearchParams(location.search);
const options = asked.getAll('option').filter(option => ['--time', '--mute'].includes(option));  // of the program
const SAVES = '/dungeons-of-infinity-and-beyond-saves';
const installed = navigator.standalone || matchMedia('(display-mode: standalone), (display-mode: fullscreen)').matches;
const end = Math.max(...Object.values(ORIGINAL.files).map(([start, size]) => start + size));

// The words of the page come from game/text. The build puts them into words.js, for every language. What one lacks is English.
let language = 'en';
const say = (key, values = {}) => (WORDS[language][key] ?? WORDS.en[key]).replace(/{(\w+)}/g, (gap, name) => values[name]);

/** The page speaks the first of these languages that we have: es for es-MX, and pt-BR for pt-PT. The game chooses in the same way (engine/language/choice.h). */
function speak(wanted) {
  const there = Object.keys(WORDS);
  function nearest(name) {
    const whole = name.toLowerCase().split(/[.@]/)[0].replaceAll('_', '-');
    const [base, ...tags] = whole.split('-');
    const exact = there.find(one => one.toLowerCase() === whole);
    if (exact) return exact;
    if (base === 'zh') {
      const traditional = tags.includes('hant') || (!tags.includes('hans') && tags.some(tag => ['tw', 'hk', 'mo'].includes(tag)));
      const script = traditional ? 'zh-Hant' : 'zh-Hans';
      if (there.includes(script)) return script;
    }
    return there.find(one => one === base) ?? there.find(one => one.toLowerCase().split('-')[0] === base);
  }
  language = wanted.map(nearest).find(Boolean) ?? 'en';
  document.documentElement.lang = language;
  document.documentElement.dir = language === 'he' ? 'rtl' : 'ltr';
  for (const element of document.querySelectorAll('[data-say]')) element.textContent = say(element.dataset.say);
}
speak(navigator.languages ?? [navigator.language]);

/** Something that the player can do something about: a text for them, and one word for the statistics. */
class Problem extends Error {
  constructor(text, word) {
    super(say(text));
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
  const fits = table => Object.entries(table).every(([name, [, size]]) => files[name]?.size === size);
  return files && (fits(ORIGINAL.files) || (ORIGINAL.second && fits(secondTable(ORIGINAL.second)))) ? files : null;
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

// Keep only the intersections with the files in the table. Copy the small pieces so that a
// reference to a view cannot keep the rest of the response in memory.
function collect(chunks, table, at, bytes) {
  for (const [name, [start, size]] of Object.entries(table)) {
    const from = Math.max(start, at), to = Math.min(start + size, at + bytes.length);
    if (from < to) (chunks[name] ??= []).push(bytes.slice(from - at, to - at));
  }
}

const halves = [1, 2].map(number => ({
  address: ORIGINAL.address + '00' + number, chunks: {}, have: 0, at: (number - 1) * ORIGINAL.half,
  size: Math.min(end - (number - 1) * ORIGINAL.half, ORIGINAL.half)
}));

function secondTable(second) {
  return Object.fromEntries(Object.entries(ORIGINAL.files).map(([name, [, size, hash]], i) =>
    [name, [second.starts[i], ...(name === 'game.droid' ? second.game : [size, hash])]]));
}

// Whoever sends less than so many bytes in so many milliseconds would never come to an end.
const LEAST = 4096, PATIENCE = 30000;
// So many seconds the page waits for a server that is busy. It counts what one address asks for, and a school or a train may have one for everybody.
const LONGEST = 120;

/** The server has no time at the moment. Some say for how many seconds. */
class Busy extends Error {
  constructor(answer) {
    super(answer.status);
    this.seconds = Number(answer.headers.get('Retry-After')) || 0;
  }
}

/** Loads one half. What has arrived stays when the connection breaks, also for the next try. */
async function load(half, progress, ended) {
  for (let failures = 0, tries = 0, waited = 0; half.have < half.size && !ended.aborted;) {
    const before = half.have;
    try {
      await read(half, progress, ended);
    } catch (error) {
      if (error instanceof Problem || ended.aborted) throw error;
      if (half.have >= before + LEAST) failures = tries = waited = 0;
      const busy = error instanceof Busy;
      const pause = busy ? Math.max(error.seconds, Math.min(30, 2 ** ++tries)) : ++failures;
      if (busy) waited += pause;
      if (waited > LONGEST) throw new Problem('browser.too_busy', 'server');
      if (failures > 3) throw new Problem('browser.broke_off', 'network');
      if (busy) progress(say('browser.busy'));
      await new Promise(resolve => { setTimeout(resolve, 1000 * pause), ended.addEventListener('abort', resolve); });
      // Not every browser lets a page ask for the rest of a file. Then it has to begin again.
      if (!busy && !ended.aborted && before && half.have === before && await answers(half.address)) half.chunks = {}, half.have = 0;
    }
  }
}

async function read(half, progress, ended) {
  const stop = new AbortController();
  ended.addEventListener('abort', () => stop.abort());
  let before = half.have;
  const watch = setInterval(() => half.have < before + LEAST ? stop.abort() : before = half.have, PATIENCE);
  try {
    const headers = half.have ? {Range: `bytes=${half.have}-`} : {};
    const response = await fetch(half.address, {credentials: 'omit', signal: stop.signal, headers});
    if (response.status === 429 || response.status >= 500) throw new Busy(response);
    if (!response.ok) throw new Problem('browser.no_answer', 'server');
    if (response.status !== 206) half.chunks = {}, half.have = before = 0;
    const reader = response.body.getReader();
    while (half.have < half.size) {
      const {value, done} = await reader.read();
      if (done) throw new Error('broken off');
      collect(half.chunks, ORIGINAL.files, half.at + half.have, value);
      half.have += value.length;
      progress();
    }
  } finally {
    clearInterval(watch);
    stop.abort();
  }
}

function answers(address) {
  const stop = new AbortController();
  setTimeout(() => stop.abort(), PATIENCE);
  return fetch(address, {method: 'HEAD', credentials: 'omit', signal: stop.signal}).then(response => response.ok, () => false);
}

async function firstPackage() {
  const progress = text => {
    const have = halves.reduce((sum, half) => sum + Math.min(half.have, half.size), 0);
    show(text || say('browser.loading', {loaded: Math.floor(have / 1e6), all: Math.ceil(end / 1e6)}), have / end);
  };
  progress();
  const stop = new AbortController(), loads = halves.map(half => load(half, progress, stop.signal));
  try {
    await Promise.all(loads);
  } finally {
    stop.abort();
    await Promise.allSettled(loads);  // or the other half would go on behind the next try
  }
  const groups = halves.map(half => half.chunks);
  for (const half of halves) half.chunks = {}, half.have = 0;
  return checked(ORIGINAL.files, groups);
}

async function checked(table, groups) {
  const files = {};
  for (const [name, [, size, sha256]] of Object.entries(table)) {
    files[name] = new Blob(groups.flatMap(group => group[name] || []));
    if (files[name].size !== size) throw new Problem('browser.wrong_file', 'original');
    const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', await files[name].arrayBuffer()));
    if (Array.from(hash, byte => byte.toString(16).padStart(2, '0')).join('') !== sha256) {
      throw new Problem('browser.wrong_file', 'original');
    }
  }
  return files;
}

// Feed the gzip reader as bytes arrive. Once every file has passed, cancel the rest of the
// download. The checksums cover all the bytes that will go to the game.
async function secondPackage(second) {
  const table = secondTable(second), chunks = {}, stop = new AbortController();
  const last = Math.max(...Object.values(table).map(([at, size]) => at + size));
  let have = 0, before = 0, at = 0;
  const watch = setInterval(() => have < before + LEAST ? stop.abort() : before = have, PATIENCE);
  try {
    const response = await fetch(second.address, {credentials: 'omit', signal: stop.signal});
    if (!response.ok) throw new Problem('browser.no_answer', 'server');
    const count = new TransformStream({transform(bytes, controller) {
      have += bytes.length;
      if (have > second.size) throw new Problem('browser.wrong_file', 'original');
      show(say('browser.loading', {loaded: Math.floor(have / 1e6), all: Math.ceil(second.size / 1e6)}), have / second.size);
      controller.enqueue(bytes);
    }});
    const reader = response.body.pipeThrough(count).pipeThrough(new DecompressionStream('gzip')).getReader();
    while (at < last) {
      const {value, done} = await reader.read();
      if (done) break;
      collect(chunks, table, at, value);
      at += value.length;
    }
    await reader.cancel();
    return checked(table, [chunks]);
  } finally {
    clearInterval(watch);
    stop.abort();
  }
}

async function download() {
  try {
    return await firstPackage();
  } catch (error) {
    if (!ORIGINAL.second) throw error;
    for (const half of halves) half.chunks = {}, half.have = 0;
    try {
      return await secondPackage(ORIGINAL.second);
    } catch {
      throw new Problem('browser.missing_game', 'original');
    }
  }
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
  const [, packed] = /\[UserData\][^[]*?\sdata="([^"]+)"/.exec(new TextDecoder().decode(users?.contents)) ?? [];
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
const lines = [];
const program = new Promise((resolve, reject) => {
  const write = text => { console.log(text); lines.push(text); lines.splice(0, lines.length - 200); };
  window.Module = {
    canvas: $('canvas'), noInitialRun: true, print: write, printErr: write,
    locateFile: ours,
    onRuntimeInitialized: () => resolve(window.Module),
    onAbort: () => finished(1),
    onExit: finished,
    onOpened: opened,
    onUnsaved: (value, file) => { unsaved = value, floor = file; },
    onInGame: value => { document.body.classList.toggle('in-game', value); }
  };
  const script = document.createElement('script');
  script.src = ours('beyond.js');
  script.onerror = () => reject(new Problem('browser.no_program', 'program'));
  document.head.append(script);
});
const pack = fetch(ours('beyond.pack')).then(answer => answer.ok ? answer.arrayBuffer() : Promise.reject()).catch(() => { throw new Problem('browser.no_program', 'program'); });
for (const part of [program, pack]) part.catch(() => {});  // play() tells the player

/** The program is there while the original game is still on its way, and uses the time: it finds out how fast this computer draws, and translates its
 * shaders (engine/app/head_start.h). It looks at `isLoading` before every picture, and has the canvas behind the page. */
let loading = false, early = false, ended = false;
const waits = () => early && !document.body.classList.contains('playing');
async function comeEarly() {
  const {FS, callMain} = await program, contents = new Uint8Array(await pack);
  await giveUpFloor();
  if (early || !loading) return;  // This is another try, or the original was quicker.
  early = window.Module.isLoading = true;
  document.body.classList.add('early');
  // The program takes all keys that reach it. Until the game is there they belong to the page, which has listened to them for longer.
  for (const name of ['keydown', 'keyup', 'keypress']) addEventListener(name, event => { if (waits()) event.stopImmediatePropagation(); });
  FS.writeFile('/beyond.pack', contents, {canOwn: true});
  callMain([...options, '--title-stood', '--saves', SAVES, '/game']);
}

// Read the device while it plays. By the time the program exits SDL has closed its context.
let soundReport = '', measureSound;
function noteSound() {
  const worklet = window.Module.sound?.rate;
  const context = worklet ? window.Module.sound.context : window.Module.SDL2?.audioContext;
  if (!context) return;
  const ms = seconds => Number.isFinite(seconds) ? (seconds * 1000).toFixed(2) + ' ms' : 'unknown';
  soundReport = `Sound: ${worklet ? 'AudioWorklet' : 'SDL'}, ${context.sampleRate} Hz, baseLatency ${ms(context.baseLatency)}, outputLatency ${ms(context.outputLatency)}`;
}

/** The program calls this when the first pictures of the game are on the screen. */
function opened() {
  if (options.includes('--time')) {
    noteSound();
    measureSound = setInterval(noteSound, 5000);
  }
  step('play-open');
  document.body.classList.remove('opening');
}

function finished(code) {
  clearInterval(measureSound);
  window.Module.sound?.close();
  if (waits()) ended = true;
  if (!document.body.classList.contains('playing')) return;
  unsaved = false;
  // The player has left the game. An installed app would begin it again.
  if (!code && !options.length) return location.replace(location.pathname + '?left');
  if (code) step('play-failed', {what: 'stopped'});
  leaveGame();
  document.body.classList.remove('playing', 'opening', 'in-game');
  $('said').hidden = !options.length;
  $('said').textContent = (soundReport ? [...lines, soundReport] : lines).join('\n');
  $('said').scrollTop = $('said').scrollHeight;  // the last lines say how fast it was
  show(code ? say('browser.stopped') + ' ' + (lines.at(-1) || '') : say('browser.ended'));
}

// In the middle of an adventure the browser asks before the page goes: CTRL is the sword and W a step, and both together close it. The program says
// when that is.
let unsaved = false;
addEventListener('beforeunload', event => {
  // SDL would end the program as soon as the player leaves the page, and finished() would then take them elsewhere.
  event.stopImmediatePropagation();
  if (unsaved) event.preventDefault(), event.returnValue = true;  // older browsers only know the second
  answered = unsaved && navigator.userActivation?.hasBeenActive !== false;  // nobody is asked who has never touched the page, only a controller
}, true);

// Whoever says yes to that gives up the floor, as in the menu of the game (NovaStairs.gml): its file goes. The page has no time for the database any more,
// so the next start does it. Whoever stays goes on playing, and a page that ends without that question, as on a phone, takes nothing away.
let floor = '', answered = false;
const LEFT = SAVES + '-left';
const mark = name => { try { name ? localStorage.setItem(LEFT, name) : localStorage.removeItem(LEFT); } catch { /* then it stays */ } };
addEventListener('pagehide', () => { if (answered && floor) mark(floor); });
addEventListener('pageshow', event => { if (event.persisted) mark(''); });  // some browsers bring the game back as it was
for (const name of ['pointerdown', 'keydown']) addEventListener(name, () => { answered = false; }, true);
async function giveUpFloor() {
  try {
    const name = localStorage.getItem(LEFT), database = name && await existing(SAVES);
    if (database) await store(saved => saved.delete(SAVES + '/' + name), database, 'FILE_DATA');
    mark('');
  } catch (error) {
    console.error(error);
  }
}

// Of two tabs that play each would put its saves over those of the other. So the game belongs to one of them, until that is closed or
// another one takes it: a phone keeps a tab that sleeps for days.
let leaveGame = () => {};
/** False if another tab plays. Older browsers cannot tell. */
function haveGame(take) {
  if (!navigator.locks) return true;
  const waiting = new AbortController();
  const timer = setTimeout(() => waiting.abort(), 1000);  // the page that was here before may need a moment to go
  let have = false;
  return new Promise(resolve => navigator.locks.request(SAVES, take ? {steal: true} : {signal: waiting.signal}, () => {
    clearTimeout(timer);
    have = true, resolve(true);
    return new Promise(leave => { leaveGame = leave; });
  }).catch(error => have ? gameTaken() : resolve(error.name !== 'AbortError')));
}

/** From now on nothing that is still under way here may reach the saves. The page begins anew without asking, which ends the program and its sound. */
function gameTaken() {
  program.then(({FS}) => { FS.syncfs = () => {}; }, () => {});
  window.Module.onUnsaved = () => {};
  unsaved = false;
  location.replace(location.pathname + '?elsewhere');
}

/** The original has to come. From now on the page looks like the title of the game, which begins with the name that stands here (NovaTitle_LogoPlace). */
function goOver() {
  const place = () => {
    const {innerWidth: wide, innerHeight: high} = window, slim = high / wide;
    const between = (from, to, part) => from + (to - from) * Math.min(1, Math.max(0, part));
    root.style.setProperty('--name-wide', Math.min(high * between(.66, .72, (slim - .75) / .375), wide * .9) + 'px');
    root.style.setProperty('--name-y', high * between(.016, .085, (slim - .8) / .8) + 'px');
  };
  place();
  addEventListener('resize', place);
  document.querySelector('main').classList.add('goes');
}

/** What the button of the page does now. Enter presses it, too. */
function offer(text, action) {
  $('start').textContent = say(text);
  $('start').onclick = action;
  $('start').hidden = false;
}
addEventListener('keydown', event => {
  if (event.key === 'Enter' && !event.repeat && event.target === document.body && !$('start').hidden) $('start').click();
});

/** For the button of someone who plays already, a controller does as well. The first start needs a tap or a key, or there is no sound. */
function offerAgain(text, action) {
  offer(text, action);
  const pressed = () => Array.from(navigator.getGamepads?.() ?? []).some(pad => pad?.buttons.some(button => button.pressed));
  let before = true;
  (function look() {
    if ($('start').hidden) return;
    const now = pressed();
    if (now && !before && document.hasFocus()) return $('start').click();
    before = now;
    requestAnimationFrame(look);
  })();
}

async function play(take = false) {
  $('start').hidden = true;
  const sound = options.includes('--mute') || typeof openSound !== 'function' ? null : openSound(ours);
  if (matchMedia('(pointer: coarse)').matches && !installed) fullScreen(true);
  if (!await haveGame(take)) {
    sound?.close();
    fullScreen(false);
    show(say('browser.open_already'));
    return offerAgain('browser.play_here', () => play(true));
  }
  let files = await there.catch(() => null);
  const first = !files;
  step('play-start', {kept: !first, app: installed});
  try {
    if (!document.createElement('canvas').getContext('webgl')) {
      throw new Problem('browser.no_webgl', 'webgl');
    }
    if (first) {
      goOver();
      loading = true;
      // Before it runs the game starts without that, too, or the page says then why it does not.
      comeEarly().catch(error => { console.error(error); ended = early; });
      files = await download().finally(() => { loading = false; });
      step('play-loaded');
      const kept = store(games => games.put(files, 'files')).catch(() => {});
      if (ended) {
        await kept;  // so that the next visit does not load it again
        throw new Problem('browser.stopped', 'stopped');
      }
    }
    show(say('browser.opens'));
    const {FS, callMain} = await program;
    await bringSaves().catch(console.error);  // the game starts without them, too
    if (!early) await giveUpFloor();
    // A previous visit may have kept the two large level files. The pack now supplies them.
    for (const name of Object.keys(ORIGINAL.files)) {
      const file = files[name];
      const path = '/game/' + name;
      FS.mkdirTree(path.slice(0, path.lastIndexOf('/')));
      FS.writeFile(path, new Uint8Array(await file.arrayBuffer()), {canOwn: true});
    }
    if (!early) FS.writeFile('/beyond.pack', new Uint8Array(await pack), {canOwn: true});
    document.body.classList.add('playing', 'opening');
    document.body.classList.remove('early');
    $('canvas').focus();
    stayAwake();
    // The message has to be on the screen before the program begins to read.
    await new Promise(resolve => requestAnimationFrame(() => setTimeout(resolve)));
    window.Module.sound = sound ? await sound.start() : null;
    if (early) window.Module.isLoading = false;
    else callMain([...options, ...(first ? ['--title-stood'] : []), '--saves', SAVES, '/game']);
  } catch (error) {
    console.error(error);
    fullScreen(false);
    sound?.close();
    const lost = error.name === 'NotReadableError' || error.name === 'NotFoundError';
    step('play-failed', {what: error.word || (lost ? 'storage' : 'other')});
    if (lost) {
      // The browser has lost what it kept.
      there = Promise.resolve(null);
      store(games => games.clear()).catch(() => {});
    }
    leaveGame();
    show(error instanceof Problem ? error.message : say('browser.other_trouble', {reason: error.message}));
    offerAgain('browser.try_again', () => ended ? location.reload() : play());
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
  $('screen').title = say(whole() ? 'browser.leaves_full_screen' : 'browser.full_screen');
  $('screen').setAttribute('aria-pressed', String(!!whole()));
  // CTRL with W reaches the game there, in Chrome and Edge. So does ESC, if a page asks for it, and whoever holds it down leaves the full screen.
  if (whole()) navigator.keyboard?.lock?.(['Escape']).catch(() => {});
}
const wholeScreen = document.fullscreenEnabled || document.webkitFullscreenEnabled;
$('screen').hidden = installed || !wholeScreen;
$('home').hidden = navigator.standalone !== false || wholeScreen;  // an iPhone gives the whole screen only to apps
$('screen').onclick = () => { fullScreen(!whole()); $('canvas').focus(); };
document.addEventListener('fullscreenchange', screenChanged);
document.addEventListener('webkitfullscreenchange', screenChanged);
// The browser's own full screen would not give the game its keys.
addEventListener('keydown', event => {
  if (event.key !== 'F11' || event.repeat || !wholeScreen || !document.body.classList.contains('playing')) return;
  event.preventDefault();
  fullScreen(!whole());
});
screenChanged();

/** Someone with a controller does not touch the screen, so a phone would switch it off. */
function stayAwake() {
  const ask = () => { if (!document.hidden) navigator.wakeLock?.request('screen').catch(() => {}); };
  document.addEventListener('visibilitychange', ask);
  ask();
}

// On a phone the canvas can settle after the last resize event. SDL measures it in that event and owns its pixel size.
function followCanvas(canvas) {
  // On the iPhone's Home Screen the fixed viewport can already be right while 100dvh still leaves a strip below.
  if (navigator.standalone) canvas.style.height = '100%';
  const fit = () => {
    if (document.hidden || !canvas.hasAttribute('width')) return;  // SDL sets the width when it opens the window
    const {width, height} = canvas.getBoundingClientRect();
    const density = Math.fround(devicePixelRatio);  // SDL stores it as a float, which can put a fractional scale one pixel lower
    const pixels = length => Math.floor(length * density);
    if (width && height && (canvas.width !== pixels(width) || canvas.height !== pixels(height))) dispatchEvent(new Event('resize'));
  };
  // A normal resize reaches SDL before the next frame, even where this observer runs first.
  const check = () => requestAnimationFrame(fit);
  if (window.ResizeObserver) new ResizeObserver(check).observe(canvas);
  document.addEventListener('visibilitychange', check);
  addEventListener('pageshow', check);
}
followCanvas($('canvas'));
$('canvas').addEventListener('contextmenu', event => event.preventDefault());
navigator.serviceWorker?.register('offline.js').catch(() => {});
if (installed) navigator.storage?.persist?.().catch(() => {});

/** Whoever has chosen a language in the game finds it here, too. */
async function chosenLanguage() {
  const [settings] = (await savedFiles(SAVES)).find(([, path]) => path === SAVES + '/options.ini') ?? [];
  const [, name] = /^Language="?([\w-]+)/m.exec(new TextDecoder().decode(settings?.contents)) ?? [];
  if (name) speak([name]), screenChanged();
}

let there = keptFiles();
Promise.all([there.catch(() => null), chosenLanguage().catch(console.error)]).then(([files]) => {
  if (asked.has('elsewhere')) {
    history.replaceState(null, '', location.pathname);  // whoever loads the page again wants to play
    show(say('browser.elsewhere'));
    return offerAgain('browser.load_again', () => play());
  }
  // An installed app begins by itself, like any other.
  if ((installed || asked.has('play')) && !asked.has('left')) return play();
  show(files ? say('browser.ready') : say('browser.first_start', {all: Math.ceil(end / 1e6)}));
  offer('browser.start', () => play());
});
