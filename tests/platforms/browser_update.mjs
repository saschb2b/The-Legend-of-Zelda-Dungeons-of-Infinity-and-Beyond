// Brings a browser from one version of the game to the next, as its player does, and looks whether the saves and the original stay.
//
//   node tests/platforms/browser_update.mjs BEFORE ORIGINAL SAVES OUT SITE [NEXT...]
//
// BEFORE is an older page in play/ or in beta/, SITE the website that platforms/site.py puts together, and NEXT are pages for its
// play/ that platforms/build.py web has made, each of a higher version. ORIGINAL is PortMaster's zeldadoi.port, SAVES a folder savedata with an
// adventure to go on with. The player goes on with it in BEFORE and comes back to SITE, by its home page or by the old address of the beta. Then
// they install each NEXT from the menu of the game. In the end there is no network. What they see is in the pictures in OUT. chrome.mjs says
// what it needs.
import {spawnSync} from 'node:child_process';
import {cpSync, mkdirSync, readdirSync, readFileSync, rmSync, statSync, writeFileSync} from 'node:fs';
import {createServer} from 'node:http';
import {extname, join} from 'node:path';
import {openChrome, wait} from './chrome.mjs';

const [, , before, original, saves, out, website, ...pages] = process.argv;
if (!website) throw new Error('usage: node browser_update.mjs BEFORE ORIGINAL SAVES OUT SITE [NEXT...]');
const site = join(out, 'site'), GAME_SAVES = '/dungeons-of-infinity-and-beyond-saves';
const OLD_SAVES = /data-saves="([^"]+)"/.exec(readFileSync(join(before, 'index.html'), 'utf8'))?.[1] ?? GAME_SAVES, place = OLD_SAVES.includes('beta') ? 'beta' : 'play';
const TYPES = {'.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.png': 'image/png', '.svg': 'image/svg+xml', '.wasm': 'application/wasm',
  '.webmanifest': 'application/manifest+json'};
rmSync(out, {recursive: true, force: true});
mkdirSync(site, {recursive: true});

let network = true;
createServer((request, answer) => {
  if (!network) return request.destroy();
  let path = join(site, decodeURIComponent(new URL(request.url, 'http://localhost').pathname));
  if (path.endsWith('/')) path += 'index.html';
  const there = statSync(path, {throwIfNoEntry: false})?.isFile();
  // Like GitHub's server, which lets a browser keep everything for ten minutes
  answer.writeHead(there ? 200 : 404, {'Content-Type': TYPES[extname(path)] ?? 'application/octet-stream', 'Cache-Control': 'max-age=600'});
  answer.end(there ? readFileSync(path) : '');
}).listen(8131, '127.0.0.1');

let releases = [];
const page = await openChrome([960, 540, 1], original, out, () => releases);
const {evaluate, until, shot, press, tap} = page;
let mistakes = 0;
function check(what, right) {
  console.log(right ? 'ok  ' : 'BAD ', what);
  if (!right) ++mistakes;
}
/** What lies in this folder of the website from now on. */
function publish(from, place) {
  rmSync(join(site, place), {recursive: true, force: true});
  cpSync(from, join(site, place), {recursive: true});
}
/** Opens an address of the website. */
async function open(path) {
  await page.send('Page.navigate', {url: 'about:blank'});
  await wait(2);  // until the last page is really gone. While one is open its files are kept
  const {errorText} = await page.send('Page.navigate', {url: 'http://localhost:8131' + path});
  if (errorText) throw new Error(errorText);
}
const arrive = folder => until(`location.pathname === '/${folder}/' && window.start && !start.hidden`);

