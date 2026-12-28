// The home page as it is online: every system has its own file behind the button, that file is there, and so is everything else that the page names.
//
//   node tests/platforms/website.mjs ADDRESS OUT
//
// chrome.mjs says what it needs. It counts for nobody: Umami is out of reach from there.
import {mkdirSync} from 'node:fs';
import {openChrome, wait} from './chrome.mjs';

const [, , address, out] = process.argv;
if (!out) throw new Error('usage: node website.mjs ADDRESS OUT');
const FILES = {portmaster: 'PortMaster.zip', android: 'Android.apk', windows: 'Windows-Setup.exe', macos: 'macOS.dmg', linux: 'Linux.AppImage', deck: 'Linux.AppImage',
  switch: 'Switch.nro', ios: 'altstore.json'};
mkdirSync(out, {recursive: true});
const {send, evaluate, until, shot} = await openChrome([1280, 800, 1], '-', out);
await send('Page.navigate', {url: address});
await until(`document.readyState === 'complete' && document.querySelector('#get')`);
await wait(3);  // until GitHub has told the page which release has which file
const buttons = await evaluate(`Array.from(document.querySelectorAll('[name=platform]'), choice => {
  choice.checked = true;
  choice.dispatchEvent(new Event('change'));
  const get = document.querySelector('#get');
  return [choice.value, get.hidden ? '' : get.href, document.querySelector('#guide').href, ...Array.from(document.querySelectorAll('#also a'), one => one.href)];
})`);
await evaluate(`document.querySelector('#downloads').scrollIntoView({behavior: 'instant'})`);
await shot('downloads');
const links = await evaluate(`Array.from(document.querySelectorAll('a[href], img[src], source[src], video[src], script[src], link[href]'), one => one.href || one.src)`);

let mistakes = 0;
function check(what, right) {
  console.log(right ? 'ok  ' : 'BAD ', what);
  if (!right) ++mistakes;
}
for (const [system, href] of buttons) check(`${system}: ${href}`, FILES[system] && href.endsWith(FILES[system]));
for (const system of Object.keys(FILES)) check(`${system} can be chosen`, buttons.some(([name]) => name === system));
const named = href => href.includes('://source?url=') ? decodeURIComponent(href.split('url=')[1]) : href;  // SideStore and AltStore open what stands there
const pages = new Set([...links, ...buttons.flatMap(([, ...hrefs]) => hrefs)].map(named).filter(href => href.startsWith('http')).map(href => href.split('#')[0]));
for (const page of pages) {
  const {status} = await fetch(page, {method: 'HEAD'}).catch(error => ({status: error.message}));
  check(`${status} ${page}`, status === 200);
}
console.log(mistakes ? `${mistakes} mistakes` : 'everything is there');
process.exit(mistakes ? 1 : 0);
