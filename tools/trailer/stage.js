// Draws any picture of a cut (cuts.js) and gives it back to render.mjs. Everything here only depends on the number of the picture, so a cut looks the same
// every time, and each second of it can be drawn alone.
import {CUTS} from './cuts.js';
import {code} from '../../web/code.js';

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
  // A picture through a lens that is set to one place, a soft box [middle across, middle down, half its width, half its height]: there it is crisp, and around it
  // everything goes soft. Four lamps stand in it with the light around them
  lens: HEAD + `uniform sampler2D film;
uniform vec4 part, set, two, more;
uniform float unit, time;
uniform vec2 size;
float lamp(vec2 where, float number) {
  float away = length((at - where) * size) / unit;
  return (0.5 * exp(-away * away / 900.0) + 0.26 * exp(-away / 78.0)) * (1.0 + 0.07 * sin(time * 7.3 + number * 2.1) + 0.05 * sin(time * 11.9 + number * 4.7));
}
void main() {
  vec2 place = part.xy + on * part.zw, one = part.zw / size, off = (at - set.xy) / set.zw;
  float away = pow(dot(off * off, off * off), 0.25), far = smoothstep(1.0, 2.1, away) * 11.0 * unit;
  vec3 all = texture(film, place).rgb, near = vec3(0.0);
  for (int i = 0; i < 8; ++i) { float turn = 0.7854 * float(i); near += texture(film, place + vec2(cos(turn), sin(turn)) * 2.2 * unit * one).rgb; }
  vec3 crisp = clamp(all + 0.85 * (all - near / 8.0), 0.0, 1.0), soft = all;
  for (int i = 1; i < 48; ++i) { float turn = 2.39996 * float(i); soft += texture(film, place + vec2(cos(turn), sin(turn)) * sqrt(float(i) / 47.0) * far * one).rgb; }
  vec3 light = vec3(1.0, 0.72, 0.4) * (lamp(two.xy, 0.0) + lamp(two.zw, 1.0) + lamp(more.xy, 2.0) + lamp(more.zw, 3.0));
  colour = vec4(1.0 - (1.0 - mix(crisp, soft / 48.0, clamp(far / (2.0 * unit), 0.0, 1.0))) * (1.0 - min(light, 1.0)), 1.0);
}`,
  // Words and signs. They come out of the middle with a light at the edge of what is there, and another light can pass over them (`sweep`, a place across the picture)
  letters: HEAD + `uniform sampler2D film;
uniform vec4 rect;
uniform float come, seen, sweep;
void main() {
  vec4 c = texture(film, on);
  float away = abs(on.x - 0.5) * 2.0, front = come * 1.35, there = 1.0 - smoothstep(front - 0.35, front, away);
  float edge = exp(-pow((away - front + 0.2) / 0.16, 2.0)) * (1.0 - come), passes = exp(-pow((at.x + 0.12 * (at.y - rect.y) - sweep) / 0.02, 2.0));
  colour = vec4(c.rgb + vec3(1.0, 0.86, 0.6) * c.a * (0.9 * edge + 0.5 * passes), c.a) * there * seen;
}`,
  // Nothing but the light of a picture, far behind everything: a tiny copy of it, made so wide and so soft (a B-spline) that it has no edges
  spread: HEAD + `uniform sampler2D film;
uniform vec4 part;
uniform float light;
void main() {
  vec2 many = vec2(textureSize(film, 0)), place = (part.xy + on * part.zw) * many, first = floor(place - 0.5) + 0.5, f = place - first, n = 1.0 - f;
  vec2 a = n * n * n / 6.0, b = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0, d = f * f * f / 6.0, c = 1.0 - a - b - d, g = a + b, h = c + d;
  vec2 low = part.xy * many + 0.5, high = (part.xy + part.zw) * many - 0.5, p = clamp(first - 1.0 + b / g, low, high) / many, q = clamp(first + 1.0 + d / h, low, high) / many, from = at - 0.5;
  vec3 all = (texture(film, p).rgb * g.x + texture(film, vec2(q.x, p.y)).rgb * h.x) * g.y + (texture(film, vec2(p.x, q.y)).rgb * g.x + texture(film, q).rgb * h.x) * h.y;
  colour = vec4(all * light * (1.0 - 1.5 * dot(from, from)) + vec3(0.010, 0.014, 0.022), 1.0);
}`,
  // A window in front of that light, with a shadow behind it and a thin line of gold around it
  window: HEAD + `uniform sampler2D film;
uniform vec4 part, frame;    // of the recording, and where it stands, in pixels
uniform vec2 size;           // of the whole picture
uniform float unit, seen, shines;
uniform vec3 warm;
void main() {
  vec2 p = at * size, half_ = 0.5 * frame.zw, from = p - frame.xy - half_;
  float corner = 7.0 * unit, away = length(max(abs(from) - half_ + corner, 0.0)) + min(max(abs(from.x) - half_.x + corner, abs(from.y) - half_.y + corner), 0.0) - corner;
  float inside = clamp(0.5 - away, 0.0, 1.0), rim = clamp(1.6 * unit - abs(away - 1.6 * unit) + 0.5, 0.0, 1.0), glow = exp(-max(away, 0.0) / (22.0 * unit)) * (1.0 - inside);
  float dark = 0.62 * exp(-max(away, 0.0) / (30.0 * unit)) * (1.0 - inside), high = clamp((p.y - frame.y) / frame.w, 0.0, 1.0);
  vec3 c = texture(film, part.xy + clamp((p - frame.xy) / frame.zw, 0.0, 1.0) * part.zw).rgb * inside * (1.0 - rim), gold = mix(vec3(1.0, 0.93, 0.74), vec3(0.80, 0.58, 0.29), high);
  colour = vec4((c + gold * rim * (1.0 + 0.5 * shines) + warm * glow * 0.42 * shines) * seen, max(max(inside, rim), dark) * seen);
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

// ---- Words. All of them are gold capitals with wide gaps between two thin lines, on a picture that gets dark towards its lower edge
const GOLD = ['#fffbee', '#ffe9b6', '#e3b061'], LINE = '#e8bf74', WORDS = 0.872;
const gold = (pen, top, bottom) => { const all = pen.createLinearGradient(0, top, 0, bottom); GOLD.forEach((one, i) => all.addColorStop(i / 2, one)); return all; };
/** Capitals in gold, their middle at `y`. It gives back how wide they are */
function capitals(pen, text, x, y, size, gap, {weight = 600, fill, align = 'center', shadow = true} = {}) {
  Object.assign(pen, {font: `${weight} ${size}px Cinzel`, letterSpacing: `${gap}px`, textBaseline: 'alphabetic', textAlign: 'left'});
  const high = pen.measureText('H').actualBoundingBoxAscent, wide = pen.measureText(text).width - gap, left = x - (align === 'center' ? wide / 2 : 0);
  if (shadow) {
    Object.assign(pen, {fillStyle: '#0b0805', shadowColor: 'rgba(2,6,8,.95)', shadowBlur: 0.3 * size, shadowOffsetY: 0.03 * size});
    for (let i = 0; i < 2; ++i) pen.fillText(text, left, y + high / 2);
    Object.assign(pen, {shadowColor: 'transparent', shadowBlur: 0, shadowOffsetY: 0});
  }
  pen.fillStyle = fill ?? gold(pen, y - high / 2, y + high / 2);
  pen.fillText(text, left, y + high / 2);
  pen.letterSpacing = '0px';
  return wide;
}
function diamond(pen, x, y, size, colour) {
  pen.save();
  Object.assign(pen, {fillStyle: colour, shadowColor: colour, shadowBlur: size});
  pen.beginPath();
  for (const [u, v] of [[0, -1], [1, 0], [0, 1], [-1, 0]]) pen.lineTo(x + u * size, y + v * size);
  pen.fill();
  pen.restore();
}
/** A line that ends in nothing, from its bright end `x` on, so far to the right or to the left */
function fading(pen, x, y, far, thick) {
  const all = pen.createLinearGradient(x, 0, x + far, 0);
  all.addColorStop(0, LINE);
  all.addColorStop(1, 'rgba(232,191,116,0)');
  pen.fillStyle = all;
  pen.fillRect(Math.min(x, x + far), Math.round(y - thick / 2), Math.abs(far), Math.max(1, Math.round(thick)));
}
/** One line of them. ' · ' becomes a diamond. `marks` are the colours of those at both ends, half of them on each side */
function words({text, marks = [LINE, LINE], size = 50, long = 200}) {
  return sheet('words ' + text, () => {
    const part = height / 1080, type = size * part, gap = 0.14 * type, middle = 0.9 * type, pieces = text.toUpperCase().split(' · '), [, probe] = easel(8, 8);
    Object.assign(probe, {font: `600 ${type}px Cinzel`, letterSpacing: `${gap}px`});
    const wides = pieces.map(piece => probe.measureText(piece).width - gap), space = 1.7 * type, all = wides.reduce((sum, wide) => sum + wide, space * (pieces.length - 1)), side = 0.9 * type, half = marks.length / 2, apart = 0.62 * type;
    const [one, pen] = easel(all + 2 * (side + long * part + apart * (half - 1)) + 2 * type, 2 * middle), centre = one.width / 2;
    let x = centre - all / 2;
    pieces.forEach((piece, i) => {
      capitals(pen, piece, x, middle, type, gap, {align: 'left'});
      x += wides[i] + space;
      if (i < pieces.length - 1) diamond(pen, x - space / 2, middle, 0.13 * type, LINE);
    });
    for (const way of [-1, 1]) {
      const own = way < 0 ? marks.slice(0, half).reverse() : marks.slice(half);
      own.forEach((colour, i) => diamond(pen, centre + way * (all / 2 + side + i * apart), middle, 0.15 * type, colour));
      fading(pen, centre + way * (all / 2 + side + (half - 1) * apart + 0.36 * type), middle, way * long * part, 2 * part);
    }
    return one;
  });
}
/** The picture gets dark towards an edge: how dark at which height */
const shade = (name, stops) => sheet('shade ' + name, () => {
  const [one, pen] = easel(4, 512), all = pen.createLinearGradient(0, 0, 0, 512);
  for (const [at, dark] of stops) all.addColorStop(at, `rgba(3,8,11,${dark})`);
  pen.fillStyle = all;
  pen.fillRect(0, 0, 4, 512);
  return one;
});
const write = (what, rect, come, onto, seen = 1, sweep = -1) => {
  if (come <= 0 || seen <= 0) return;
  gl.enable(gl.BLEND);
  gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  paint('letters', {film: what, come, seen, sweep}, rect, onto);
  gl.disable(gl.BLEND);
};
/** The middle of a sheet at this height of a picture that is 1080 high */
const centred = (one, y, x = 960) => [x / 1920 - one.wide / width / 2, y / 1080 - one.high / height / 2, one.wide / width, one.high / height];

// ---- The systems. Drawings of one line on a square of 100, our own: what one plays it on
const SIGNS = {
  computer: 'M12 17h76a4 4 0 0 1 4 4v46a4 4 0 0 1-4 4H12a4 4 0 0 1-4-4V21a4 4 0 0 1 4-4zM50 71v14M32 86h36',
  laptop: 'M24 22h52a4 4 0 0 1 4 4v42H20V26a4 4 0 0 1 4-4zM6 68h88c0 7-4 11-10 11H16C10 79 6 75 6 68z',
  terminal: 'M13 17h74a5 5 0 0 1 5 5v56a5 5 0 0 1-5 5H13a5 5 0 0 1-5-5V22a5 5 0 0 1 5-5zM25 37l14 13-14 13M49 64h24',
  deck: 'M15 27h70a12 12 0 0 1 12 12v22a12 12 0 0 1-12 12H15A12 12 0 0 1 3 61V39a12 12 0 0 1 12-12zM28 36h44v28H28zM15.500 40a4 4 0 1 0 .01 0zM84.500 40a4 4 0 1 0 .01 0zM12.500 58h6M81.500 58h6',
  handheld: 'M28 6h44a7 7 0 0 1 7 7v68a13 13 0 0 1-13 13H28a7 7 0 0 1-7-7V13a7 7 0 0 1 7-7zM32 17h36v28H32zM39 58v16M31 66h16M64 60v.1M59 71v.1',
  phone: 'M34 7h32a7 7 0 0 1 7 7v72a7 7 0 0 1-7 7H34a7 7 0 0 1-7-7V14a7 7 0 0 1 7-7zM50 17v.1',
  slim: 'M34 7h32a9 9 0 0 1 9 9v68a9 9 0 0 1-9 9H34a9 9 0 0 1-9-9V16a9 9 0 0 1 9-9zM44 17h12M42 84h16',
  tablet: 'M20 9h60a7 7 0 0 1 7 7v68a7 7 0 0 1-7 7H20a7 7 0 0 1-7-7V16a7 7 0 0 1 7-7zM42 82h16',
  globe: 'M50 9a41 41 0 1 0 .01 0zM11 37h78M11 63h78M50 9c-26 23-26 59 0 82M50 9c26 23 26 59 0 82',
};
const ROW = {signs: 893, names: 949, size: 56, type: 28, gap: 34, apart: 60};
/** The row of all systems: everyone in the dark, or only one of them in the light. In front of a new group stands a thin line */
function systems(groups, only = -1) {
  return sheet(`systems ${only}`, () => {
    const part = height / 1080, [one, pen] = easel(width, 130 * part), font = `700 ${ROW.type * part}px "Alegreya Sans"`, top = ROW.signs - 40;
    Object.assign(pen, {font, letterSpacing: `${0.6 * part}px`, textBaseline: 'middle', textAlign: 'center', lineCap: 'round', lineJoin: 'round'});
    const wides = groups.map(group => group.map(([, name]) => Math.max(pen.measureText(name).width, ROW.size * part)));
    let x = (width - wides.flat().reduce((sum, wide) => sum + wide, 0) - part * groups.reduce((sum, group) => sum + ROW.gap * (group.length - 1), ROW.apart * (groups.length - 1))) / 2, number = 0;
    groups.forEach((group, i) => {
      if (i && only < 0) {
        const all = pen.createLinearGradient(0, 0, 0, 120 * part);
        [[0, 0], [0.3, 0.8], [0.7, 0.8], [1, 0]].forEach(([at, seen]) => all.addColorStop(at, `rgba(232,191,116,${seen})`));
        pen.fillStyle = all;
        pen.fillRect(Math.round(x - ROW.apart * part / 2), 0, Math.max(1, Math.round(1.5 * part)), 120 * part);
      }
      group.forEach(([sign, name], k) => {
        const lit = number++ === only, middle = x + wides[i][k] / 2, size = ROW.size * part;
        if (lit || only < 0) {
          Object.assign(pen, {shadowColor: lit ? 'rgba(2,6,8,.95)' : 'transparent', shadowBlur: lit ? 9 * part : 0, fillStyle: lit ? '#fff3d6' : '#7f8a99'});
          for (let n = 0; n < 1 + lit; ++n) pen.fillText(name, middle, (ROW.names - top) * part);
          pen.save();
          pen.translate(middle - size / 2, (ROW.signs - top) * part - size / 2);
          pen.scale(size / 100, size / 100);
          Object.assign(pen, {strokeStyle: lit ? '#f3c97e' : '#7f8a99', lineWidth: 5});
          for (let n = 0; n < 1 + lit; ++n) pen.stroke(new Path2D(SIGNS[sign]));
          pen.restore();
        }
        x += wides[i][k] + (k < group.length - 1 ? ROW.gap : ROW.apart) * part;
      });
    });
    return one;
  });
}
/** `since(at)`: how much of the light has come for the one that is asked for at this second */
function paintSystems(groups, since, onto) {
  const rect = [0, (ROW.signs - 40) / 1080, 1, Math.ceil(130 * height / 1080) / height];
  over(systems(groups), rect, 0.5, onto);
  groups.flat().forEach(([, , at], i) => { const come = since(at); over(systems(groups, i), rect, come, onto, 1 + 0.9 * (1 - come)); });
}

// ---- The last card
/** The outline of the game's own panels: a box whose corners are cut */
const panel = (x, y, wide, high, cut) => { const one = new Path2D(); for (const [u, v] of [[cut, 0], [wide - cut, 0], [wide, cut], [wide, high - cut], [wide - cut, high], [cut, high], [0, high - cut], [0, cut]]) one.lineTo(x + u, y + v); one.closePath(); return one; };
/** What one can do now, on a plate of gold */
function plate(text) {
  return sheet('plate ' + text, () => {
    const part = height / 1080, type = 39 * part, gap = 0.13 * type, high = 72 * part, edge = 44 * part, [, probe] = easel(8, 8);
    Object.assign(probe, {font: `700 ${type}px Cinzel`, letterSpacing: `${gap}px`});
    const wide = probe.measureText(text.toUpperCase()).width - gap + 108 * part, [one, pen] = easel(wide + 2 * edge, high + 2 * edge), all = pen.createLinearGradient(0, edge, 0, edge + high);
    [[0, '#fff0c4'], [0.45, '#f6cf83'], [1, '#c98c3c']].forEach(([at, colour]) => all.addColorStop(at, colour));
    Object.assign(pen, {fillStyle: all, shadowColor: 'rgba(255,186,92,.5)', shadowBlur: 34 * part});
    pen.fill(panel(edge, edge, wide, high, 13 * part));
    Object.assign(pen, {shadowColor: 'transparent', shadowBlur: 0, strokeStyle: 'rgba(92,52,14,.75)', lineWidth: 1.6 * part});
    pen.stroke(panel(edge + 7 * part, edge + 7 * part, wide - 14 * part, high - 14 * part, 9 * part));
    for (const x of [edge + 31 * part, edge + wide - 31 * part]) diamond(pen, x, edge + high / 2, 5.5 * part, '#7a4716');
    capitals(pen, text.toUpperCase(), one.width / 2, edge + high / 2, type, gap, {weight: 700, fill: '#2b1706', shadow: false});
    return one;
  });
}
/** A line of small letters */
const small = (text, size, colour, weight = 700, gap = 0.4) => sheet('small ' + text, () => {
  const part = height / 1080, type = size * part, font = `${weight} ${type}px "Alegreya Sans"`, rows = text.split('\n'), [, probe] = easel(8, 8);
  Object.assign(probe, {font, letterSpacing: `${gap * part}px`});
  const [one, pen] = easel(Math.max(...rows.map(row => probe.measureText(row).width)) + 2 * type, (0.6 + 1.24 * rows.length) * type);
  Object.assign(pen, {font, letterSpacing: `${gap * part}px`, textBaseline: 'middle', textAlign: rows.length > 1 ? 'left' : 'center', fillStyle: colour, shadowColor: 'rgba(2,6,8,.95)', shadowBlur: 0.35 * type});
  for (let n = 0; n < 2; ++n) rows.forEach((row, i) => pen.fillText(row, rows.length > 1 ? type : one.width / 2, (0.92 + 1.24 * i) * type));
  return one;
});
/** The code that a phone reads, on a light panel with a line of gold */
const square = address => sheet('code', () => {
  const part = height / 1080, rows = code(`https://${address}/`), side = Math.round(5 * part), whole = (rows.length + 5) * side, cut = 9 * part, edge = 14 * part, [one, pen] = easel(whole + 2 * edge, whole + 2 * edge);
  Object.assign(pen, {fillStyle: '#f6ebd2', shadowColor: 'rgba(2,6,8,.9)', shadowBlur: 12 * part});
  pen.fill(panel(edge, edge, whole, whole, cut));
  Object.assign(pen, {shadowColor: 'transparent', strokeStyle: LINE, lineWidth: 2 * part});
  pen.stroke(panel(edge, edge, whole, whole, cut));
  pen.fillStyle = '#1b1108';
  rows.forEach((row, y) => row.forEach((on, x) => { if (on) pen.fillRect(Math.round(edge + 2.5 * side) + x * side, Math.round(edge + 2.5 * side) + y * side, side, side); }));
  return one;
});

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
  /** Recordings in windows of their own, one before the other: {film, at: when it lights up, frame: [left, top, wide, high] of a picture 1080 high, part: what one sees of it}. Below each stand the marks of its hero */
  async windows(shot, time, onto) {
    const [first] = shot.windows;
    paint('spread', {film: await film(first.film, Math.round(time * RATE) + (first.starts ?? 0), 32, 18, 'spread'), part: WHOLE, light: 0.42 * soft(passed(time, 0, 0.4))}, WHOLE, onto);
    for (const [i, {film: name, at, frame, starts = 0, part = [0, 0, 1]}] of shot.windows.entries()) {
      if (time < at) continue;
      const place = frame.map(value => value * height / 1080), one = await film(name, Math.round(time * RATE) + starts, ...[2, 3].map(k => 2 * Math.round(place[k] / part[2] / 2)));
      onDark(one, [...part, part[2]], place, soft(passed(time, at, at + 0.25)), 1 - soft(passed(time, at, at + 0.7)), onto);
      const hero = shot.track.places[i], sign = heroes(hero, Array(hero + 1).fill(shot.colours[hero])); // as many of his marks as the game gives him
      over(sign, centred(sign, frame[1] + frame[3] + 1.6, frame[0] + frame[2] / 2), soft(passed(time, at + 0.1, at + 0.4)), onto);
    }
  },
  /** One recording of a program whose window changes its shape (film.py, PULLED). Its places stand in a list, and below it the systems light up that have such a screen */
  async shapes(shot, time, onto) {
    const number = Math.round(time * RATE) + (shot.starts ?? 0), places = shot.track.places, [left, top, wide, high] = places[Math.min(number, places.length - 1)], since = shot.beats.findLast(beat => time >= beat) ?? 0;
    const whole = soft((wide - 0.9) / 0.1), one = await film(shot.film, number);
    paint('spread', {film: await film(shot.film, number, 96, 54, 'spread'), part: [left, top, wide, high], light: 0.4}, WHOLE, onto);
    if (whole < 1) onDark(one, [left, top, wide, high], [left * width, top * height, wide * width, high * height], 1, (1 - soft(passed(time, since, since + 0.6))) * (1 - whole), onto);
    else paint('picture', {film: one, part: WHOLE, light: 1, seen: 1}, WHOLE, onto);
    over(FOOT(), WHOLE, whole, onto);
    paintSystems(shot.systems, at => soft(passed(time, at, at + 0.35)), onto);
  },
  /** The last card. From the lamps of the heroes the light goes over the title of the game, whose name stays, and below it comes what one can do now */
  async card(shot, time, onto) {
    const number = Math.round(time * RATE), ours = await taken(shot, shot.film, number + (shot.starts ?? 0)), [left, top, wide] = view(shot, time), comes = passed(time, 0, shot.takes), after = comes < 1 ? layer('after') : onto;
    const lit = shot.lamps.flatMap(([x, y]) => [(x - left) / wide, (y - top) / wide]);
    paint('lens', {film: ours, part: [left, top, wide, wide], set: shot.lens, two: lit.slice(0, 4), more: lit.slice(4), time, unit: height / 1080, size: [width, height]}, WHOLE, after);
    over(TOP(), WHOLE, 1, after);
    over(FOOT(), WHOLE, 1, after);
    const grows = soft(passed(time, shot.takes - 0.1, shot.takes + 0.9)), across = between(712, 800, grows), name = sheet('name', () => { const [one, pen] = easel(800 * height / 1080, 364 * height / 1080); pen.imageSmoothingQuality = 'high'; pen.drawImage(logo, 0, 0, one.width, one.height); return one; });
    write(name, [0.5 - across / 3840, between(17, 28, grows) / 1080, across / 1920, across * LOGO.high / LOGO.wide / 1080], 1, after, 1, between(0.2, 0.85, passed(time, 1.9, 2.9)));
    if (comes < 1) {
      const before = layer('before');
      paint('picture', {film: await film(shot.title.film, shot.title.starts + number), part: WHOLE, light: 1, seen: 1}, WHOLE, before);
      over(FOOT(), WHOLE, 1, before);
      paint('light', {before, after, wakes: wakes(ours, shot.lamps), front: between(-0.1, 1.14, comes), time, glow: 0, warm: WARM, shape: [1, height / width], part: [left, top, wide, wide], lamp: [(shot.lamps[0][0] - left) / wide, (shot.lamps[0][1] - top) / wide]}, WHOLE, onto);
    }
    paintSystems(shot.systems, () => 1, onto);
    const [now, does] = shot.offers, button = plate(does), says = words({text: now, size: 25, long: 150}), where = small(shot.address, 30, '#fff3d6'), whose = small(shot.whose, 18, '#b4bfcc', 400), reads = square(shot.address);
    write(says, centred(says, 702), soft(passed(time, 0.5, 1)), onto);
    write(button, centred(button, 763), soft(passed(time, 0.5, 1)), onto, 1, between(0.2, 0.85, passed(time, 2.3, 3.1)));
    write(where, centred(where, 1010), soft(passed(time, 0.9, 1.4)), onto);
    const seen = soft(passed(time, 1.1, 1.6));
    over(reads, [(1824 + 14) / 1920 - reads.wide / width, (1026 + 14) / 1080 - reads.high / height, reads.wide / width, reads.high / height], seen, onto);
    over(whose, [(96 - 20) / 1920, (1026 + 6) / 1080 - whose.high / height, whose.wide / width, whose.high / height], seen, onto);
  },
};
const FOOT = () => shade('foot', [[0, 0], [0.5, 0], [0.66, 0.42], [0.8, 0.8], [1, 0.93]]), TOP = () => shade('head', [[0, 0.62], [0.2, 0.42], [0.38, 0], [1, 0]]), BELOW = () => shade('below', [[0, 0], [0.68, 0], [0.86, 0.6], [1, 0.72]]);
const heroes = (number, marks) => sheet('hero ' + number, () => { const part = height / 1080, [one, pen] = easel((marks.length * 22 + 20) * part, 30 * part); marks.forEach((colour, i) => diamond(pen, (21 + 22 * i) * part, one.height / 2, 7.5 * part, colour)); return one; });
const WARM = [1, 0.72, 0.4];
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
    const noted = await fetch(`/kept/${shot.along}.json`);
    if (!noted.ok) continue; // not recorded yet. The rest of the cut can be drawn without it
    const track = await noted.json(), room = track.places ? null : await picture(`/kept/${shot.along}.png`);
    shot.track = {...track, room: room && sheet(shot.along, () => room)};
  }
  return {length: Math.round(cut.seconds * RATE)};
};
async function compose(number) {
  const time = number / RATE, shot = cut.shots.find(({from, to}) => time >= from && time < to) ?? cut.shots.at(-1);
  const since = time - shot.from, left = shot.to - time, whole = layer('whole');
  await KINDS[shot.kind](shot, since, whole);
  if (shot.says) { // one line below the middle, never less than a second and a half
    const {from, to} = shot.says, one = words(shot.says), seen = 1 - soft(passed(since, to - 0.3, to));
    over(BELOW(), WHOLE, soft(passed(since, from, from + 0.4)) * seen, whole);
    write(one, centred(one, WORDS * 1080), soft(passed(since, from, from + 0.6)), whole, seen);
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
