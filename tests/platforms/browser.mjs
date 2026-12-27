// Plays the page of the game in Chrome without a window, as on a phone: start, menu, first field, a walk, and out through the menu. On the way
// the browser takes the graphics away and gives them back.
//
//   node tests/platforms/browser.mjs PAGE ORIGINAL OUT [SIZE [SLOWER [SECONDS]]]
//
// PAGE is the folder that platforms/build.py web makes. ORIGINAL is PortMaster's zeldadoi.port, or - to load it from there. SIZE is that
// of the page and the density of the screen, 780x360@3 if it is not given, and SLOWER how many times slower than this one the processor
// is. Leaves pictures in OUT, and prints how fast the game was in the SECONDS of the walk. The graphics chip is that of this PC, so the
// times say something about a phone's processor alone. With 0 SECONDS it ends at the title: a computer without a graphics chip is too slow
// for more. chrome.mjs says what it needs.
import {spawn} from 'node:child_process';
import {mkdirSync} from 'node:fs';
import {join} from 'node:path';
import {atEnd, openChrome, wait} from './chrome.mjs';

const [, , page, original, out, size = '780x360@3', slower = 1, seconds = 30] = process.argv;
if (!out) throw new Error('usage: node browser.mjs PAGE ORIGINAL OUT [SIZE [SLOWER [SECONDS]]]');
mkdirSync(out, {recursive: true});
const server = spawn('python3', [join(import.meta.dirname, '../../platforms/serve.py'), page, '--port', '8130'], {stdio: 'inherit'});
atEnd(() => server.kill());
const {send, evaluate, until, shot, press, tap} = await openChrome(size.split(/[x@]/).map(Number), original, out);
const playing = `document.body.classList.contains('playing')`;

await send('Emulation.setCPUThrottlingRate', {rate: +slower});
await send('Page.navigate', {url: 'http://localhost:8130/'});
console.log(`the page after ${await until(`window.start && !start.hidden`)} s, with a processor ${slower} times slower`);
await shot('1-page');
await tap('start');
await until(`start.hidden`);  // Chrome makes a click out of a touch, but only a moment later
await until(`${playing} || !start.hidden`);
if (!await evaluate(playing)) throw new Error('the game does not start');
console.log(`the first picture ${await until(`!document.body.classList.contains('opening')`)} s after the game was loaded`);
await evaluate(`times = []; (function next(time) { times.push(time); requestAnimationFrame(next); })(performance.now())`);
const gaps = async () => (await evaluate('times.splice(0, times.length - 1).concat(times)')).map((time, i, all) => time - all[i - 1]).slice(1).sort((a, b) => a - b);
async function longest_gap() {  // until pictures come again, because a key that is pressed while they stand still is lost
  let longest = 0;
  for (let now = []; now.length < 40; longest = Math.max(longest, ...now)) await wait(3), now = await gaps();
  return longest;
}
/** A phone takes the graphics away from a page in the background and gives them back later. The game goes on with the same picture. */
async function lose_graphics(before, after) {
  const size = await shot(before);
  await evaluate(`lost = canvas.getContext('webgl').getExtension('WEBGL_lose_context'); lost.loseContext()`), await wait(2);
  if (!await evaluate(playing)) throw new Error('the game has ended');
  await evaluate('lost.restoreContext()'), await wait(10);
  if (await shot(after) < size / 2) throw new Error('the picture is gone');
}
if (!+seconds) {
  await wait(10), await lose_graphics('2-title', '3-title-again');
  process.exit();
}
await longest_gap();
await wait(6);
await shot('2-title');
let longest = 0;
// At a first start one press leads there, otherwise three or four do. All that follow are strokes with the sword.
for (let i = 0; i < 5; ++i) await press('ControlLeft', 0.3), longest = Math.max(longest, await longest_gap());
await wait(5);
await gaps();
console.log(`${longest.toFixed(0)} ms of standstill at most on the way into the first field`);
await lose_graphics('3-field', '4-field-again');
console.log(`${(await longest_gap()).toFixed(0)} ms of standstill at most when the graphics are back`);
for (const from = Date.now(); Date.now() - from < seconds * 1000;) {
  for (const code of ['ArrowUp', 'ArrowRight', 'ArrowUp', 'ArrowLeft']) await press(code, 0.7), await press('ControlLeft');
}
const walk = await gaps();
const share = part => walk[Math.floor((walk.length - 1) * part)].toFixed(1);
console.log(`${(walk.length / walk.reduce((sum, gap) => sum + gap) * 1000).toFixed(1)} pictures in a second of the walk, ${share(0.5)} ms from one to `
  + `the next, ${share(0.99)} ms or more once in a hundred, ${share(1)} ms at most`);
await shot('5-walk');
await press('Escape'), await wait(2), await shot('6-pause');
await press('ArrowUp'), await wait(0.5), await press('Enter'), await wait(2);
await press('ArrowUp'), await wait(0.5), await press('Enter');
await until(`!said.hidden`);
await shot('7-end');
console.log(await evaluate(`said.textContent.split('\\n').filter(line => !line.startsWith('Input: ')).join('\\n')`));
process.exit();
