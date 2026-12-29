// Draws any picture of a cut (cuts.js) and gives it back to render.mjs. Everything here only depends on the number of the picture, so a cut looks the same
// every time, and each second of it can be drawn alone.
import {CUTS} from './cuts.js';
import {code} from './code.js';

const RATE = 60, DEGREE = Math.PI / 180;
const within = (value, low = 0, high = 1) => Math.min(high, Math.max(low, value)), between = (a, b, part) => a + (b - a) * part;
const soft = part => { part = within(part); return part * part * (3 - 2 * part); };
const passed = (time, from, to) => within((time - from) / (to - from));
const WHOLE = [0, 0, 1, 1];

const canvas = document.querySelector('canvas');
let gl, width, height, cut, shapes = {}, made = {}, sheets = {};

const CORNERS = `#version 300 es
in vec2 corner;
uniform vec4 rect;   // left, top, wide and high of the whole picture
out vec2 at, on;     // where in the picture, and where in the thing
void main() {
  on = corner;
  at = rect.xy + corner * rect.zw;
  gl_Position = vec4(at.x * 2.0 - 1.0, 1.0 - at.y * 2.0, 0.0, 1.0);
}`;
const HEAD = `#version 300 es
precision highp float;
in vec2 at, on;
out vec4 colour;
`;
const SHADERS = {
  // A piece of a recording, or a drawn sheet
  picture: HEAD + `uniform sampler2D film;
uniform vec4 part;      // left, top, wide and high of the recording
uniform float light, seen;
void main() { vec4 c = texture(film, part.xy + on * part.zw); colour = vec4(c.rgb * light * seen, c.a * seen); }`,
  // The same through a view that moves. Between the pixels it takes sixteen of them (Catmull and Rom), or the picture would be sharp and soft in turns
  moved: HEAD + `uniform sampler2D film;
uniform vec4 part;
void main() {
  vec2 many = vec2(textureSize(film, 0)), place = (part.xy + on * part.zw) * many, first = floor(place - 0.5) + 0.5, f = place - first;
  vec2 a = f * (-0.5 + f * (1.0 - 0.5 * f)), b = 1.0 + f * f * (-2.5 + 1.5 * f), c = f * (0.5 + f * (2.0 - 1.5 * f)), d = f * f * (-0.5 + 0.5 * f), m = b + c;
  vec2 before = (first - 1.0) / many, here = (first + c / m) / many, behind = (first + 2.0) / many;
  vec3 all = (texture(film, vec2(before.x, before.y)).rgb * a.x + texture(film, vec2(here.x, before.y)).rgb * m.x + texture(film, vec2(behind.x, before.y)).rgb * d.x) * a.y
    + (texture(film, vec2(before.x, here.y)).rgb * a.x + texture(film, here).rgb * m.x + texture(film, vec2(behind.x, here.y)).rgb * d.x) * m.y
    + (texture(film, vec2(before.x, behind.y)).rgb * a.x + texture(film, vec2(here.x, behind.y)).rgb * m.x + texture(film, behind).rgb * d.x) * d.y;
  colour = vec4(clamp(all, 0.0, 1.0), 1.0);
}`,
  // A window on the dark ground, with a thin line of light around it
  window: HEAD + `uniform sampler2D film;
uniform vec4 part, frame;    // of the recording, and where it stands, in pixels
uniform vec2 size;           // of the whole picture
uniform float unit, seen, shines;
uniform vec3 warm;
void main() {
  vec2 p = at * size, half_ = 0.5 * frame.zw, from = p - frame.xy - half_;
  float corner = 7.0 * unit, away = length(max(abs(from) - half_ + corner, 0.0)) + min(max(abs(from.x) - half_.x + corner, abs(from.y) - half_.y + corner), 0.0) - corner;
  float inside = clamp(0.5 - away, 0.0, 1.0), rim = exp(-pow((away - unit) / (1.3 * unit), 2.0)), glow = exp(-max(away, 0.0) / (22.0 * unit)) * (1.0 - inside);
  vec3 c = texture(film, part.xy + clamp((p - frame.xy) / frame.zw, 0.0, 1.0) * part.zw).rgb * inside * (1.0 - rim);
  colour = vec4((c + warm * (rim * (0.75 + 0.6 * shines) + glow * (0.13 + 0.4 * shines))) * seen, inside * seen);
}`,
  // The ground of the old drawing as the camera sees it that leans back. Its pixels stay sharp and have smooth edges.
  old: HEAD + `uniform sampler2D view, room;
uniform mat3 lies;
uniform vec2 size, corner;   // of the drawing of the whole room, and where our view begins in it
uniform float below, lean;    // the old camera stood so many dots lower. Its picture slides there while it leans back
uniform vec4 window;         // the old picture has the shape of an old television
uniform float lift, opens;
uniform vec3 near;           // the place that stays where it is when one is closer to it, and how much closer
vec3 drawn(sampler2D from, vec2 dots, vec2 one, vec2 many) {
  vec2 seam = floor(dots + 0.5);
  return texture(from, (seam + clamp((dots - seam) / one, -0.5, 0.5)) / many).rgb;
}
void main() {
  vec2 at = near.xy + (at - near.xy) / near.z;
  vec3 place = lies * vec3(at, 1.0);
  vec2 dots = place.xy / max(place.z, 1e-4) + vec2(0.0, below * (1.0 - lean)), seen = dots - vec2(0.0, below), one = max(fwidth(dots), 1e-4);
  vec2 there = dots + corner, inside = clamp(there / one + 0.5, 0.0, 1.0) * clamp((size - there) / one + 0.5, 0.0, 1.0);
  vec3 c = drawn(room, there, one, size) * inside.x * inside.y;
  if (all(greaterThan(seen, vec2(0.0))) && all(lessThan(seen, vec2(256.0, 224.0)))) c = drawn(view, seen, one, vec2(256.0, 224.0));
  c *= mix(1.0, lift, smoothstep(0.0, 0.06, max(c.r, c.g)));
  vec2 edge = clamp((at - window.xy) / fwidth(at) + 0.5, 0.0, 1.0) * clamp((window.xy + window.zw - at) / fwidth(at) + 0.5, 0.0, 1.0);
  colour = vec4(c * max(edge.x * edge.y, opens), 1.0);
}`,
  // Where the light has come the picture is ours. Its edge licks upwards as fire does.
  light: HEAD + `uniform sampler2D before, after, wakes;
uniform float front, time, glow;
uniform vec3 warm;
uniform vec2 shape, lamp;
uniform vec4 part;           // what one sees of the recording
float chance(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float cloud(vec2 p) {
  vec2 cell = floor(p), part = fract(p);
  part *= part * (3.0 - 2.0 * part);
  return mix(mix(chance(cell), chance(cell + vec2(1, 0)), part.x), mix(chance(cell + vec2(0, 1)), chance(cell + vec2(1, 1)), part.x), part.y) - 0.5;
}
void main() {
  vec2 p = at * shape;
  float when = texture(wakes, part.xy + at * part.zw).r + cloud(p * 5.0 + vec2(0.0, time * 1.5)) * 0.09 + cloud(p * 16.0 + vec2(time * 0.7, time * 2.6)) * 0.035;
  float dark = smoothstep(front - 0.09, front + 0.09, when), warmed = 1.0 - smoothstep(front + 0.02, front + 0.4, when);
  float edge = exp(-pow((when - front) / 0.07, 2.0)) * smoothstep(-0.14, 0.03, front) * (1.0 - smoothstep(0.85, 1.12, front));
  vec2 turned = vec2(at.x, 1.0 - at.y);
  vec3 old = texture(before, turned).rgb * mix(vec3(1.0), 0.95 + 0.4 * warm, warmed), ours = texture(after, turned).rgb;
  vec3 c = mix(ours, old, dark) + warm * edge * 0.16;
  c += warm * glow * exp(-dot((at - lamp) * shape, (at - lamp) * shape) * 90.0);
  colour = vec4(c, 1.0);
}`,
  // The finished picture, with a grain far finer than one step of its light, so that no dusk has bands
  out: HEAD + `uniform sampler2D film;
uniform float light, time;
float chance(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
void main() { colour = vec4(texture(film, vec2(at.x, 1.0 - at.y)).rgb * light + (chance(gl_FragCoord.xy + 5.588 * mod(time * 60.0, 64.0)) - 0.5) / 255.0, 1.0); }`,
};

