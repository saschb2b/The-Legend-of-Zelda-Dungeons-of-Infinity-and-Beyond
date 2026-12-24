// Lets the website make its download for the Switch, in Chrome without a window, and looks whether all of it is there.
//
//   node tests/platforms/switch.mjs SITE ORIGINAL OUT
//
// SITE is the folder that platforms/site.py makes. ORIGINAL is PortMaster's zeldadoi.port, or - to load it from there. Leaves a picture in
// OUT. chrome.mjs says what it needs.
import {spawn} from 'node:child_process';
import {mkdirSync} from 'node:fs';
import {join} from 'node:path';
import {atEnd, openChrome} from './chrome.mjs';

const [, , site, original, out] = process.argv;
if (!out) throw new Error('usage: node switch.mjs SITE ORIGINAL OUT');
mkdirSync(out, {recursive: true});
const server = spawn('python3', [join(import.meta.dirname, '../../platforms/serve.py'), site, '--port', '8130'], {stdio: 'inherit'});
atEnd(() => server.kill());
const {send, evaluate, until, shot} = await openChrome([960, 720, 1], original, out);

await send('Page.navigate', {url: 'http://localhost:8130/play/?download=switch'});
await until(`!save.hidden || (auto.textContent === 'Try again' && !auto.hidden)`);
await shot('switch');
if (await evaluate('save.hidden')) throw new Error(await evaluate(`document.getElementById('status').textContent`));
const {name, files, missing} = await evaluate(`(async () => {
  const files = {}, archive = new Uint8Array(await (await fetch(save.href)).arrayBuffer());
  await new Promise(done => document.head.append(Object.assign(document.createElement('script'), {src: 'fflate.js', onload: done})));
  fflate.unzipSync(archive, {filter({name, originalSize}) { files[name] = originalSize; }});
  const missing = performance.getEntries().filter(entry => entry.responseStatus >= 400).map(entry => entry.name);
  return {name: save.download, files, missing};
})()`);
for (const file of ['switch/Dungeons of Infinity and Beyond/Beyond.nro', 'switch/gmrunner/games/Beyond/data.win']) {
  if (!files[file]) throw new Error('there is no ' + file);
  console.log(`${name} has ${file} with ${files[file]} bytes`);
}
if (missing.length) throw new Error('the page asked in vain for ' + missing);
process.exit();
