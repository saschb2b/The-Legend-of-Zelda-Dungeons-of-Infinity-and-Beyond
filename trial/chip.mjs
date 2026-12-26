// The walk of simulator.py through the version for the browser, whose picture the real graphics chip of a Mac draws. Are there holes in the ground, too?
//   node trial/chip.mjs PAGE ORIGINAL OUT SIZE
import {spawn} from 'node:child_process';
import {mkdirSync, writeFileSync} from 'node:fs';
import {atEnd, openChrome, wait} from '../tests/platforms/chrome.mjs';

const [, , page, original, out, size] = process.argv;
mkdirSync(out, {recursive: true});
const server = spawn('python3', ['platforms/serve.py', page, '--port', '8130'], {stdio: 'inherit'});
atEnd(() => server.kill());
const presses = [...Array(13).keys()].map(i => `${40 + 40 * i}:1:${44 + 40 * i}`).concat('600:12:700', '702:15:732', '734:12:1300').join(',');
const steps = [];
for (let step = 749; step < 1300; step += 10) steps.push(step);
const words = ['--mute', '--fast', '--impatient', '--every', '10', '--pixels', '1', '--seed', '1', '--steps', '1300', '--input', presses,
  '--shots', steps.join(','), '--shots-to', '/shots', '--kinds'];
const {send, evaluate, until, shot, tap} = await openChrome(size.split(/[x@]/).map(Number), original, out);
await send('Page.navigate', {url: 'http://localhost:8130/?option=--mute'});
await until(`window.start && !start.hidden`);
console.log(await evaluate(`(gl => gl.getParameter(gl.getExtension('WEBGL_debug_renderer_info').UNMASKED_RENDERER_WEBGL))(document.createElement('canvas').getContext('webgl'))`));
await evaluate(`options.push(...${JSON.stringify(words.slice(1))}); program.then(({FS}) => FS.mkdirTree('/shots')).then(() => 1)`);
await tap('start');
await wait(20);
await shot('page');
await until(`!said.hidden`);
console.log(await evaluate(`said.textContent.split('\\n').filter(line => !line.startsWith('Input: ')).join('\\n')`));
for (const name of await evaluate(`program.then(({FS}) => FS.readdir('/shots').filter(name => name.endsWith('.png')))`)) {
  const bytes = await evaluate(`program.then(({FS}) => { let text = ''; for (const byte of FS.readFile('/shots/${name}')) text += String.fromCharCode(byte); return btoa(text); })`);
  writeFileSync(`${out}/${name}`, Buffer.from(bytes, 'base64'));
}
process.exit();