function program(name) {
  if (shapes[name]) return shapes[name];
  const one = gl.createProgram();
  for (const [kind, text] of [[gl.VERTEX_SHADER, CORNERS], [gl.FRAGMENT_SHADER, SHADERS[name]]]) {
    const shader = gl.createShader(kind);
    gl.shaderSource(shader, text);
    gl.compileShader(shader);
    if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) throw new Error(name + ': ' + gl.getShaderInfoLog(shader));
    gl.attachShader(one, shader);
  }
  gl.bindAttribLocation(one, 0, 'corner');
  gl.linkProgram(one);
  const places = {};
  for (let i = 0; i < gl.getProgramParameter(one, gl.ACTIVE_UNIFORMS); ++i) {
    const {name: word, type} = gl.getActiveUniform(one, i);
    places[word] = [gl.getUniformLocation(one, word), type];
  }
  return shapes[name] = {one, places};
}
/** Draws a rectangle with one of the shaders. Pictures among the values are textures. */
function paint(name, values, rect = [0, 0, 1, 1], onto = null) {
  const {one, places} = program(name);
  gl.bindFramebuffer(gl.FRAMEBUFFER, onto?.frame ?? null);
  gl.viewport(0, 0, width, height);
  gl.useProgram(one);
  let unit = 0;
  for (const [word, value] of Object.entries({rect, ...values})) {
    if (!places[word]) continue;
    const [place, type] = places[word];
    if (type === gl.SAMPLER_2D) {
      gl.activeTexture(gl.TEXTURE0 + unit);
      gl.bindTexture(gl.TEXTURE_2D, value.texture ?? value);
      gl.uniform1i(place, unit++);
    } else if (type === gl.FLOAT_MAT3) gl.uniformMatrix3fv(place, false, value);
    else if (type === gl.FLOAT) gl.uniform1f(place, value);
    else gl[`uniform${value.length}fv`](place, value);
  }
  gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
}
function texture(linear = true) {
  const one = gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D, one);
  for (const name of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_2D, name, linear ? gl.LINEAR : gl.NEAREST);
  for (const name of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, name, gl.CLAMP_TO_EDGE);
  return one;
}
/** Something to draw onto. What is drawn into it lies upside down for OpenGL, so it is turned when it is read (all others begin at their top). */
function layer(name) {
  if (made[name]) return made[name];
  const one = texture(), frame = gl.createFramebuffer();
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, width, height, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
  gl.bindFramebuffer(gl.FRAMEBUFFER, frame);
  gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, one, 0);
  return made[name] = {texture: one, frame};
}

