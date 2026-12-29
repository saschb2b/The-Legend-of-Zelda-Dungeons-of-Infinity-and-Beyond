// node tests/platforms/browser_sound.mjs PAGE ORIGINAL OUT [strokes|walk|1024|2048] [interactive|0]
// Build the page with -DBEYOND_SOUND_PROBE=ON for strokes. Only the sword is audible in that run.
// The walk uses all sounds. A second worklet counts silent render blocks downstream of either device.
import {mkdirSync, readFileSync} from 'node:fs';
import {createServer} from 'node:http';
import {extname, join} from 'node:path';
import {openChrome, wait} from './chrome.mjs';

const [, , page, original, out, mode = 'strokes', hint = 'interactive'] = process.argv;
mkdirSync(out, {recursive: true});
const types = {'.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.wasm': 'application/wasm', '.png': 'image/png'};
const server = createServer((request, response) => {
  const name = new URL(request.url, 'http://localhost').pathname.slice(1) || 'index.html';
  try {
    const file = name === 'probe.js' ? probe : readFileSync(join(page, name));
    response.writeHead(200, {'Content-Type': types[extname(name)] || 'application/octet-stream'}).end(file);
  } catch { response.writeHead(404).end(); }
});
const probe = `registerProcessor('probe', class extends AudioWorkletProcessor {
  last = -Infinity;
  process([input]) {
    const left = input[0], right = input[1] || left;
    if (left) for (let i = 0; i < left.length; i++) {
      if (Math.abs(left[i]) + Math.abs(right[i]) <= ${mode === 'strokes' ? 0.0001 : 0}) continue;
      const at = currentFrame + i;
      if (at - this.last > ${mode === 'strokes' ? 'sampleRate / 5' : '128'}) this.port.postMessage([at / sampleRate, (at - this.last - 1) / sampleRate]);
      this.last = at;
    }
    return true;
  }
})`;
await new Promise(done => server.listen(0, '127.0.0.1', done));
const {send, evaluate, until, press, tap, shot} = await openChrome([640, 480, 1], original, out, () => []);
await send('Page.addScriptToEvaluateOnNewDocument', {source: `
  window.AudioContext = class extends AudioContext {
    constructor(options) {
      super(${hint === '0' ? '{latencyHint: 0}' : 'options'});
      window.context = this;
    }
    createScriptProcessor(frames, ...rest) {
      return super.createScriptProcessor(${Number(mode) || 'frames'}, ...rest);
    }
  };
  ${Number(mode) ? 'window.AudioWorkletNodeForTest = AudioWorkletNode; window.AudioWorkletNode = undefined;' : ''}
  const connect = AudioNode.prototype.connect;
  AudioNode.prototype.connect = function(target, ...rest) {
    if (target === this.context.destination) window.source = this;
    return connect.call(this, target, ...rest);
  };
  window.keys = []; window.orders = []; window.samples = []; window.cost = [];
  addEventListener('keydown', event => {
    if (event.code === 'ControlLeft' && !event.repeat && window.context) keys.push(context.currentTime);
  }, true);
  const raf = window.requestAnimationFrame;
  window.requestAnimationFrame = callback => raf(time => {
    const begin = performance.now();
    callback(time);
    cost.push(performance.now() - begin);
  });
`});
await send('Page.navigate', {url: 'http://127.0.0.1:' + server.address().port + '/?option=--time'});
await until('window.start && !start.hidden && window.Module');
if (mode === 'strokes') await evaluate(`Module.soundProbe = id => {
  if (id < 145 || id > 150) return 1;
  orders.push([context.currentTime, keys.at(-1)]);
  return 0;
}`);
await tap('start');
await until("document.body.classList.contains('playing') && !document.body.classList.contains('opening')");
console.log(await evaluate(`[source.constructor.name, source.bufferSize, context.state, context.sampleRate, context.baseLatency, context.outputLatency]`));
await evaluate(`(async () => {
  await context.audioWorklet.addModule('probe.js');
  const node = new (window.AudioWorkletNodeForTest || AudioWorkletNode)(context, 'probe');
  node.port.onmessage = ({data}) => samples.push(data);
  source.connect(node);
  node.connect(context.destination);
})()`);
await wait(6);
for (let i = 0; i < 5; i++) await press('ControlLeft', 0.25), await wait(3);
await wait(3);
await shot('field');
console.log(await evaluate('[orders.length, samples.length, context.currentTime, document.body.className]'));
await evaluate('orders.length = samples.length = keys.length = cost.length = 0');
function stats(name, values) {
  values.sort((a, b) => a - b);
  console.log(name, values.length, 'median, p99, max (ms)', ...[0.5, 0.99, 1].map(f => (1000 * values[Math.floor(f * (values.length - 1))]).toFixed(2)));
}
if (mode === 'strokes') {
  for (let i = 0; i < 50 && await evaluate('orders.length') < 40; i++) await press('ControlLeft', 0.09), await wait(0.55 + i % 5 * 0.013);
  const [orders, samples] = await evaluate('[orders, samples]');
  if (orders.length !== 40 || samples.length !== 40) throw new Error(JSON.stringify({orders, samples}));
  stats('key to order', orders.map(([at, key]) => at - key));
  stats('key to sample', orders.map(([, key], i) => samples[i][0] - key));
  stats('order to sample', orders.map(([at], i) => samples[i][0] - at));
} else {
  await send('Emulation.setCPUThrottlingRate', {rate: 6});
  const from = Date.now();
  let stall;
  while (Date.now() - from < 60000) {
    if (!stall && Date.now() - from >= 30000) stall = await evaluate(`(() => {
      const start = context.currentTime, end = performance.now() + 500;
      while (performance.now() < end) {}
      return [start, context.currentTime];
    })()`);
    for (const code of ['ArrowUp', 'ArrowRight', 'ArrowUp', 'ArrowLeft']) await press(code, 0.7), await press('ControlLeft');
  }
  const [samples, cost] = await evaluate('[samples, cost]');
  console.log('stall', stall, 'gaps', samples.length, 'total ms', 1000 * samples.reduce((sum, [, gap]) => sum + gap, 0), samples.slice(0, 20));
  stats('picture', cost.map(ms => ms / 1000));
}
process.exit();
