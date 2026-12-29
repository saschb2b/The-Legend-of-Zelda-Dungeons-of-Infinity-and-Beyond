'use strict';

// Called in the tap itself, before the page asks for its lock or the game's files. Failure leaves
// SDL in charge. A late fetch cannot connect a second device after the timeout or a retry.
function openSound(ours) {
  if (!window.AudioWorkletNode || !window.AudioContext) return null;
  // A controller can press the button without activating the page. SDL advances its voices by
  // timer until a tap or a key unlocks the device.
  if (navigator.userActivation?.isActive === false) return null;
  const events = ['visibilitychange', 'keydown', 'pointerup', 'touchend', 'click', 'pageshow'];
  let context, node, paused = false, closed = false;
  function resume() {
    if (closed) return;
    if (context.state === 'closed') return close();
    if (paused || document.hidden) {
      if (context.state === 'running') context.suspend().catch(() => {});
    } else if (context.state === 'suspended' || context.state === 'interrupted') context.resume().catch(() => {});
  }
  function close() {
    if (closed) return;
    closed = true;
    for (const event of events) removeEventListener(event, resume, true);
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
    for (const event of events) addEventListener(event, resume, true);
    context.onstatechange = resume;
    resume();
    const device = {
      context, close,
      get rate() { return closed ? 0 : context.sampleRate; },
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
      node.onprocessorerror = close;
    }
    // Load in parallel with the game. Only the time spent waiting for sound alone counts.
    const prepared = prepare().catch(close);
    return {
      close,
      async start() {
        if (closed) return null;
        let timeout;
        try {
          const ready = Promise.all([prepared, context.state === 'running' || context.resume()]);
          await Promise.race([ready, new Promise((_, reject) => { timeout = setTimeout(reject, 2000); })]);
          if (closed || context.state !== 'running') {
            close();
            return null;
          }
          node.connect(context.destination);
          return device;
        } catch {
          close();
          return null;
        } finally { clearTimeout(timeout); }
      }
    };
  } catch {
    close();
    return null;
  }
}