// ---- Recordings
const asked = new Map();
const ask = path => { if (!asked.has(path)) asked.set(path, fetch(path).then(async file => { if (!file.ok) throw new Error('not there: ' + path); return new Uint8Array(await file.arrayBuffer()); })); return asked.get(path); };
/** This picture of a recording as a texture, and its pixels */
async function film(name, number, wide = width, high = height, slot = name) {
  const path = `/film/${name.replaceAll('/', '+')}/${wide}x${high}/${number}`, pixels = await ask(path);
  asked.delete(path);
  const one = made['film ' + slot] ??= texture();
  gl.bindTexture(gl.TEXTURE_2D, one);
  gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGB8, wide, high, 0, gl.RGB, gl.UNSIGNED_BYTE, pixels);
  return {texture: one, pixels, wide, high};
}
/** What one sees of a recording now, [left, top, wide]: a part of it, or the way from one part to another, always as fast */
const view = ({part = [0, 0, 1], from, to}, time) => part[0].length ? part[0].map((value, i) => between(value, part[1][i], time / (to - from))) : part;
/** A picture of the shot's recording for that. It is asked for in the size in which its smallest part fills the picture, so nothing is ever enlarged */
const taken = (shot, name, number) => { const wide = Math.min(...[shot.part ?? [0, 0, 1]].flat(+!!shot.part?.[0].length).map(part => part[2])); return film(name, number, 2 * Math.round(width / wide / 2), 2 * Math.round(height / wide / 2)); };
const paintView = (one, [left, top, wide], onto) => wide === 1 ? paint('picture', {film: one, part: WHOLE, light: 1, seen: 1}, WHOLE, onto) : paint('moved', {film: one, part: [left, top, wide, wide]}, WHOLE, onto);
/** A canvas or a picture as a texture, once */
function sheet(name, draws, linear = true) {
  if (sheets[name]) return sheets[name];
  const drawn = draws(), one = texture(linear);
  gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, true);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, drawn);
  gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false);
  return sheets[name] = {texture: one, wide: drawn.width, high: drawn.height};
}
const easel = (wide, high) => { const one = Object.assign(document.createElement('canvas'), {width: Math.ceil(wide), height: Math.ceil(high)}); return [one, one.getContext('2d', {willReadFrequently: true})]; };
const picture = async path => { const file = await fetch(path); if (!file.ok) throw new Error('not there: ' + path); return createImageBitmap(await file.blob()); };

