'use strict';

// Each node has a WebAssembly memory of its own. The module needs no browser glue or filesystem.
// Its C library can report a failed write, but has no open file descriptors here.
class Speaker extends AudioWorkletProcessor {
  constructor({processorOptions: module}) {
    super();
    const closed = () => 8; // WASI EBADF
    const api = this.api = new WebAssembly.Instance(module, {
      env: {emscripten_notify_memory_growth() {}},
      wasi_snapshot_preview1: {fd_write: closed, fd_close: closed, fd_seek: closed}
    }).exports;
    api._initialize();
    this.mixer = api.open_speaker(sampleRate);
    this.block = api.block_size();
    this.untilReport = 0;
    this.refresh();
    this.port.onmessage = ({data}) => {
      if (!data) {
        this.stopped = true;
        this.port.close();
        return;
      }
      try {
        this.accept(data);
      } catch {
        this.port.postMessage('failed');
        this.stopped = true;
      }
    };
    this.port.postMessage('ready');
  }

  accept(data) {
    const api = this.api;
    const at = api.message(this.mixer, data.length);
    new Uint8Array(api.memory.buffer, at, data.length).set(data);
    api.accept_orders(this.mixer);
    if (this.samples.buffer !== api.memory.buffer) this.refresh();
    this.untilReport = 0;
  }

  refresh() {
    this.samples = new Float32Array(this.api.memory.buffer);
    this.report = new Uint8Array(this.api.memory.buffer, this.api.reports(this.mixer), this.api.report_size());
  }

  process(inputs, [[left, right]]) {
    if (this.stopped) return false;
    for (let done = 0; done < left.length;) {
      const count = Math.min(left.length - done, this.block);
      let at = this.api.render(this.mixer, count) / 4;
      for (let i = 0; i < count; ++i, ++done) {
        left[done] = this.samples[at++];
        right[done] = this.samples[at++];
      }
    }
    this.untilReport -= left.length;
    if (this.untilReport <= 0) {
      this.api.reports(this.mixer);
      this.port.postMessage(this.report.slice());
      this.untilReport = sampleRate / 120;
    }
    return true;
  }
}
registerProcessor('speaker', Speaker);
