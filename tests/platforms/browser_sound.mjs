// node tests/platforms/browser_sound.mjs PAGE ORIGINAL OUT [strokes|baseline|walk|1024|2048|startup] [interactive|0]
// Use BEYOND_SOUND_PROBE=1 python3 platforms/build.py web for strokes and baseline. Only the sword is audible in that run.
// The walk uses all sounds. A second worklet counts silent render blocks downstream of either device.
import {mkdirSync, readFileSync} from 'node:fs';
import {createServer} from 'node:http';
import {extname, join} from 'node:path';
import {openChrome, wait} from './chrome.mjs';

const [, , page, original, out, mode = 'strokes', hint = 'interactive'] = process.argv;
mkdirSync(out, {recursive: true});
const strokes = mode === "strokes" || mode === "baseline";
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
  constructor() {
    super();
    this.port.onmessage = () => this.port.postMessage({last: this.last / sampleRate, now: currentFrame / sampleRate});
  }
  // Chrome can repeat both halves of a ScriptProcessor buffer when its callback misses a deadline.
  // Count an exact repeat of the entire quantum on both channels as lost sound as well.
  past = new Float32Array(2 * ${2 * (Number(mode) || 2048)});
  next = 0;
  process([input]) {
    const left = input[0], right = input[1] || left;
    if (!left) return true;
    let same = true;
    for (let i = 0; i < left.length; i++) {
      if (this.past[this.next] !== left[i] || this.past[this.next + 1] !== right[i]) same = false;
      this.past[this.next++] = left[i];
      this.past[this.next++] = right[i];
      if (this.next === this.past.length) this.next = 0;
    }
    if (same && ${!strokes}) return true;
    for (let i = 0; i < left.length; i++) {
      if (Math.abs(left[i]) + Math.abs(right[i]) <= ${strokes ? 0.0001 : 0}) continue;
      const at = currentFrame + i;
      if (at - this.last > ${strokes ? 'sampleRate / 5' : '128'}) this.port.postMessage([at / sampleRate, (at - this.last - 1) / sampleRate]);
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
  };
  ${Number(mode) || mode === "baseline" ? 'window.AudioWorkletNodeForTest = AudioWorkletNode; window.AudioWorkletNode = undefined;' : ''}
  const connect = AudioNode.prototype.connect;
  AudioNode.prototype.connect = function(target, ...rest) {
    if (target === this.context.destination) window.source = this;
    return connect.call(this, target, ...rest);
  };
  window.keys = []; window.orders = []; window.samples = []; window.cost = [];
  addEventListener('keydown', event => {
    if (event.code === 'ControlLeft' && !event.repeat && window.context) keys.push([context.currentTime, performance.now()]);
  }, true);
  const raf = window.requestAnimationFrame;
  window.requestAnimationFrame = callback => raf(time => {
    const begin = performance.now();
    callback(time);
    cost.push(performance.now() - begin);
  });
`});
if (mode === 'startup') {
  await send('Page.addScriptToEvaluateOnNewDocument', {source: `
    // The program and its mixer arrive together on a slow first visit.
    const fetchFile = window.fetch;
    window.fetch = async (file, ...rest) => {
      if (String(file).includes('speaker.wasm')) await new Promise(done => setTimeout(done, 2600));
      if (String(file).includes('beyond.pack')) await new Promise(done => setTimeout(done, 3800));
      return fetchFile(file, ...rest);
    };
  `});
}
const url = 'http://127.0.0.1:' + server.address().port + '/?option=--time';
const playing = "document.body.classList.contains('playing') && !document.body.classList.contains('opening')";
await send('Page.navigate', {url});
await until('window.start && !start.hidden && !!window.Module');
if (strokes) await evaluate(`Module.soundProbe = id => {
  if (id < 145 || id > 150) return 1;
  orders.push([context.currentTime, keys.at(-1), performance.now()]);
  return 0;
}`);
await tap('start');
await until('start.hidden');
console.log('started');
await until(playing);
console.log(await evaluate(`[source.constructor.name, source.bufferSize, context.state, context.sampleRate, context.baseLatency, context.outputLatency]`));
if (mode === 'startup') {
  if (!await evaluate('!!Module.sound?.rate')) throw new Error('the mixer timed out during the first download');
  await until("navigator.serviceWorker.ready.then(() => true)");
  // Return as a player who left the game in another tab. Only the button on the page sees the
  // simulated press. By the time SDL enumerates controllers it has gone.
  await send('Page.navigate', {url: url + '&elsewhere'});
  await until('window.start && !start.hidden && !!window.Module && !navigator.userActivation.hasBeenActive');
  await wait(0.5);
  await evaluate(`navigator.getGamepads = () => {
    navigator.getGamepads = () => [];
    return [{buttons: [{pressed: true}]}];
  }; true`);
  await until(playing);
  if (!await evaluate('!Module.sound && !!Module.SDL2.audio.silenceTimer')) throw new Error('no clock without user activation');
  await press('ArrowRight');
  await until("context.state === 'running' && !Module.SDL2.audio.silenceTimer");
  console.log('The slow first visit used the worklet. SDL kept time for the controller and played after a key.');
  process.exit();
}
if (Number(mode) && await evaluate("source.bufferSize") !== Number(mode)) throw new Error("wrong SDL block size");
await evaluate(`(async () => {
  await context.audioWorklet.addModule('probe.js');
  const node = new (window.AudioWorkletNodeForTest || AudioWorkletNode)(context, 'probe');
  window.probeNode = node;
  node.port.onmessage = ({data}) => Array.isArray(data) ? samples.push(data) : window.activity = data;
  source.connect(node);
  node.connect(context.destination);
})()`);
await wait(6);
for (let i = 0; i < 5; i++) await press('ControlLeft', 0.25), await wait(3);
await wait(3);
if (strokes) {
  // Loading the first field can outlast the first few presses. Finish one audible swing before timing the next forty.
  for (let i = 0; i < 10 && !await evaluate('orders.length && samples.length'); i++) await press('ControlLeft'), await wait(1);
  await wait(1);
}
await shot('field');
if (strokes) {
  await press('ControlLeft', 0.1);
  await wait(1);
  console.log('warmup', await evaluate('[orders, samples]'));
  await evaluate(`(() => {
    if (!Module.sound) return;
    const post = Module.sound.send;
    Module.sound.send = data => {
      const order = orders.at(-1);
      if (order && order.length === 3) order.push(context.currentTime, performance.now());
      post(data);
    };
  })()`);
}
console.log(await evaluate('[orders.length, samples.length, context.currentTime, document.body.className]'));
await evaluate('orders.length = samples.length = keys.length = cost.length = 0');
const latency = () => evaluate(`[context.baseLatency, context.outputLatency, context.playbackStats?.toJSON(), context.playoutStats?.toJSON()]`);
console.log('device before', await latency());
function stats(name, values) {
  values.sort((a, b) => a - b);
  const n = values.length, median = (values[Math.floor((n - 1) / 2)] + values[Math.floor(n / 2)]) / 2;
  console.log(name, n, 'median, p99, max (ms)', ...[median, values[Math.ceil(n * 0.99) - 1], values.at(-1)].map(s => (1000 * s).toFixed(2)));
}
if (strokes) {
  for (let i = 0; i < 50 && await evaluate('orders.length') < 40; i++) await press('ControlLeft', 0.09), await wait(0.55 + i % 5 * 0.013);
  const [orders, samples] = await evaluate('[orders, samples]');
  if (orders.length !== 40 || samples.length !== 40) throw new Error(JSON.stringify({orders, samples}));
  if (orders[0].length > 3) {
    stats('order to message', orders.map(([, , start, , end]) => (end - start) / 1000));
    stats('message to sample', orders.map(([, , , post], i) => samples[i][0] - post));
  }
  // The audio clock advances in blocks. Time the wait for the game's step on the page clock as well.
  stats('key to order (page)', orders.map(([, [, key], at]) => (at - key) / 1000));
  stats('key to order (audio)', orders.map(([at, [key]]) => at - key));
  stats('key to sample', orders.map(([, [key]], i) => samples[i][0] - key));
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
  await wait(0.2);
  await evaluate('probeNode.port.postMessage(0)');
  await until('!!window.activity');
  const [samples, cost, activity] = await evaluate('[samples, cost, activity]');
  if (activity.now - activity.last > 0.1) throw new Error('the walk ended without sound');
  console.log('stall', stall, 'gaps', samples.length, 'total ms', 1000 * samples.reduce((sum, [, gap]) => sum + gap, 0),
    'longest ms', 1000 * Math.max(0, ...samples.map(([, gap]) => gap)), 'during stall', samples.filter(([at, gap]) => at >= stall[0] && at - gap <= stall[1]));
  stats('picture', cost.map(ms => ms / 1000));
}
console.log('device after', await latency());
process.exit();