// ---- The old drawing lies on the floor of our picture (engine/view/camera.cpp, place_at). web/world.js does the same for the home page.
function floor({cos, sin, away, shift, across, down, height: high}) {
  const far = away - high * cos, up = shift + high * sin, side = (far * cos - up * sin) / across;
  return [[0, 0, 2 * side], [2 * sin / down, 2 * far / down, 0], [cos - sin / down, up - far / down, -side]].flatMap(([part, row, right]) => [128 * part + right, 112 * part + row, part]);
}
function tilted(lean, shape, rim, high) {
  const angle = lean * 34 * DEGREE, sin = Math.sin(angle), cos = Math.cos(angle), over = 34 * rim * lean, away = 460;
  const top = -112 * cos - over * sin, bottom = 112 * cos, far = away + 112 * sin - over * cos, near = away - 112 * sin, down = (far + near) / (bottom - top);
  return floor({cos, sin, away, shift: top + far / down, across: (far + (near - far) * 0.3) / 128 * Math.min(1, 4 / 3 / shape), down: down * Math.min(1, shape * 3 / 4), height: high * lean});
}

/** When the light comes to each place: near a lamp first, and to what is bright before what is dark. As much of the picture wakes in one moment as in another. */
function wakes({pixels, wide, high}, lamps) {
  const across = 128, down = Math.round(across * high / wide), size = across * down, STEPS = 2048, most = 0.75 * Math.hypot(across, down), step = wide / across;
  const bright = new Float32Array(size), late = new Uint16Array(size), counts = new Uint32Array(STEPS + 1), when = new Float32Array(size);
  for (let y = 0; y < down; ++y) for (let x = 0; x < across; ++x) {
    let sum = 0, many = 0;
    for (let v = 0; v < step; v += 5) for (let u = 0; u < step; u += 5) {
      const i = 3 * (Math.min(high - 1, Math.floor(y * step + v)) * wide + Math.min(wide - 1, Math.floor(x * step + u)));
      sum += 0.3 * pixels[i] + 0.55 * pixels[i + 1] + 0.15 * pixels[i + 2];
      ++many;
    }
    bright[y * across + x] = sum / many;
  }
  for (let y = 0; y < down; ++y) for (let x = 0; x < across; ++x) { // a little blurred, or each drop of the rain would light up
    let sum = 0, many = 0;
    for (let v = -2; v <= 2; ++v) for (let u = -2; u <= 2; ++u) if (x + u >= 0 && x + u < across && y + v >= 0 && y + v < down) { sum += bright[(y + v) * across + x + u]; ++many; }
    const i = y * across + x;
    late[i] = within((Math.min(...lamps.map(([x0, y0]) => Math.hypot(x + 0.5 - x0 * across, y + 0.5 - y0 * down))) / most - 0.42 * Math.sqrt(sum / many / 255) + 0.42) / 1.8) * (STEPS - 1);
    ++counts[late[i] + 1];
  }
  for (let i = 1; i <= STEPS; ++i) counts[i] += counts[i - 1];
  for (let i = 0; i < size; ++i) when[i] = counts[late[i]] / size;
  const one = made.wakes ??= texture();
  gl.bindTexture(gl.TEXTURE_2D, one);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.R16F, across, down, 0, gl.RED, gl.FLOAT, when);
  return one;
}

// ---- The name of the game, once in the pixels of the old picture and once as it is now
const LOGO = {wide: 1600, high: 728, first: 474};
let logo, texts;
function namePart(which) {
  return sheet('name ' + which, () => {
    const [one, pen] = easel(LOGO.wide, LOGO.high), first = new Path2D(), second = new Path2D();
    second.rect(700, 424, 200, 60);
    second.rect(0, LOGO.first, LOGO.wide, LOGO.high);
    first.rect(0, 0, LOGO.wide, 424);
    first.rect(0, 424, 700, 50);
    first.rect(900, 424, 700, 50);
    pen.clip(which === 'first' ? first : second);
    pen.drawImage(logo, 0, 0);
    return one;
  });
}
function oldName(wide, high) { // so many dots of the old picture
  return sheet(`old name ${wide}x${high}`, () => {
    const [small, pen] = easel(wide, high), [whole, first] = easel(LOGO.wide, LOGO.high);
    first.drawImage(logo, 0, 0);
    first.clearRect(700, 424, 200, 60);
    first.clearRect(0, LOGO.first, LOGO.wide, LOGO.high);
    pen.imageSmoothingQuality = 'high';
    pen.drawImage(whole, 0, 0, LOGO.wide, LOGO.first, 2, 2, wide - 4, high - 4);
    const all = pen.getImageData(0, 0, wide, high), {data} = all, there = new Uint8Array(wide * high), COLOURS = [[70, 36, 12], [176, 104, 32], [240, 192, 88], [255, 246, 214]];
    for (let i = 0; i < there.length; ++i) {
      const light = (0.3 * data[4 * i] + 0.55 * data[4 * i + 1] + 0.15 * data[4 * i + 2]) / 255;
      there[i] = data[4 * i + 3] > 120 && light > 0.22;
      const [r, g, b] = COLOURS[light < 0.4 ? 0 : light < 0.6 ? 1 : light < 0.82 ? 2 : 3];
      data.set([r, g, b, there[i] ? 255 : 0], 4 * i);
    }
    for (let y = 0; y < high; ++y) for (let x = 0; x < wide; ++x) { // a dark line around it, as letters over a picture had then
      const i = y * wide + x;
      if (!there[i] && [[1, 0], [-1, 0], [0, 1], [0, -1], [1, 1], [-1, -1], [1, -1], [-1, 1]].some(([u, v]) => there[(y + v) * wide + x + u] && x + u >= 0 && x + u < wide)) data.set([12, 10, 24, 255], 4 * i);
    }
    pen.putImageData(all, 0, 0);
    return small;
  }, false);
}
const over = (what, rect, seen, onto, light = 1) => {
  if (seen <= 0) return;
  gl.enable(gl.BLEND);
  gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  paint('picture', {film: what, part: [0, 0, 1, 1], light, seen}, rect, onto);
  gl.disable(gl.BLEND);
};

