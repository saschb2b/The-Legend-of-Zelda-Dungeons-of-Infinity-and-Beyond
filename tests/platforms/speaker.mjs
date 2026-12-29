// node tests/platforms/speaker.mjs PAGE FOLDER
// test_sound_scenes LIST FOLDER --orders writes the orders, native stereo samples and voice reports.
// Run the packaged processor itself with Node in place of the browser.
import {readFileSync} from 'node:fs';
import {join, resolve} from 'node:path';

const [, , page, folder] = process.argv;
const module = new WebAssembly.Module(readFileSync(join(page, 'speaker.wasm')));
globalThis.sampleRate = 48000;
let Speaker, report;
globalThis.AudioWorkletProcessor = class {
  port = {postMessage(data) { report = data; }};
};
globalThis.registerProcessor = (name, type) => { Speaker = type; };
await import(resolve(page, 'speaker.js'));
for (const scene of ['effects', 'loops', 'music', 'loud']) {
  const speaker = new Speaker({processorOptions: module});
  const file = readFileSync(join(folder, scene + '.orders'));
  const left = new Float32Array(480), right = new Float32Array(480);
  let largest = 0, different = 0, count = 0;
  for (let at = 0; at < file.length;) {
    const size = file.readUInt32LE(at);
    at += 4;
    if (size) speaker.port.onmessage({data: file.subarray(at, at += size)});
    speaker.process([], [[left, right]]);
    for (let frame = 0; frame < left.length; frame++) {
      for (const sample of [left[frame], right[frame]]) {
        const expected = file.readFloatLE(at);
        at += 4;
        count++;
        if (sample !== expected) different++;
        largest = Math.max(largest, Math.abs(sample - expected));
      }
    }
    if (!file.subarray(at, at + report.length).equals(report)) throw new Error(scene + ': voice reports differ at sample ' + count);
    at += report.length;
  }
  console.log(scene, count, 'samples,', different, 'different, largest difference', largest);
  if (!(largest < 1 / 32768)) process.exitCode = 1;
}
