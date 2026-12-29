'use strict';

// Called in the tap itself, before the page asks for its lock or the game's files. Failure leaves
// SDL in charge. A late fetch cannot connect a second device after the timeout or a retry.
async function openSound(ours) {
  if (!window.AudioWorkletNode || !window.AudioContext) return null;
  let context, node, timeout, paused = false, closed = false;
  function resume() {
    if (closed) return;
    if (context.state === 'closed') return close();
    if (paused || document.hidden) {
      if (context.state === 'running') context.suspend().catch(() => {});
    } else if (context.state !== 'running' && context.state !== 'closed') context.resume().catch(() => {});
  }
  function close() {
    if (closed) return;
    closed = true;
    for (const event of ['visibilitychange', 'keydown', 'pointerup', 'pageshow']) removeEventListener(event, resume, true);
    if (node) {
      node.port.onmessage = null;
      node.port.postMessage(null);
      node.disconnect();
      node.port.close();
    }
    if (context) {
      context.onstatechange = null;
      context.close().catch(() => {});
    }
  }
  try {
    context = new AudioContext({latencyHint: 'interactive'});
    for (const event of ['visibilitychange', 'keydown', 'pointerup', 'pageshow']) addEventListener(event, resume, true);
    context.onstatechange = resume;
    resume();
    const device = {
      get rate() { return closed ? 0 : context.sampleRate; }, close,
      pause(value) { paused = value; resume(); },
      send(data) { node.port.postMessage(data, [data.buffer]); },
      listen(callback) { node.port.onmessage = ({data}) => data === 'failed' ? close() : callback(data); }
    };
    async function prepare() {
      const [module] = await Promise.all([
        fetch(ours('speaker.wasm')).then(answer => answer.arrayBuffer()).then(bytes => WebAssembly.compile(bytes)),
        context.audioWorklet.addModule(ours('speaker.js'))
      ]);
      if (closed) return;
      node = new AudioWorkletNode(context, 'speaker', {numberOfInputs: 0, outputChannelCount: [2], processorOptions: module});
      await new Promise((resolve, reject) => {
        node.port.onmessage = event => { if (event.data === 'ready') resolve(); };
        node.onprocessorerror = reject;
      });
    }
    await Promise.race([prepare(), new Promise((_, reject) => { timeout = setTimeout(reject, 2000); })]);
    node.connect(context.destination);
    node.onprocessorerror = close;
    return device;
  } catch {
    close();
    return null;
  } finally { clearTimeout(timeout); }
}