// ---- Words
/** One line in the letters of the title, with a soft shadow, so that one reads it on light and on dark */
function line(text) {
  return sheet('line ' + text, () => {
    const size = Math.round(height * 0.062), font = `600 ${size}px Cinzel`, [, probe] = easel(8, 8);
    probe.font = font;
    const [one, pen] = easel(probe.measureText(text).width + 2 * size, 2.4 * size);
    Object.assign(pen, {font, textAlign: 'center', textBaseline: 'middle', fillStyle: '#fff1d0', shadowColor: 'rgba(0,0,0,.9)', shadowBlur: 0.4 * size});
    for (let i = 0; i < 3; ++i) pen.fillText(text, one.width / 2, one.height / 2);
    return one;
  });
}
/** Drawings of one line, on a square of 100: what one plays it on */
const DRAWN = {
  computer: 'M12 18h76a4 4 0 0 1 4 4v44a4 4 0 0 1-4 4H12a4 4 0 0 1-4-4V22a4 4 0 0 1 4-4zM50 70v14M32 85h36',
  handheld: 'M14 28h72a10 10 0 0 1 10 10v24a10 10 0 0 1-10 10H14A10 10 0 0 1 4 62V38a10 10 0 0 1 10-10zM29 36h42v28H29zM16 44v12M10 50h12M84 44v.1M84 56v.1',
  phone: 'M33 8h34a7 7 0 0 1 7 7v70a7 7 0 0 1-7 7H33a7 7 0 0 1-7-7V15a7 7 0 0 1 7-7zM44 83h12',
  window: 'M12 18h76a5 5 0 0 1 5 5v54a5 5 0 0 1-5 5H12a5 5 0 0 1-5-5V23a5 5 0 0 1 5-5zM7 35h86M17 26.5v.1M26 26.5v.1M35 26.5v.1',
};
function sketch(pen, name, x, y, size, colour) {
  pen.save();
  pen.translate(x, y - size / 2);
  pen.scale(size / 100, size / 100);
  Object.assign(pen, {strokeStyle: colour, lineWidth: 5, lineCap: 'round', lineJoin: 'round'});
  pen.stroke(new Path2D(DRAWN[name]));
  pen.restore();
}
/** One row of names over the whole width, dark or, one at a time, in full light */
function names(row, number, lit, only = -1) {
  return sheet(`names ${number} ${lit} ${only}`, () => {
    const [one, pen] = easel(width, height), part = height / 1080, size = 46 * part, gap = 58 * part;
    Object.assign(pen, {font: `700 ${size}px Cinzel`, textBaseline: 'middle', fillStyle: lit ? '#ffe9bd' : '#8f97a6', shadowColor: 'rgba(0,0,0,.9)', shadowBlur: 12 * part});
    const wides = row.map(({text}) => pen.measureText(text).width);
    let x = (width - wides.reduce((sum, wide) => sum + wide, gap * (row.length - 1))) / 2;
    row.forEach(({text}, i) => { if (!lit || i === only) for (let k = 0; k < 2; ++k) pen.fillText(text, x, (936 + 62 * number) * part); x += wides[i] + gap; });
    return one;
  });
}
/** The last card. The name above it is the one of the title, which stays. The code leads to the address below it, the page of the game */
function card({name, address, systems}) {
  return sheet('card', () => {
    const [one, pen] = easel(width, height), part = height / 1080, middle = width / 2, left = 130 * part;
    Object.assign(pen, {textBaseline: 'middle', textAlign: 'center', shadowColor: 'rgba(0,0,0,.85)', shadowBlur: 14 * part, fillStyle: '#fff1d0', font: `700 ${Math.round(74 * part)}px Cinzel`});
    pen.fillText(name, middle, 418 * part);
    pen.textAlign = 'left';
    systems.forEach(([drawn, ...row], i) => { // the largest thing after the logo. What stands behind a line is smaller
      const y = (548 + 98 * i) * part;
      let x = left + 118 * part;
      sketch(pen, drawn, left, y, 80 * part, '#e8bf74');
      for (const text of row) {
        const [large, small] = text.split('|');
        Object.assign(pen, {font: `700 ${Math.round(70 * part)}px Cinzel`, fillStyle: '#fff1d0'});
        pen.fillText(large, x, y + 3 * part);
        x += pen.measureText(large).width + 52 * part;
        if (!small) continue;
        Object.assign(pen, {font: `400 ${Math.round(42 * part)}px "Alegreya Sans"`, fillStyle: '#c9d1de'});
        pen.fillText(small, x - 34 * part, y + 9 * part);
      }
    });
    const squares = code(`https://${address}/`), side = Math.max(1, Math.round(7 * part)), edge = 4 * side, whole = squares.length * side + 2 * edge, right = width - left - whole, top = 536 * part;
    pen.shadowBlur = 0;
    pen.fillStyle = '#fff';
    pen.fillRect(right, top, whole, whole);
    pen.fillStyle = '#0b0f18';
    squares.forEach((row, y) => row.forEach((on, x) => { if (on) pen.fillRect(Math.round(right + edge + x * side), Math.round(top + edge + y * side), side, side); }));
    Object.assign(pen, {textAlign: 'center', fillStyle: '#fff1d0', font: `700 ${Math.round(49 * part)}px "Alegreya Sans"`});
    pen.fillText(address, middle, 951 * part);
    Object.assign(pen, {fillStyle: '#9fabbd', font: `400 ${Math.round(26 * part)}px "Alegreya Sans"`});
    pen.fillText(texts.unofficial, middle, 1010 * part);
    return one;
  });
}

