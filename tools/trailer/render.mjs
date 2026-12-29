// Draws a cut picture by picture and writes the film. It hands the recordings of build/trailer to stage.html in Chrome as plain pixels, and gets every
// finished picture back in the same way, so nothing is squeezed twice and no picture is late.
//
//   node tools/trailer/render.mjs CUT OUT.mp4 [--size 1920x1080] [--from S] [--to S] [--sound FILE]
//   node tools/trailer/render.mjs CUT OUT.png --at 9.5[,10…]      single pictures, beside each other in rows of --across
import {spawn} from 'node:child_process';
import {existsSync, readFileSync} from 'node:fs';
import http from 'node:http';
import {dirname, join, resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
import {openChrome} from '../../tests/platforms/chrome.mjs';

const HERE = dirname(fileURLToPath(import.meta.url)), ROOT = resolve(HERE, '../..'), KEPT = process.env.TRAILER_KEPT ?? join(ROOT, 'build/trailer'), RATE = 60;
const words = process.argv.slice(2), given = {size: '1920x1080', from: 0, to: 0, at: '', sound: '', across: 3, crf: 16};
const [cut, out] = words.filter((word, i) => !word.startsWith('--') && !words[i - 1]?.startsWith('--'));
words.forEach((word, i) => { if (word.startsWith('--')) given[word.slice(2)] = words[i + 1]; });
const [width, height] = given.size.split('x').map(Number);

/** The pictures of a recording in this size, one after the other. Whoever asks for one far away waits until ffmpeg is there. */
class Film {
  constructor(name, wide, high) {
    Object.assign(this, {path: join(KEPT, name + '.mp4'), wide, high, bytes: wide * high * 3, kept: new Map(), next: -1, waits: []});
    if (!existsSync(this.path)) throw new Error('no recording ' + this.path);
  }
  begin(number) {
    this.reader?.kill('SIGKILL');
    this.kept.clear();
    this.next = number;
    this.ended = false;
    let rest = [], have = 0;
    const reader = this.reader = spawn('ffmpeg', ['-v', 'error', '-ss', String(Math.max(0, (number - 0.25) / RATE)), '-i', this.path,
      '-vf', `scale=${this.wide}:${this.high}:flags=${this.wide <= 768 ? 'area' : 'lanczos'}+accurate_rnd+full_chroma_int,format=rgb24`, '-f', 'rawvideo', '-'], {stdio: ['ignore', 'pipe', 'inherit']});
    reader.stdout.on('data', data => {
      if (reader !== this.reader) return;
      rest.push(data);
      have += data.length;
      while (have >= this.bytes) {
        const all = Buffer.concat(rest);
        this.kept.set(this.next++, all.subarray(0, this.bytes));
        rest = [all.subarray(this.bytes)];
        have -= this.bytes;
      }
      if (this.kept.size > 12) reader.stdout.pause();
      this.tell();
    });
    reader.stdout.on('end', () => { if (reader === this.reader) { this.ended = true; this.tell(); } });
  }
  tell() { this.waits.splice(0).forEach(done => done()); }
  async frame(number) {
    if (this.next < 0 || (!this.kept.has(number) && (number < this.next || number > this.next + 120))) this.begin(number);
    while (!this.kept.has(number)) {
      if (this.ended) { // it is shorter: its last picture stays
        const last = Math.max(...this.kept.keys());
        if (last < 0) throw new Error(`${this.path} has no picture ${number}`);
        return this.kept.get(last);
      }
      this.reader.stdout.resume();
      await new Promise(done => this.waits.push(done));
    }
    for (const old of this.kept.keys()) if (old < number - 4) this.kept.delete(old);
    if (this.kept.size < 8) this.reader.stdout.resume();
    return this.kept.get(number);
  }
}

const films = new Map(), pictures = [];
let writer;
const KINDS = {html: 'text/html', js: 'text/javascript', mjs: 'text/javascript', png: 'image/png', webp: 'image/webp', jpg: 'image/jpeg', svg: 'image/svg+xml', woff2: 'font/woff2', json: 'application/json'};
const server = http.createServer(async (ask, answer) => {
  const [path] = decodeURIComponent(ask.url).split('?');
  try {
    if (ask.method === 'POST') {
      const parts = [];
      for await (const part of ask) parts.push(part);
      const picture = Buffer.concat(parts);
      if (writer) { if (!writer.stdin.write(picture)) await new Promise(done => writer.stdin.once('drain', done)); } else pictures.push(picture);
      return answer.end();
    }
    const [, first, name, size, number] = path.split('/');
    if (first === 'film') {
      const key = `${name}/${size}`, [wide, high] = size.split('x').map(Number);
      if (!films.has(key)) films.set(key, new Film(name.replaceAll('+', '/'), wide, high));
      return answer.end(await films.get(key).frame(Number(number)));
    }
    const file = first === 'kept' ? join(KEPT, path.slice(6)) : path === '/' ? join(HERE, 'stage.html') : join(ROOT, path);
    answer.setHeader('Content-Type', KINDS[file.split('.').pop()] ?? 'text/plain');
    answer.end(readFileSync(file));
  } catch (error) {
    console.error(String(error));
    answer.writeHead(404);
    answer.end();
  }
});
await new Promise(done => server.listen(0, '127.0.0.1', done));

const page = await openChrome([Math.min(width, 1920), Math.min(height, 1080), 1], '-', '.');
await page.send('Page.navigate', {url: `http://127.0.0.1:${server.address().port}/`});
await page.until('window.ready || window.failed');
if (await page.evaluate('window.failed')) throw new Error(await page.evaluate('window.failed'));
const {length} = await page.evaluate(`begin(${JSON.stringify(cut)}, ${width}, ${height})`);

const COLOURS = ['-colorspace', 'bt709', '-color_primaries', 'bt709', '-color_trc', 'bt709', '-color_range', 'tv'];
if (given.at) {
  const times = String(given.at).split(',').map(Number), across = Math.min(times.length, Number(given.across));
  for (const time of times) await page.evaluate(`draw(${Math.round(time * RATE)})`);
  const rows = Math.ceil(times.length / across);
  const make = spawn('ffmpeg', ['-v', 'error', '-y', '-f', 'rawvideo', '-pixel_format', 'rgba', '-video_size', given.size, '-i', '-',
    '-vf', `vflip,format=rgb24${times.length > 1 ? `,tile=${across}x${rows}:padding=6:color=gray` : ''}${given.wide ? `,scale=${given.wide}:-2:flags=lanczos` : ''}`, '-frames:v', '1', out], {stdio: ['pipe', 'inherit', 'inherit']});
  for (const picture of pictures) make.stdin.write(picture);
  make.stdin.end();
  await new Promise(done => make.on('close', done));
} else {
  const from = Math.round(given.from * RATE), to = Math.min(length, given.to ? Math.round(given.to * RATE) : length), start = Date.now();
  const sound = given.sound ? ['-ss', String(from / RATE), '-i', given.sound] : [];
  writer = spawn('ffmpeg', ['-v', 'error', '-y', '-f', 'rawvideo', '-pixel_format', 'rgba', '-video_size', given.size, '-framerate', String(RATE), '-i', '-', ...sound,
    '-vf', 'vflip,scale=out_color_matrix=bt709:out_range=tv:flags=accurate_rnd+full_chroma_int,format=yuv420p', '-c:v', 'libx264', '-preset', 'medium', '-crf', String(given.crf), ...COLOURS,
    ...(sound.length ? ['-c:a', 'aac', '-b:a', '192k', '-t', String((to - from) / RATE)] : []), '-movflags', '+faststart', out], {stdio: ['pipe', 'inherit', 'inherit']});
  const ended = new Promise((done, failed) => writer.on('close', code => code ? failed(new Error('ffmpeg ended with ' + code)) : done()));
  for (let at = from; at < to; at += 60) {
    await page.evaluate(`run(${at}, ${Math.min(to, at + 60)})`);
    process.stdout.write(`\r${((Math.min(to, at + 60) - from) / RATE).toFixed(1)} s of film in ${((Date.now() - start) / 1000).toFixed(0)} s`);
  }
  console.log();
  writer.stdin.end();
  await ended;
}
for (const film of films.values()) film.reader?.kill('SIGKILL');
process.exit(0);
