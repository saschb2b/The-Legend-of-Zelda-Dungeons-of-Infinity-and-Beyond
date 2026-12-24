// Brings a browser with the published version 2.2.4 up to date, as its player does, and looks whether the saves and the original stay.
//
//   node tests/platforms/browser_update.mjs OLD NEW ORIGINAL SAVES OUT BETA...
//
// OLD is a copy of the website with that version in play/, NEW the page that platforms/build.py web makes, and each BETA one of web-beta.
// ORIGINAL is PortMaster's zeldadoi.port, SAVES a folder with saves of the old version and an adventure to go on with. The old version is
// played, then the betas beside it, one after the other, and then the new version lies at the address of the old one. Then there is no
// network. What a player sees is in the pictures in OUT. chrome.mjs says what it needs.
import {spawnSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {cpSync, mkdirSync, readdirSync, readFileSync, rmSync, statSync, writeFileSync} from 'node:fs';
import {createServer} from 'node:http';
import {dirname, extname, join} from 'node:path';
import {openChrome, wait} from './chrome.mjs';

const [, , old, now, original, saves, out, ...betas] = process.argv;
if (!betas.length) throw new Error('usage: node browser_update.mjs OLD NEW ORIGINAL SAVES OUT BETA...');
const BETA_SAVES = '/doi-beyond-beta-saves', site = join(out, 'site'), sha256 = data => createHash('sha256').update(data).digest('hex');
const TYPES = {'.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.svg': 'image/svg+xml', '.png': 'image/png',
  '.wasm': 'application/wasm', '.webmanifest': 'application/manifest+json'};
rmSync(out, {recursive: true, force: true});
mkdirSync(out, {recursive: true});
cpSync(old, site, {recursive: true});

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

const page = await openChrome([960, 540, 1], original, out);
const {evaluate, until, shot, press, tap} = page;
let mistakes = 0;
function check(what, right) {
  console.log(right ? 'ok  ' : 'BAD ', what);
  if (!right) ++mistakes;
}
const becomes = async (what, condition) => check(what, await until(condition).then(() => true, () => false));
async function visit(place = 'play') {
  await page.send('Page.navigate', {url: 'about:blank'});
  await wait(2);  // until the last page is really gone. While one is open its files are kept
  const {errorText} = await page.send('Page.navigate', {url: `http://localhost:8131/${place}/`});
  if (errorText) throw new Error(errorText);
  await until(`location.pathname === '/${place}/' && document.readyState === 'complete'`);
}

// Emscripten's IDBFS has a file in each entry of such a database, under its path. Both versions read and write the same one.
const database = folder => `new Promise((done, failed) => {
  const open = indexedDB.open('${folder}', 21);
  open.onupgradeneeded = () => open.result.createObjectStore('FILE_DATA').createIndex('timestamp', 'timestamp', {unique: false});
  open.onsuccess = () => done(open.result);
  open.onerror = () => failed(open.error);
})`;
async function putSaves() {
  const files = Object.fromEntries(readdirSync(saves).filter(name => !name.endsWith('.png'))
    .map(name => [name, readFileSync(join(saves, name)).toString('base64')]));
  await evaluate(`(async () => {
    const database = await ${database('/doi-beyond-saves')}, store = database.transaction('FILE_DATA', 'readwrite').objectStore('FILE_DATA');
    for (const [name, text] of Object.entries(${JSON.stringify(files)})) {
      store.put({timestamp: new Date(), mode: 0o100666, contents: Uint8Array.from(atob(text), letter => letter.charCodeAt())}, '/doi-beyond-saves/' + name);
    }
    await new Promise(done => { store.transaction.oncomplete = done; });
    database.close();
  })()`);
}
/** Their hashes. With a name they also lie in OUT under it. */
async function readSaves(name, folder = '/doi-beyond-saves') {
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
  if (name) mkdirSync(join(out, name));
  return Object.fromEntries(Object.entries(files).map(([file, text]) => {
    const bytes = Buffer.from(text, 'base64');
    if (name) writeFileSync(join(out, name, file), bytes);
    return [file, sha256(bytes)];
  }));
}
const stores = () => evaluate(`caches.keys().then(names => names.filter(name => name.startsWith('doi-beyond-')))`);
/** Starts the new version from its page. */
async function start() {
  await tap('start');
  await until(`document.body.classList.contains('playing') && !document.body.classList.contains('opening')`);
}
/** Whether everything that the players had in the one folder is in the other. */
function compare(one, two) {
  const {status, stdout, stderr} = spawnSync('python3', [join(dirname(process.argv[1]), 'saves.py'), join(out, one), join(out, two)], {encoding: 'utf8'});
  check(`everything that the players had is there: ${stdout.trim() || stderr}`, status === 0);
}
/** Through the title and the menu into the adventure that the saves have. */
async function goOn(name) {
  await wait(9), await shot(name + '-title');
  for (let i = 0; i < 3; ++i) await press('Enter'), await wait(3);
  await wait(6), await shot(name + '-adventure');
}

await visit();
await putSaves();
await visit();
await until(`!document.getElementById('auto').hidden`);
await shot('1-old-page');
await tap('auto');
await until(`document.body.classList.contains('running')`);
await goOn('2-old');
const before = await readSaves('saves-old');
check(`the old version has read and written the saves (${Object.keys(before).join(', ')})`, before.Users && before.Users !== sha256(readFileSync(join(saves, 'Users'))));
const [kept] = await stores();

const asked = page.asked, build = `document.documentElement.dataset.build`;
let had;
for (const [number, beta] of betas.entries()) {
  const name = `3-beta-${number + 1}`;
  rmSync(join(site, 'beta'), {recursive: true, force: true});
  cpSync(beta, join(site, 'beta'), {recursive: true});
  // The game asks its player to reload the page. Others come back later
  await (number === 1 ? page.send('Page.reload') : visit('beta'));
  await until(`!document.getElementById('start').hidden`);
  await shot(name + '-page');
  check(`${name}: ${number === 1 ? 'reloading the page' : 'the next visit'} shows it`, readFileSync(join(beta, 'index.html'), 'utf8').includes(await evaluate(build)));
  check(`${name}: the original that is there is enough`, await evaluate(`document.getElementById('status').textContent`) === 'Ready to play.');
  if (had) check(`${name}: the saves are those of the beta before`, JSON.stringify(await readSaves('', BETA_SAVES)) === JSON.stringify(had));
  await start();
  await goOn(name);
  had = await readSaves('saves-' + name, BETA_SAVES);
  compare('saves-old', 'saves-' + name);
}
check('the betas leave the saves of the old version alone', JSON.stringify(await readSaves()) === JSON.stringify(before));

rmSync(join(site, 'play'), {recursive: true});
cpSync(now, join(site, 'play'), {recursive: true});
await visit();
check('the next visit still shows the old page, which its worker has kept', await evaluate(`!!document.getElementById('auto')`));
await until(`caches.keys().then(names => names.some(name => name.startsWith('doi-beyond-') && name !== '${kept}'))`);
await until(`navigator.serviceWorker.getRegistration().then(worker => !worker.installing && !worker.waiting)`);
await wait(1);
await until(`!document.getElementById('auto').hidden`);
await tap('auto');
await becomes('the old page finds the rest of its files, although the website has them no more', `document.body.classList.contains('running')`);
await wait(15), await shot('4-old-page-beside-the-new-version');

await visit();
check('the visit after it shows the new page', await evaluate(`!document.getElementById('auto')`));
await until(`!document.getElementById('start').hidden`);
await shot('5-new-page');
check('the original of the old version is enough', await evaluate(`document.getElementById('status').textContent`) === 'Ready to play.');
check('the saves are the same', JSON.stringify(await readSaves()) === JSON.stringify(before));
await start();
await goOn('6-new');
check('nothing was loaded from PortMaster', page.asked === asked);

network = false;
for (const place of ['beta', 'play']) await visit(place), await until(`!document.getElementById('start').hidden`);
check('only what the beta and the new version need is kept', (await stores()).length === 2 && !(await stores()).includes(kept));
await start();
await goOn('7-without-network');
const after = await readSaves('saves-new');
check('all saves of the old version are still there', Object.keys(before).every(name => after[name]));
compare('saves-old', 'saves-new');
console.log(mistakes ? `${mistakes} mistakes` : 'All is well.');
process.exit(mistakes ? 1 : 0);