// ---- Shots
const KINDS = {
  /** A recording as it is */
  async film(shot, time, onto) {
    paintView(await taken(shot, shot.film, Math.round(time * RATE) + (shot.starts ?? 0)), view(shot, time), onto);
  },
  /** The walk through the old drawing, and through ours from the moment on in which his lamp lights it */
  async light(shot, time, onto) {
    const step = Math.round(time * RATE), [begins, ends] = shot.light, shape = width / height, name = shot.name, before = layer('before'), after = layer('after');
    const front = between(-0.1, 1.14, (shot.spreads ?? soft)(passed(time, begins, ends))) + 0.012 * Math.sin(time * 13) * Math.sin(time * 7.3);
    const lit = time >= begins - 0.035, whole = time >= ends + 0.15, [x0, y0, wide0] = view(shot, time);
    if (!whole) {
      const near = shot.near ?? {at: wide0 < 1 ? [x0 / (1 - wide0), y0 / (1 - wide0)] : [0.5, 0.5], scale: 1 / wide0, from: 1e3, to: 1e4}, closer = near.scale ** (1 - soft(passed(time, near.from, near.to)));
      const lean = soft(passed(time, begins, between(begins, ends, 0.86))), view = await film(shot.old, step + shot.first, 256, 224), track = shot.track;
      const [left, top] = track ? track.camera[Math.min(track.camera.length - 1, step + shot.first)] : [0, 0];
      paint('old', {view, room: track ? track.room : view, size: track ? [track.room.wide, track.room.high] : [256, 224], corner: [left, top], lies: tilted(lean, shape, shot.rim ?? 1, shot.high ?? 0), lift: shot.lift ?? 1, below: shot.below ?? 0, lean,
        window: [0.5 - 2 / 3 / shape, 0, 4 / 3 / shape, 1], opens: 0,
        near: [...near.at, closer]}, [0, 0, 1, 1], before);
      const glimpse = shot.glimpse, shows = glimpse && time >= glimpse.at ? 1 - soft(passed(time, glimpse.at + glimpse.holds, glimpse.at + glimpse.holds + glimpse.fades)) : 0;
      if (shows > 0) { // our forest in a lightning, with him on the same spot and as close
        const part = [0, 1].map(i => glimpse.stands[i] - (near.at[i] + (glimpse.was[i] - near.at[i]) * closer) / closer), one = await film(glimpse.film, step - glimpse.starts, 1.5 * width, 1.5 * height);
        gl.enable(gl.BLEND);
        gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
        paint('picture', {film: one, part: [...part, 1 / closer, 1 / closer], light: glimpse.light, seen: shows}, [0, 0, 1, 1], before);
        gl.disable(gl.BLEND);
      }
      if (name) {
        const dots = [4 * height / 3 / 256, height / 224], wide = Math.round(name.wide * width / dots[0]), high = Math.round(name.wide * width * LOGO.first / LOGO.wide / dots[1]);
        const left_ = Math.round((width / 2 - 2 * height / 3) / dots[0]) , x = (width / 2 - wide * dots[0] / 2) / width, y = Math.round(name.top * height / dots[1]) * dots[1] / height;
        over(oldName(wide, high), [x, y, wide * dots[0] / width, high * dots[1] / height], soft(passed(time, name.comes, name.comes + 0.5)), before);
      }
      if (!lit) return paint('picture', {film: before, part: [0, 1, 1, -1], light: 1, seen: 1}, [0, 0, 1, 1], onto);
    }
    const ours = await taken(shot, shot.ours, step - shot.starts);
    paintView(ours, [x0, y0, wide0], after);
    const melts = shot.melts, left = melts && time >= melts.at ? 1 - soft(passed(time, melts.at, melts.at + melts.for)) : 0;
    if (left > 0) over(await film(melts.film, step - melts.starts), [0, 0, 1, 1], left, after);
    if (name) {
      const rect = [0.5 - name.wide / 2, name.top, name.wide, name.wide * width * LOGO.high / LOGO.wide / height], joins = soft(passed(time, name.joins, name.joins + 0.5)), stays = 1 - soft(passed(time, name.goes, name.goes + 0.33));
      over(namePart('first'), rect, stays, after);
      over(namePart('second'), rect, joins * stays, after, 1 + 0.6 * (1 - passed(time, name.joins, name.joins + 0.9)) * joins);
    }
    if (whole) return paint('picture', {film: after, part: [0, 1, 1, -1], light: 1, seen: 1}, [0, 0, 1, 1], onto);
    const flare = passed(time, begins - 0.035, begins + 0.05) * (1 - soft(passed(time, begins + 0.1, begins + 0.9)));
    paint('light', {before, after, wakes: wakes(ours, shot.lamps), front, time, glow: name ? 0.55 * flare : 0, warm: shot.warm ?? WARM, shape: [1, height / width],
      part: [x0, y0, wide0, wide0], lamp: [(shot.lamps[0][0] - x0) / wide0, (shot.lamps[0][1] - y0) / wide0]}, WHOLE, onto);
  },
  /** Recordings of the same steps. At each of these moments the light goes over the picture and leaves the next one of them */
  async turns(shot, time, onto) {
    const number = Math.round(time * RATE) + (shot.starts ?? 0), many = shot.at.filter(at => time >= at).length, comes = many ? passed(time, shot.at[many - 1], shot.at[many - 1] + shot.takes) : 1;
    const now = await taken(shot, shot.films[many], number), [left, top, wide] = view(shot, time);
    if (comes >= 1) return paintView(now, [left, top, wide], onto);
    const before = layer('before'), after = layer('after');
    paintView(await taken(shot, shot.films[many - 1], number), [left, top, wide], before);
    paintView(now, [left, top, wide], after);
    paint('light', {before, after, wakes: wakes(now, shot.lamps), front: between(-0.1, 1.14, comes), time, glow: 0, warm: shot.warm ?? WARM, shape: [1, height / width],
      part: [left, top, wide, wide], lamp: [(shot.lamps[0][0] - left) / wide, (shot.lamps[0][1] - top) / wide]}, WHOLE, onto);
  },
  /** Recordings in windows of their own, each in its shape: {film, at: when it lights up, frame: [left, top, wide, high] of a picture 1080 high} */
  async windows(shot, time, onto) {
    dark(onto);
    for (const {film: name, at, frame, starts = 0} of shot.windows) {
      if (time < at) continue;
      const place = frame.map(value => value * height / 1080), one = await film(name, Math.round(time * RATE) + starts, 2 * Math.round(place[2] / 2), 2 * Math.round(place[3] / 2));
      onDark(one, WHOLE, place, soft(passed(time, at, at + 0.25)), 1 - soft(passed(time, at, at + 0.7)), onto);
    }
  },
  /** One recording of a program whose window changes its shape (film.py, PULLED). Its places stand in a list, and below it the systems light up that have such a screen */
  async shapes(shot, time, onto) {
    const number = Math.round(time * RATE) + (shot.starts ?? 0), places = shot.track.places, [left, top, wide, high] = places[Math.min(number, places.length - 1)], since = shot.beats.findLast(beat => time >= beat) ?? 0;
    dark(onto);
    onDark(await film(shot.film, number), [left, top, wide, high], [left * width, top * height, wide * width, high * height], 1, 1 - soft(passed(time, since, since + 0.6)), onto);
    for (const [i, row] of shot.names.entries()) over(names(row, i, false), WHOLE, 0.3, onto);
    for (const [i, row] of shot.names.entries()) for (const [k, {at}] of row.entries()) over(names(row, i, true, k), WHOLE, soft(passed(time, at, at + 0.2)), onto);
  },
  /** The last card. The title of the game stops and gets dark, only its name stays as it is, and the rest comes below it */
  async card(shot, time, onto) {
    paint('picture', {film: await film(shot.film, shot.still), part: WHOLE, light: between(1, shot.light, soft(passed(time, 0, 0.6))), seen: 1}, WHOLE, onto);
    over(sheet('name', () => logo), [604 / 1920, 17 / 1080, 712 / 1920, 712 * LOGO.high / LOGO.wide / 1080], 1, onto);
    over(card(shot), WHOLE, soft(passed(time, 0.2, 0.75)), onto);
  },
};
const WARM = [1, 0.72, 0.4];
const dark = onto => { gl.bindFramebuffer(gl.FRAMEBUFFER, onto?.frame ?? null); gl.clearColor(0.016, 0.02, 0.03, 1); gl.clear(gl.COLOR_BUFFER_BIT); };
function onDark(one, part, frame, seen, shines, onto) {
  gl.enable(gl.BLEND);
  gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  paint('window', {film: one, part, frame, size: [width, height], unit: height / 1080, seen, shines, warm: [1, 0.83, 0.55]}, WHOLE, onto);
  gl.disable(gl.BLEND);
}

