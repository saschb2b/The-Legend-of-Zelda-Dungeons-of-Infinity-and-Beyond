// Chrome without a window, for the scripts beside this one that play in it. CHROME names another browser. ANGLE says what draws: gl-egl
// is the graphics chip of this PC, swiftshader the processor of one that has none. Needs Node 22.
import {spawn} from 'node:child_process';
import {mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';

const KEYS = {Enter: 13, ControlLeft: 17, Escape: 27, ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39, KeyZ: 90};
const GITHUB = 'https://api.github.com/';
export const wait = seconds => new Promise(done => setTimeout(done, seconds * 1000));
/** What has to happen when the script ends, however it ends. */
export const atEnd = action => process.on('exit', action);
for (const signal of ['SIGINT', 'SIGTERM']) process.on(signal, () => process.exit(1));

/** One page of this size and with the touch screen of a phone. ORIGINAL is PortMaster's zeldadoi.port, or - to load it from there. `releases`
 * gives the list that the game gets instead of GitHub's. */
export async function openChrome([width, height, density], original, out, releases) {
  const profile = mkdtempSync(join(tmpdir(), 'beyond-'));
  const angle = process.env.ANGLE || 'gl-egl';
  const chrome = spawn(process.env.CHROME || 'google-chrome', ['--headless=new', '--password-store=basic', '--remote-debugging-port=0', `--user-data-dir=${profile}`,
    '--no-first-run', '--mute-audio', `--use-angle=${angle}`, '--ignore-gpu-blocklist', '--enable-unsafe-swiftshader',
    '--host-resolver-rules=MAP umami.saschb2b.com ~NOTFOUND', 'about:blank'],  // nothing from here may get into the statistics
    {stdio: ['ignore', 'ignore', 'pipe']});
  atEnd(() => {
    chrome.kill('SIGKILL');
    for (let i = 0; i < 50; ++i) {  // its helpers still write for a moment. A folder that does not want to go stays
      try { return rmSync(profile, {recursive: true, force: true}); } catch { Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, 100); }
    }
  });
  const port = await new Promise(done => {
    let text = '';
    chrome.stderr.on('data', data => { text += data; const found = text.match(/ws:\/\/127\.0\.0\.1:(\d+)/); if (found) done(found[1]); });
  });

  // Chrome's own protocol
  const target = await (await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, {method: 'PUT'})).json();
  const socket = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise(done => { socket.onopen = done; });
  const waiting = new Map();
  let asked = 0;
  socket.onmessage = event => {
    const {id, result, error, method, params} = JSON.parse(event.data);
    if (id) error ? waiting.get(id)[1](new Error(error.message)) : waiting.get(id)[0](result);
    if (method === 'Fetch.requestPaused') answer(params);
    // When leaving an adventure Chrome waits for us to confirm the new address.
    if (method === 'Page.javascriptDialogOpening' && params.type === 'beforeunload') send('Page.handleJavaScriptDialog', {accept: true});
  };
  const send = (method, params = {}) => new Promise((...ends) => {
    waiting.set(waiting.size + 1, ends);
    socket.send(JSON.stringify({id: waiting.size, method, params}));
  });
  function answer({requestId, request}) {
    let body;
    if (request.url.startsWith(GITHUB)) {
      body = Buffer.from(JSON.stringify(releases()));
    } else {  // PortMaster has the original in two halves
      const half = 52428800, start = request.url.endsWith('001') ? 0 : half;
      ++asked;
      body = readFileSync(original).subarray(start, start + half);
    }
    send('Fetch.fulfillRequest', {requestId, responseCode: 200, responseHeaders: [{name: 'Access-Control-Allow-Origin', value: '*'}], body: body.toString('base64')});
  }

  const page = {
    send,
    /** How often something was asked for from PortMaster, if that is not PortMaster itself. */
    get asked() { return asked; },
    async evaluate(expression) {
      const {result, exceptionDetails} = await send('Runtime.evaluate', {expression, returnByValue: true, awaitPromise: true});
      if (exceptionDetails) throw new Error(exceptionDetails.exception?.description ?? exceptionDetails.text);
      return result.value;
    },
    async until(condition) {
      const from = Date.now();
      while (!await page.evaluate(condition).catch(() => false)) {  // a page that is just being left has no answer
        if (Date.now() - from > 300e3) throw new Error('waited in vain for ' + condition);
        await wait(0.05);
      }
      return (Date.now() - from) / 1000;
    },
    /** Returns how many bytes it has. */
    async shot(name) {
      const picture = Buffer.from((await send('Page.captureScreenshot')).data, 'base64');
      writeFileSync(`${out}/${name}.png`, picture);
      return picture.length;
    },
    async press(code, hold = 0.15) {
      const key = {key: code === 'ControlLeft' ? 'Control' : code, code, windowsVirtualKeyCode: KEYS[code]};
      await send('Input.dispatchKeyEvent', {type: 'rawKeyDown', ...key});
      await wait(hold);
      await send('Input.dispatchKeyEvent', {type: 'keyUp', ...key});
    },
    async tap(id) {
      const [x, y] = await page.evaluate(`(({x, y, width, height}) => [x + width / 2, y + height / 2])(document.getElementById('${id}').getBoundingClientRect())`);
      await send('Input.dispatchTouchEvent', {type: 'touchStart', touchPoints: [{x, y}]});
      await send('Input.dispatchTouchEvent', {type: 'touchEnd', touchPoints: []});
    }
  };
  await send('Page.enable');
  const patterns = [...original === '-' ? [] : ['*zeldadoi.port.part.*'], ...releases ? [GITHUB + '*'] : []];
  if (patterns.length) await send('Fetch.enable', {patterns: patterns.map(urlPattern => ({urlPattern}))});
  await send('Emulation.setDeviceMetricsOverride', {width, height, deviceScaleFactor: density, mobile: true, screenWidth: width, screenHeight: height});
  await send('Emulation.setTouchEmulationEnabled', {enabled: true, maxTouchPoints: 5});
  // Whatever goes wrong, the page may know why
  process.once('uncaughtException', async error => {
    console.error(error);
    setTimeout(() => process.exit(1), 20e3);  // a page that hangs does not answer
    const said = await page.evaluate(`[document.getElementById('status')?.textContent, ...(typeof lines === 'object' ? lines.slice(-20) : [])].join('\\n')`);
    console.error(`${await page.evaluate('location.href')} shows failed.png and says:\n${said}`);
    await page.shot('failed');
    process.exit(1);
  });
  return page;
}
