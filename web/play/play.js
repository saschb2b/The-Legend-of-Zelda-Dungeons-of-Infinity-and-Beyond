'use strict';

const $ = id => document.getElementById(id);
const setStatus = text => { $('status').textContent = text; };
const exportsByDevice = {
  android: ['Android', 'gmrunner-0.3.1-android.apk', 'Extract Beyond.zip into Internal storage/gmrunner. Enable shared storage in gmRunner, then select Beyond.'],
  ios: ['iPhone and iPad', 'gmrunner-0.3.1-ios.ipa', 'Install the IPA with SideStore or AltStore Classic. In Files, unzip Beyond.zip and copy Beyond into the gmRunner folder on your device.'],
  switch: ['Switch', 'gmrunner.nro', 'Extract Beyond.zip at the root of your SD card. Place gmrunner.nro in switch/gmrunner and launch it with full application memory.']
};
const target = new URLSearchParams(location.search).get('download');
const device = Object.hasOwn(exportsByDevice, target) ? exportsByDevice[target] : null;
const canvas = $('canvas');
let busy = false;
let remembered;

if (device) {
  const [name, file, instructions] = device;
  document.title = document.querySelector('h1').textContent = 'Prepare for ' + name;
  $('intro').textContent = 'Download the original game from PortMaster (100 MiB) and build your game ZIP here. Your files stay on this device.';
  $('auto').textContent = 'Prepare game ZIP';
  $('resume').textContent = 'Use saved download';
  $('cache').hidden = true;
  $('controls').textContent = instructions;
  const runner = document.createElement('a');
  runner.textContent = 'Download gmRunner 0.3.1 for ' + name + ' ↓';
  runner.href = 'https://github.com/KliffDesaix/gmrunner/releases/download/v0.3.1/' + file;
  $('saves').replaceChildren(runner);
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

function showChoice() {
  $('remembered').hidden = busy || !remembered;
  $('import').hidden = busy || !!remembered;
  $('auto').disabled = $('pick').disabled = $('forget').disabled = $('resume').disabled = busy;
}

function start(files) {
  const savePath = '/doi-beyond-saves';
  function stop(reason) {
    document.body.classList.remove('running');
    canvas.hidden = true;
    setStatus(String(reason) + ' Reload to restart.');
  }
  window.Module = {
    canvas, noInitialRun: true,
    onAbort: () => stop('The player stopped. Check that WebGL is enabled.'),
    onRuntimeInitialized() {
      const fs = Module.FS;
      fs.mkdir(savePath);
      fs.mount(Module.IDBFS, {autoPersist: true}, savePath);
      fs.syncfs(true, error => {
        if (error) return stop('Could not access saves. Allow browser storage.');
        try {
          for (const [name, bytes] of Object.entries(files)) {
            const path = '/game/' + name;
            fs.mkdirTree(path.slice(0, path.lastIndexOf('/')));
            fs.writeFile(path, bytes, {canOwn: true});
          }
          document.body.classList.add('running');
          canvas.hidden = false;
          canvas.focus();
          const args = ['/game', '--gles', '--save-dir', savePath];
          if (navigator.maxTouchPoints > 0 || matchMedia('(pointer: coarse)').matches) {
            args.push('--touch-controls');
          }
          Module.callMain(args);
        } catch (error) { stop(error); }
      });
    }
  };
  const script = document.createElement('script');
  script.src = 'player.js';
  script.onerror = () => stop('Could not load the browser player.');
  document.head.append(script);
}

async function openGame(file) {
  if (busy) return;
  busy = true;
  showChoice();
  try {
    if (!file) file = await downloadPort(setStatus);
    const files = await prepare(file, device ? target : null, setStatus);
    if (device) {
      setStatus('Building your ZIP…');
      await new Promise(resolve => setTimeout(resolve, 30));
      const data = exportZip(files, target);
      $('save').href = URL.createObjectURL(new Blob([data], {type:'application/zip'}));
      $('save').download = 'Beyond.zip';
      $('save').hidden = false;
      setStatus('Your game folder is ready. Keep this copy for personal use.');
    } else {
      if (!remembered && $('remember').checked) {
        try { await cache('put', file.slice()); } catch { /* Optional, saves use separate storage. */ }
      }
      setStatus('Starting the player…');
      start(files);
    }
  } catch (error) {
    busy = false;
    showChoice();
    if (!remembered) $('manual').open = true;
    setStatus(error instanceof TypeError ? 'Download failed. Check your connection or use the original ZIP.' : error.message);
  }
}

$('auto').onclick = () => openGame();
$('pick').onclick = () => $('zip').click();
$('zip').onchange = () => {
  if ($('zip').files.length) openGame($('zip').files[0]);
  $('zip').value = '';
};
$('drop').ondragover = event => {
  event.preventDefault();
  $('drop').classList.add('over');
};
$('drop').ondragleave = () => $('drop').classList.remove('over');
$('drop').ondrop = event => {
  event.preventDefault();
  $('drop').classList.remove('over');
  if (event.dataTransfer.files.length) openGame(event.dataTransfer.files[0]);
};
$('resume').onclick = () => openGame(remembered);
$('forget').onclick = async () => {
  try {
    await cache('delete');
    remembered = null;
    showChoice();
    setStatus('Removed the download. Your saves are unchanged.');
  } catch { setStatus('Could not remove the download. Check your browser storage settings.'); }
};
cache('get').then(file => { remembered = file; }).catch(() => {
  $('cache').hidden = true;
  $('remember').checked = false;
}).finally(() => {
  setStatus(remembered ? 'Your game is ready on this device.' : '');
  showChoice();
});