// ---- What render.mjs calls
window.begin = async (name, wide, high) => {
  cut = CUTS[name];
  if (!cut) throw new Error('no such cut: ' + name);
  [canvas.width, canvas.height] = [width, height] = [wide, high];
  gl = canvas.getContext('webgl2', {antialias: false, alpha: false, depth: false, preserveDrawingBuffer: true});
  gl.getExtension('EXT_color_buffer_float');
  gl.getExtension('OES_texture_float_linear');
  gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
  gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([0, 0, 1, 0, 0, 1, 1, 1]), gl.STATIC_DRAW);
  gl.enableVertexAttribArray(0);
  gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
  logo = await picture('/game/pictures/sNovaLogo.png');
  texts = await (await fetch('/game/text/site.en.json')).json();
  await Promise.all(['600 40px Cinzel', '700 40px Cinzel', '400 40px "Alegreya Sans"', '700 40px "Alegreya Sans"'].map(font => document.fonts.load(font)));
  for (const shot of cut.shots) if (shot.along) {
    const track = await (await fetch(`/kept/${shot.along}.json`)).json(), room = track.places ? null : await picture(`/kept/${shot.along}.png`);
    shot.track = {...track, room: room && sheet(shot.along, () => room)};
  }
  return {length: Math.round(cut.seconds * RATE)};
};
async function compose(number) {
  const time = number / RATE, shot = cut.shots.find(({from, to}) => time >= from && time < to) ?? cut.shots.at(-1);
  const since = time - shot.from, left = shot.to - time, whole = layer('whole');
  await KINDS[shot.kind](shot, since, whole);
  if (shot.says) { // one line below the middle, never less than a second and a half
    const {text, from, to} = shot.says, one = line(text), wide = one.wide / width, high = one.high / height;
    over(one, [0.5 - wide / 2, 0.86 - high / 2, wide, high], soft(passed(since, from, from + 0.3)) * (1 - soft(passed(since, to - 0.3, to))), whole);
  }
  paint('out', {film: whole, light: (shot.comes ? soft(passed(since, 0, shot.comes)) : 1) * (shot.goes ? soft(passed(left, 0, shot.goes)) : 1), time});
}
const pixels = () => { const all = new Uint8Array(width * height * 4); gl.readPixels(0, 0, width, height, gl.RGBA, gl.UNSIGNED_BYTE, all); return all; };
const give = body => fetch('/out', {method: 'POST', body}).then(answer => { if (!answer.ok) throw new Error('not taken'); });
window.draw = async number => { await compose(number); await give(pixels()); };
window.run = async (from, to) => {
  let last = Promise.resolve();
  for (let number = from; number < to; ++number) {
    await compose(number);
    const all = pixels();
    await last;
    last = give(all);
  }
  await last;
};
window.ready = true;
