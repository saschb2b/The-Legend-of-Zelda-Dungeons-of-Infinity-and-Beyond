'use strict';

const $ = id => document.getElementById(id);
const setStatus = text => { $('status').textContent = text; };
const args = new URLSearchParams(location.search);
const device = args.get('download') === 'switch';
const canvas = $('canvas');
const installed = navigator.standalone || matchMedia('(display-mode: standalone)').matches;
let busy = false;
let remembered;

// How far a visitor gets, for ../statistics.js: each start ends with the open game or with a word for what went wrong.
const PROBLEMS = [[/^Download failed/, 'network'], [/^PortMaster/, 'server'], [/game download/i, 'original'], [/patch|installer/i, 'program']];
let began;
function step(name, data) {
  if (name === 'play-start') began = performance.now();
  else if (began === undefined) return;
  else data = {seconds: (performance.now() - began) / 1000, ...data};
  window.tellUmami?.(name, data);
  if (name === 'play-open' || name === 'play-failed') began = undefined;
}

if (device) {
  $('auto').textContent = 'Prepare Switch download';
  $('controls').textContent = 'Extract the download at the root of your SD card. Open Dungeons of Infinity and Beyond with full application memory.';
  $('saves').textContent = 'The download contains your personal copy. Keep it private.';
} else if ('serviceWorker' in navigator) {
  navigator.serviceWorker.register('offline.js').catch(() => {});
}

async function cache(action, file) {
  const db = await new Promise((resolve, reject) => {
    const request = indexedDB.open('doi-beyond-zip', 1);
    request.onupgradeneeded = () => request.result.createObjectStore('games');
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
  try {
    return await new Promise((resolve, reject) => {
      const transaction = db.transaction('games', action === 'get' ? 'readonly' : 'readwrite');
      const store = transaction.objectStore('games');
      const request = action === 'put' ? store.put(file, 'original') : store[action]('original');
      transaction.oncomplete = () => resolve(request.result);
      transaction.onabort = () => reject(transaction.error);
    });
  } finally { db.close(); }
}

function start(files) {
  const savePath = '/doi-beyond-saves';
  function stop(reason, what = 'stopped') {
    step('play-failed', {what});
    browserControls.stop();
    document.body.classList.remove('running');
    canvas.hidden = true;
    setStatus(String(reason) + ' Reload to restart.');
  }
  window.Module = {
    canvas, noInitialRun: true, ...browserControls,
    onGameReady() {
      browserControls.onGameReady();
      step('play-open');
    },
    onAbort: () => stop('The player stopped. Check that WebGL is enabled.'),
    onRuntimeInitialized() {
      const fs = Module.FS;
      fs.mkdir(savePath);
      fs.mount(Module.IDBFS, {autoPersist: true}, savePath);
      fs.syncfs(true, error => {
        if (error) return stop('Could not access saves. Allow browser storage.', 'storage');
        try {
          for (const [name, bytes] of Object.entries(files)) {
            const path = '/game/' + name;
            fs.mkdirTree(path.slice(0, path.lastIndexOf('/')));
            fs.writeFile(path, bytes, {canOwn: true});
          }
          document.body.classList.add('running', 'opening');
          canvas.hidden = false;
          canvas.focus();
          const result = Module.callMain(['/game', '--gles', '--save-dir', savePath]);
          result?.catch?.(stop);
        } catch (error) { stop(error); }
      });
    }
  };
  const script = document.createElement('script');
  script.src = browserPlayer;
  script.onerror = () => stop('Could not load the browser player.', 'program');
  document.head.append(script);
}

async function install(file) {
  const worker = new Worker('install-worker.js');
  try {
    return await new Promise((resolve, reject) => {
      worker.onerror = () => reject(Error('Could not load the installer. Reload the page and try again.'));
      worker.onmessage = ({data}) => {
        if (data.status) setStatus(data.status);
        else if (data.loaded) step('play-loaded');
        else if (data.error) reject(Error(data.error));
        else resolve(data);
      };
      worker.postMessage({file, platform: device ? 'switch' : null,
                          remember: !device && !remembered});
    });
  } finally { worker.terminate(); }
}

async function openGame(file) {
  if (busy) return;
  if (!device) {
    browserControls.enterFullscreen();
    step('play-start', {kept: !!file, app: installed});
  }
  busy = true;
  $('auto').hidden = true;
  try {
    setStatus('Preparing your game…');
    if (!device && !document.querySelector('link[rel=preload][as=script]')) {
      const preload = document.createElement('link');
      preload.rel = 'preload';
      preload.as = 'script';
      preload.href = browserPlayer;
      document.head.append(preload);
    }
    const {files, archive, original} = await install(file);
    if (device) {
      $('save').href = URL.createObjectURL(new Blob([archive], {type:'application/zip'}));
      $('save').download = 'Dungeons of Infinity and Beyond.zip';
      $('save').onclick = () => window.tellUmami?.('download', {from: 'play', platform: 'switch', file: $('save').download});
      $('save').hidden = false;
      setStatus('Your game folder is ready. Keep this copy for personal use.');
    } else {
      // Persist the original for future patches without delaying the first frame.
      if (original) cache('put', original.slice()).catch(() => {});
      setStatus('Starting the player…');
      start(files);
    }
  } catch (error) {
    if (!device) browserControls.stop();
    step('play-failed', {what: PROBLEMS.find(([message]) => message.test(error.message))?.[1] || 'other'});
    busy = false;
    if (remembered && error.message.includes('Game download incomplete')) {
      remembered = null;
      await cache('delete').catch(() => {});
    }
    $('auto').textContent = 'Try again';
    $('auto').hidden = false;
    setStatus(error.message);
  }
}

$('auto').onclick = () => openGame(remembered);
cache('get').then(file => { remembered = file; }).catch(() => {}).finally(() => {
  if (device || args.has('play') || installed) {
    openGame(remembered);
  } else {
    setStatus(remembered ? 'Ready to play.' : 'The first launch downloads about 100 MiB from PortMaster.');
    $('auto').hidden = false;
  }
});
