// Plays the page of the game in Firefox without a window: start, title, first field and a walk, and says how long pictures stood still and in which calls.
//   node firefox.mjs ADDRESS OUT [WIDTHxHEIGHT@DENSITY [SECONDS]]
// FIREFOX names the program, PROFILES the folder for its profile, WARP=1 lets the processor draw (Windows without a graphics chip).
import {spawn} from 'node:child_process';
import {mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';

const [, , address, out, size = '1280x720@1', seconds = 20] = process.argv;
mkdirSync(out, {recursive: true});
const wait = seconds => new Promise(done => setTimeout(done, seconds * 1000));
const began = Date.now(), say = (...words) => console.log(((Date.now() - began) / 1000).toFixed(1).padStart(6), ...words);
const profile = mkdtempSync(join(process.env.PROFILES || tmpdir(), 'beyond-fox-'));
const prefs = {'webgl.force-enabled': true, 'network.dns.localDomains': 'umami.saschb2b.com', 'media.volume_scale': '0.0', 'webgl.disable-fail-if-major-performance-caveat': true,
  'browser.shell.checkDefaultBrowser': false, 'datareporting.policy.dataSubmissionEnabled': false, 'toolkit.telemetry.enabled': false, 'app.update.enabled': false,
  'browser.startup.homepage_override.mstone': 'ignore', 'media.autoplay.default': 0, 'dom.max_script_run_time': 0, 'webgl.sanitize-unmasked-renderer': false,
  ...process.env.WARP ? {'webgl.angle.force-warp': true} : {}, ...JSON.parse(process.env.PREFS || '{}')};
writeFileSync(join(profile, 'user.js'), Object.entries(prefs).map(([name, value]) => `user_pref(${JSON.stringify(name)}, ${JSON.stringify(value)});\n`).join(''));
const [width, height, density = 1] = size.split(/[x@]/).map(Number);
const fox = spawn(process.env.FIREFOX || 'firefox', ['--headless', '--no-remote', '--profile', profile, '--remote-debugging-port', '9333', 'about:blank'],
  {stdio: ['ignore', 'ignore', 'pipe'], env: {...process.env, MOZ_HEADLESS_WIDTH: String(width), MOZ_HEADLESS_HEIGHT: String(height + 100)}});
process.on('exit', () => { fox.kill('SIGKILL'); try { rmSync(profile, {recursive: true, force: true}); } catch {} });
const at = await new Promise((done, fail) => {
  let text = '';
  fox.stderr.on('data', data => { text += data; const found = text.match(/ws:\/\/127\.0\.0\.1:\d+/); if (found) done(found[0]); });
  setTimeout(() => fail(new Error('Firefox does not answer: ' + text)), 90e3);
});
const socket = new WebSocket(at + '/session');
await new Promise((done, fail) => { socket.onopen = done; socket.onerror = fail; });
const waiting = new Map();
socket.onmessage = event => {
  const {id, type, result, error, message, method, params} = JSON.parse(event.data);
  if (id) type === 'error' ? waiting.get(id)[1](new Error(error + ': ' + message)) : waiting.get(id)[0](result);
  else if (method === 'log.entryAdded' && !/deprecated|^Input: |^$/.test(params.text || '')) say('console:', params.level, (params.text || '').slice(0, 300));
};
const send = (method, params = {}) => new Promise((...ends) => { waiting.set(waiting.size + 1, ends); socket.send(JSON.stringify({id: waiting.size, method, params})); });
const {capabilities} = await send('session.new', {capabilities: {alwaysMatch: {unhandledPromptBehavior: {default: 'accept'}}}});
say(capabilities.browserName, capabilities.browserVersion, 'on', capabilities.platformName);
const {contexts: [{context}]} = await send('browsingContext.getTree');
await send('session.subscribe', {events: ['log.entryAdded']});
await send('browsingContext.setViewport', {context, viewport: {width, height}, devicePixelRatio: density});
// Every call into the graphics that keeps the page waiting, and every gap between two pictures
await send('script.addPreloadScript', {functionDeclaration: `() => {
  const seen = window.beyondSlow = {calls: [], gaps: [], programs: 0, frames: 0, last: 0};
  for (const kind of ['WebGLRenderingContext', 'WebGL2RenderingContext']) {
    const own = window[kind] && window[kind].prototype;
    if (!own) continue;
    for (const name of Object.getOwnPropertyNames(own)) {
      const as = Object.getOwnPropertyDescriptor(own, name);
      if (typeof as.value !== 'function') continue;
      const old = as.value;
      own[name] = function(...given) {
        const from = performance.now(), result = old.apply(this, given), took = performance.now() - from;
        if (name === 'linkProgram') seen.programs++;
        if (took > 60) seen.calls.push([Math.round(from), name, Math.round(took), seen.programs]);
        return result;
      };
    }
  }
  const next = now => { if (seen.last && now - seen.last > 250) seen.gaps.push([Math.round(seen.last), Math.round(now - seen.last), seen.programs]); seen.last = now; seen.frames++; requestAnimationFrame(next); };
  requestAnimationFrame(next);
}`});
const ask = async expression => {
  const {type, result, exceptionDetails} = await send('script.evaluate', {expression: `JSON.stringify(${expression})`, target: {context}, awaitPromise: true, resultOwnership: 'none'});
  if (type === 'exception') throw new Error(exceptionDetails.text);
  return result.value === undefined ? undefined : JSON.parse(result.value);
};
const soon = (promise, seconds) => Promise.race([promise, wait(seconds).then(() => { throw new Error('no answer within ' + seconds + ' s'); })]);
const until = async (condition, most = 400) => {
  const from = Date.now();
  while (!await soon(ask(`!!(${condition})`), 120).catch(problem => { say('  page is silent:', problem.message); return false; })) {
    if (Date.now() - from > most * 1000) { await shot('failed').catch(() => {}); throw new Error('waited in vain for ' + condition); }
    await wait(0.1);
  }
  return ((Date.now() - from) / 1000).toFixed(1);
};
const shot = async name => { const {data} = await soon(send('browsingContext.captureScreenshot', {context}), 60); writeFileSync(join(out, name + '.png'), Buffer.from(data, 'base64')); };
const KEYS = {Enter: '\uE007', Up: '\uE013', Down: '\uE015', Left: '\uE012', Right: '\uE014', Control: '\uE009', Escape: '\uE00C'};
const press = (name, hold = 0.15) => send('input.performActions', {context, actions: [{type: 'key', id: 'keys', actions: [{type: 'keyDown', value: KEYS[name]}, {type: 'pause', duration: hold * 1000}, {type: 'keyUp', value: KEYS[name]}]}]});
let told = 0;
const news = async where => {
  const seen = await soon(ask('beyondSlow'), 120).catch(problem => (say(where + ':', problem.message), null));
  if (!seen) return;
  const gaps = seen.gaps.filter(gap => gap[0] >= told), calls = seen.calls.filter(call => call[0] >= told);
  told = seen.last;
  say(`${where}: ${seen.frames} pictures, ${seen.programs} programs; stood still ${gaps.map(gap => (gap[1] / 1000).toFixed(1) + ' s').join(', ') || 'never'}; slow calls ${calls.slice(0, 40).map(call => `${call[1]} ${call[2]} ms`).join(', ') || 'none'}`);
};
try {
  await send('browsingContext.navigate', {context, url: address, wait: 'complete'});
  say('page after', await until('window.start && !start.hidden'), 's');
  const chip = await ask(`(gl => { const more = gl.getExtension('WEBGL_debug_renderer_info'); return [gl.getParameter(gl.RENDERER), more && gl.getParameter(more.UNMASKED_RENDERER_WEBGL), !!gl.getExtension('KHR_parallel_shader_compile'), gl.getParameter(gl.MAX_TEXTURE_SIZE)]; })(document.createElement('canvas').getContext('webgl'))`);
  say('chip:', chip.join(' | '));
  await shot('1-page');
  // A quality that the player has chosen, whatever the test of the chip says: 1 smallest to 4 best
  if (process.env.QUALITY) await ask(`program.then(({FS}) => {
    const old = FS.syncfs, put = () => { FS.mkdirTree(SAVES); FS.writeFile(SAVES + '/options.ini', '[Display]\\r\\nHD2D="1"\\r\\nHD2DQuality="${process.env.QUALITY}"\\r\\n'); };
    FS.syncfs = (into, done) => old.call(FS, into, problem => { if (into === true) put(); done(problem); });
    return 1;
  })`);
  await ask('start.click() || 1');
  await until(`document.body.classList.contains('playing') || (start.hidden === false && beyondSlow.frames > 200 && document.getElementById('status').textContent)`);
  say('game loaded; opening until', await until(`!document.body.classList.contains('opening')`), 's later');
  await news('until the first picture');
  for (let i = 0; i < 6; ++i) await wait(2), await news('title');
  await shot('2-title');
  for (let i = 0; i < 3; ++i) { await press('Control', 0.3); await wait(3); await news('press ' + (i + 1)); await shot('3-press-' + (i + 1)); }
  for (const from = Date.now(); Date.now() - from < seconds * 1000;) {
    for (const key of ['Up', 'Right', 'Up', 'Left']) await press(key, 0.7), await press('Control');
    await news('walk');
  }
  await shot('4-walk');
  say('ok');
} catch (problem) { say('PROBLEM', problem.message); await shot('failed').catch(() => {}); process.exitCode = 1; }
const report = await soon(ask(`typeof lines === 'object' ? lines.filter(line => !line.startsWith('Input: ')).slice(-60) : []`), 60).catch(() => []);
writeFileSync(join(out, 'lines.txt'), report.join('\n') + '\n');
process.exit();