// Emscripten's IDBFS has a file in each entry of such a database, under its path.
const database = folder => `new Promise((done, failed) => {
  const open = indexedDB.open('${folder}', 21);
  open.onupgradeneeded = () => open.result.createObjectStore('FILE_DATA').createIndex('timestamp', 'timestamp', {unique: false});
  open.onsuccess = () => done(open.result);
  open.onerror = () => failed(open.error);
})`;
async function putSaves(folder) {
  const files = Object.fromEntries(readdirSync(saves).map(name => [name, readFileSync(join(saves, name)).toString('base64')]));
  await evaluate(`(async () => {
    const database = await ${database(folder)}, store = database.transaction('FILE_DATA', 'readwrite').objectStore('FILE_DATA');
    for (const [name, text] of Object.entries(${JSON.stringify(files)})) {
      store.put({timestamp: new Date(), mode: 0o100666, contents: Uint8Array.from(atob(text), letter => letter.charCodeAt())}, '${folder}/' + name);
    }
    await new Promise(done => { store.transaction.oncomplete = done; });
    database.close();
  })()`);
}
/** What a page has saved goes to OUT under this name, and has to have everything that the player had. */
async function compareSaves(folder, name) {
  const files = await evaluate(`(async () => {
    const database = await ${database(folder)}, store = database.transaction('FILE_DATA').objectStore('FILE_DATA'), files = {};
    await new Promise(done => {
      store.openCursor().onsuccess = ({target: {result: at}}) => {
        if (!at) return done();
        if (at.value.contents) files[at.key.slice(${folder.length + 1})] = btoa(Array.from(at.value.contents, byte => String.fromCharCode(byte)).join(''));
        at.continue();
      };
    });
    database.close();
    return files;
  })()`);
  mkdirSync(join(out, name));
  for (const [file, text] of Object.entries(files)) writeFileSync(join(out, name, file), Buffer.from(text, 'base64'));
  const {status, stdout, stderr} = spawnSync('python3', [join(import.meta.dirname, 'saves.py'), saves, join(out, name)], {encoding: 'utf8'});
  check(`${name}: everything that the player had is there: ${stdout.trim() || stderr}`, status === 0);
}
/** Starts the game and goes through the title into its main menu. */
async function start(name) {
  await tap('start');
  await until(`document.body.classList.contains('playing') && !document.body.classList.contains('opening')`);
  await wait(9), await shot(name + '-title');
  if (await evaluate(`typeof openSound === 'function' && !!window.AudioWorkletNode`)) check(name + ' plays through the worklet', await evaluate('!!Module.sound?.rate'));
  await press('Enter'), await wait(3);
}
/** On into the adventure that the saves have. */
async function play(name) {
  await start(name);
  for (let i = 0; i < 2; ++i) await press('Enter'), await wait(3);
  await wait(6), await shot(name + '-adventure');
}
const says = () => evaluate(`document.getElementById('status').textContent`);
/** What a worker keeps has the hash of its version. */
async function checkStores(from) {
  const stores = await evaluate('caches.keys()');
  check(`only this version is kept: ${stores.join()}`, stores.length === 1 && stores[0].includes(about(from)[0]));
}
const about = from => /data-build="(\w+)".*data-(?:tag|version)="([^"]+)"/s.exec(readFileSync(join(from, 'index.html'), 'utf8')).slice(1);

publish(before, place);
await open(`/${place}/`);
await arrive(place);
await shot('before-page');
check('the first visit has nothing yet', (await says()).startsWith('The first start loads'));
await putSaves(OLD_SAVES);
await play('before');
await compareSaves(OLD_SAVES, 'before');

publish(website, '');
if (place === 'beta') {
  await open('/beta/');
} else {
  await open('/');
  await until(`document.readyState === 'complete'`);
  await wait(2), await shot('home');
  await evaluate(`[...document.links].find(link => link.textContent === 'Play in browser').click()`);
}
await arrive('play');
await shot('game-page');
check('the original that was loaded before is enough', await says() === 'Ready to play.');
await play('game');
await compareSaves(GAME_SAVES, 'game');
await compareSaves(OLD_SAVES, 'before-afterwards');
const workers = await evaluate('navigator.serviceWorker.getRegistrations().then(all => all.map(({scope}) => new URL(scope).pathname).join())');
check(`only the game has a worker: ${workers}`, workers === '/play/');
await open('/play/'), await arrive('play');  // with the second visit goes what the version before has kept
await checkStores(join(website, 'play'));

for (const next of pages) {
  const [hash, version] = about(next);
  await start(version + '-before');
  publish(next, 'play');
  releases = [{tag_name: 'v' + version, name: version, draft: false, prerelease: version.includes('-'), body: 'What is new.', html_url: 'https://github.com/', assets: []}];
  await press('KeyZ'), await wait(4), await shot(version + '-news');
  await press('Enter');
  await until(`document.documentElement.dataset.build === '${hash}' && window.start && !start.hidden`);
  check(`${version}: "Install" in the menu brings the new page, which has the original`, await says() === 'Ready to play.');
  await play(version);
  await compareSaves(GAME_SAVES, version);
  await open('/play/'), await arrive('play');
}
await checkStores(pages.at(-1) ?? join(website, 'play'));

network = false;
await open('/play/'), await arrive('play');
await play('without-network');
await compareSaves(GAME_SAVES, 'without-network');
check('the original was loaded once', page.asked === 2);  // it comes in two halves
console.log(mistakes ? `${mistakes} mistakes` : 'All is well.');
process.exit(mistakes ? 1 : 0);
