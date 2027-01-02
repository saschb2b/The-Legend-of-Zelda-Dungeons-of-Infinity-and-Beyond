'use strict';

/* The pictures of the world. Each first stands there as the original game draws that very moment. When it comes into view, light spreads from its lamps, and
   where that falls the picture is ours. It goes back as long as somebody holds a picture, and once when the mouse rests on it. */
{
  const DEGREE = Math.PI / 180;
  const within = (value, low, high) => Math.min(high, Math.max(low, value)), between = (a, b, part) => a + (b - a) * part;
  const soft = part => part * part * (3 - 2 * part);
  const loaded = image => image.complete && image.naturalWidth ? Promise.resolve() : new Promise((done, failed) => {
    image.addEventListener('load', done, {once: true});
    image.addEventListener('error', failed, {once: true});
  });
  // A drawing is unpacked beside the page, which would halt for an image.
  const unpacked = src => fetch(src).then(file => file.blob()).then(file => createImageBitmap(file)).catch(async () => {
    const image = Object.assign(new Image(), {src});
    await loaded(image);
    return image;
  });
  // Whoever wants no movement sees the finished pictures, and still sees the old ones while holding them.
  const quiet = matchMedia('(prefers-reduced-motion: reduce)').matches;

  /* The old drawing has to lie exactly on the floor of our picture, or something would jump where the light comes. So it leans back as our camera does. */

  // Which place of the old drawing a camera of the game shows at each place of its picture (engine/view/camera.cpp, place_at), as a matrix by columns
  function floor({cos, sin, away, shift, across, down, turn = 0, x = 128, y = 112, height}) {
    const far = away - height * cos, up = shift + height * sin, side = (far * cos - up * sin) / across, turned = [Math.cos(turn), Math.sin(turn)];
    // For the whole way to the right, for that down, and for the corner at the top left
    return [[0, 0, 2 * side], [2 * sin / down, 2 * far / down, 0], [cos - sin / down, up - far / down, -side]].flatMap(([part, row, right]) =>
      [x * part + right * turned[0] - row * turned[1], y * part + row * turned[0] + right * turned[1], part]);
  }
  // The camera of the game, so much of its lean. `rim`: whether the view begins at the upper edge of a wall. The old picture is in the middle of ours.
  function tilted(lean, shape, [rim, height]) {
    const angle = lean * 34 * DEGREE, sin = Math.sin(angle), cos = Math.cos(angle), over = 34 * rim * lean, away = 460;
    const top = -112 * cos - over * sin, bottom = 112 * cos, far = away + 112 * sin - over * cos, near = away - 112 * sin, down = (far + near) / (bottom - top);
    return floor({cos, sin, away, shift: top + far / down, across: (far + (near - far) * 0.3) / 128 * Math.min(1, 4 / 3 / shape),
      down: down * Math.min(1, shape * 3 / 4), height: height * lean});
  }
  // The camera behind the hero comes down from there while it turns.
  function behind(lean, shape, [x, y, away, looks, turn, view]) {
    const part = soft(lean), height = -16;
    const first = 2 * Math.atan(112 / 460 / Math.min(1, shape * 3 / 4)), last = 2 * Math.atan(Math.tan(view / 2 * DEGREE) / Math.min(shape, 1));
    const down = 1 / Math.tan(first * (last / first) ** part / 2), angle = (90 - between(90, looks, part)) * DEGREE, sin = Math.sin(angle), cos = Math.cos(angle);
    const z = between(height, 14, part);
    return floor({cos, sin, away: 460 * (away / 460) ** part + z * cos, shift: -z * sin, across: down * between(7 / 6, 1, part) / shape, down,
      turn: turn * part * DEGREE, x: between(128, x, part), y: between(112, y, part), height});
  }

  // Where a figure of the drawing is in the picture: upright on its feet, while the drawing below it leans back and turns. So many dots from the left, from the
  // top, wide and high.
  function standing([a, b, c, d, e, f, g, h, i], shape, [left, top, wide, high], part, turn) {
    const at = (x, y) => [(e * i - f * h) * x + (f * g - d * i) * y + d * h - e * g, (c * h - b * i) * x + (a * i - c * g) * y + b * g - a * h]
      .map(value => value / ((b * f - c * e) * x + (c * d - a * f) * y + a * e - b * d));  // the way back from the drawing to the picture
    const x = left + wide / 2, y = top + high, right = wide / 2 * Math.cos(turn), down = wide / 2 * Math.sin(turn), [across, ground] = at(x, y);
    const width = at(x + right, y + down)[0] - at(x - right, y - down)[0], height = width * shape * high / wide / between(7 / 6, 1, part);
    return [across - width / 2, ground - height, width, height];
  }

  const PLACES = `#version 300 es
in vec2 corner;
out vec2 at;
void main() {
  at = vec2(corner.x, 1.0 - corner.y);
  gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}`;
  // What the light has not reached yet: the old drawing, over our picture
  const LIGHT = `#version 300 es
precision highp float;
uniform sampler2D old, under, wakes;  // the drawing without him, and when the light comes to each place, from 0 to 1
uniform mat3 lies;
uniform vec4 stands, stood;    // his place in the drawing, and that in the picture
uniform float front, time;     // how far it has come
uniform float lift;            // so much brighter is a drawing that would hardly be seen on a dark page
uniform vec3 warm;
uniform vec2 shape, size;      // of the picture, and of the drawing in pixels
in vec2 at;
out vec4 colour;
const vec3 DARK = vec3(0.016, 0.043, 0.063);
float chance(vec2 p) {
  p = fract(p * vec2(123.34, 456.21));
  p += dot(p, p + 45.32);
  return fract(p.x * p.y);
}
float cloud(vec2 p) {
  vec2 cell = floor(p), part = fract(p);
  part *= part * (3.0 - 2.0 * part);
  return mix(mix(chance(cell), chance(cell + vec2(1, 0)), part.x), mix(chance(cell + vec2(0, 1)), chance(cell + vec2(1, 1)), part.x), part.y) - 0.5;
}
void main() {
  // Its edge licks upwards as fire does.
  vec2 p = at * shape;
  float when = texture(wakes, at).r + cloud(p * 5.0 + vec2(0.0, time * 1.5)) * 0.09 + cloud(p * 16.0 + vec2(time * 0.7, time * 2.6)) * 0.035;
  vec3 place = lies * vec3(at, 1.0);
  // The original shows 256 x 224 pixels at once. Those are the middle of the drawing.
  vec2 beside = (size - vec2(256.0, 224.0)) * 0.5, dots = place.xy / max(place.z, 1e-4) + beside, one = max(fwidth(dots), 1e-4);
  // Each pixel of the drawing stays sharp and has a smooth edge.
  vec2 seam = floor(dots + 0.5), inside = clamp(dots / one + 0.5, 0.0, 1.0) * clamp((size - dots) / one + 0.5, 0.0, 1.0);
  vec3 drawn = texture(under, (seam + clamp((dots - seam) / one, -0.5, 0.5)) / size).rgb;
  drawn *= mix(1.0, lift, smoothstep(0.0, 0.06, max(drawn.r, drawn.g)));  // but not the empty ground beside a room
  drawn = mix(DARK, drawn, place.z > 0.0 ? inside.x * inside.y : 0.0);
  vec2 of = (at - stood.xy) / max(stood.zw, 1e-4);
  if (stood.z > 0.0 && all(lessThan(abs(of - 0.5), vec2(0.5)))) {
    ivec2 one = ivec2(beside + stands.xy + of * stands.zw);
    vec3 his = texelFetch(old, one, 0).rgb;
    if (distance(his, texelFetch(under, one, 0).rgb) > 0.02) drawn = his * lift;
  }
  float dark = smoothstep(front - 0.09, front + 0.09, when), warmed = 1.0 - smoothstep(front + 0.02, front + 0.4, when);
  float edge = exp(-pow((when - front) / 0.07, 2.0)) * smoothstep(-0.12, 0.05, front) * (1.0 - smoothstep(0.8, 1.08, front));
  drawn *= mix(vec3(1.0), 0.95 + 0.3 * warm, warmed);
  colour = vec4(drawn * dark + warm * edge * 0.13, dark);
}`;

  /** One canvas in which all of them are drawn, or null where the browser cannot do it. */
  function makeLight() {
    const canvas = document.createElement('canvas'), gl = canvas.getContext('webgl2', {antialias: false, depth: false});
    if (!gl) return null;
    const program = gl.createProgram();
    for (const [kind, text] of [[gl.VERTEX_SHADER, PLACES], [gl.FRAGMENT_SHADER, LIGHT]]) {
      const shader = gl.createShader(kind);
      gl.shaderSource(shader, text);
      gl.compileShader(shader);
      gl.attachShader(program, shader);
    }
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS)) return null;
    gl.useProgram(program);
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([0, 0, 1, 0, 0, 1, 1, 1]), gl.STATIC_DRAW);
    const corner = gl.getAttribLocation(program, 'corner');
    gl.enableVertexAttribArray(corner);
    gl.vertexAttribPointer(corner, 2, gl.FLOAT, false, 0, 0);
    const at = Object.fromEntries(['wakes', 'under', 'lies', 'stands', 'stood', 'front', 'time', 'lift', 'warm', 'shape', 'size'].map(name => [name, gl.getUniformLocation(program, name)]));
    gl.uniform1i(at.wakes, 1);
    gl.uniform1i(at.under, 2);
    const texture = (...picture) => {
      const made = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, made);
      gl.texImage2D(gl.TEXTURE_2D, 0, ...picture);
      for (const name of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_2D, name, gl.LINEAR);
      for (const name of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, name, gl.CLAMP_TO_EDGE);
      return made;
    };
    return {
      get lost() { return gl.isContextLost(); },
      drawing: image => texture(gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, image),
      times: ({wide, high, when}) => texture(gl.R16F, wide, high, 0, gl.RED, gl.FLOAT, when),
      drop: textures => textures.forEach(one => gl.deleteTexture(one)),
      draw(pen, textures, {size, lies, stands, stood, front, time, lift, warm}) {
        const {width, height} = pen.canvas, most = Math.max(width, height);
        if (canvas.width < width) canvas.width = width;
        if (canvas.height < height) canvas.height = height;
        gl.viewport(0, 0, width, height);
        textures.forEach((one, i) => {
          gl.activeTexture(gl.TEXTURE0 + i);
          gl.bindTexture(gl.TEXTURE_2D, one);
        });
        gl.uniformMatrix3fv(at.lies, false, lies);
        gl.uniform4fv(at.stands, stands);
        gl.uniform4fv(at.stood, stood);
        gl.uniform1f(at.front, front);
        gl.uniform1f(at.time, time);
        gl.uniform1f(at.lift, lift);
        gl.uniform3fv(at.warm, warm);
        gl.uniform2f(at.shape, width / most, height / most);
        gl.uniform2fv(at.size, size);
        gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
        pen.globalCompositeOperation = 'copy';
        pen.drawImage(canvas, 0, canvas.height - height, width, height, 0, 0, width, height);
      },
    };
  }
  let light;
  const canLight = () => {
    if (light === undefined) light = quiet ? null : makeLight();
    return light && !light.lost;
  };

  // Ready before anybody comes down to them
  addEventListener('load', () => (window.requestIdleCallback ?? setTimeout)(canLight));

  /** When the light comes to each place of a picture: near its lamps first, and to what is bright in it before what is dark. As much of the picture wakes in
   * one moment as in every other. */
  async function wakesOf(image, lamps) {
    const wide = 128, high = Math.round(wide * image.naturalHeight / image.naturalWidth), size = wide * high, STEPS = 2048, most = 0.75 * Math.hypot(wide, high);
    // Half as large, so a little blurred. Out of the file, which the browser already has: that is done beside the page, while the page would halt for the image.
    const small = await fetch(image.currentSrc || image.src).then(file => file.blob())
      .then(file => createImageBitmap(file, {resizeWidth: wide / 2, resizeHeight: Math.round(high / 2), resizeQuality: 'medium'})).catch(() => image);
    const pen = Object.assign(document.createElement('canvas'), {width: wide, height: high}).getContext('2d', {willReadFrequently: true});
    pen.drawImage(small, 0, 0, wide, high);
    const {data} = pen.getImageData(0, 0, wide, high), late = new Uint16Array(size), counts = new Uint32Array(STEPS + 1), when = new Float32Array(size);
    for (let i = 0; i < size; ++i) {
      const x = i % wide, y = (i - x) / wide, bright = Math.sqrt((0.3 * data[4 * i] + 0.55 * data[4 * i + 1] + 0.15 * data[4 * i + 2]) / 255);
      let far = Infinity;
      for (const lamp of lamps) far = Math.min(far, (x - lamp[0] * wide) ** 2 + (y - lamp[1] * high) ** 2);
      late[i] = within((Math.sqrt(far) / most - 0.42 * bright + 0.42) / 1.8, 0, 1) * (STEPS - 1);
      ++counts[late[i] + 1];
    }
    for (let step = 1; step <= STEPS; ++step) counts[step] += counts[step - 1];
    for (let i = 0; i < size; ++i) when[i] = counts[late[i]] / size;
    return {wide, high, when};
  }

  const UNKNOWN = {wide: 1, high: 1, when: new Float32Array([0.5])};  // as long as our picture is not there

  const lit = new Set();
  function go(now) {
    for (const scene of lit) if (!scene.step(now)) lit.delete(scene);
    if (lit.size) requestAnimationFrame(go);
  }

  /** A picture in its box, with the old drawing over it as long as that is seen */
  class Scene {
    constructor(box, image, link, upright) {
      // So much of the light is there, and so fast it comes
      Object.assign(this, {box, image, link, upright, part: 0, speed: 0, clock: 60 * Math.random(), awake: false});
      this.name = link.className.split(' ')[0];
      this.canvas = Object.assign(document.createElement('canvas'), {width: 0, height: 0});
      this.canvas.setAttribute('aria-hidden', 'true');
      this.pen = this.canvas.getContext('2d');
      box.append(this.canvas);
      box.classList.remove('awake');
    }
    get lamps() {
      const {light, lightPhone} = this.link.dataset;
      return (this.upright && lightPhone || light.replace(/\w+ /, '')).split(' ').map(lamp => lamp.split(',').map(value => value / 100));
    }
    get shape() {
      const {naturalWidth, naturalHeight, width, height} = this.image;
      return naturalWidth ? naturalWidth / naturalHeight : width / height;  // its place has the same one
    }

    async load() {
      const {name, link} = this;
      this.drawings ??= Promise.all([unpacked(asset(`media/world/${name}-old.webp`)), link.dataset.stands && unpacked(asset(`media/world/${name}-under.webp`))]);
      [this.old, this.under] = await this.drawings;
      if (!this.awake) this.rest();
    }

    /** The old drawing, as it was */
    rest() {
      if (!this.old) return;
      this.fit();
      if (canLight()) return this.draw();
      const {width, height} = this.canvas, view = Math.min(width, height * 4 / 3), wide = view * this.old.width / 256, high = view * 3 / 4 * this.old.height / 224;
      this.pen.fillStyle = '#040b10';
      this.pen.fillRect(0, 0, width, height);
      this.pen.imageSmoothingEnabled = false;
      this.pen.drawImage(this.old, (width - wide) / 2, (height - high) / 2, wide, high);
    }
    fit() {
      const {offsetWidth: wide, offsetHeight: high} = this.box, {shape} = this, width = Math.max(wide, high * shape);
      const sharp = Math.min(devicePixelRatio, Math.sqrt(2.4e6 * shape) / width), size = [width, width / shape].map(side => Math.max(1, Math.round(side * sharp)));
      if (this.canvas.width !== size[0] || this.canvas.height !== size[1]) [this.canvas.width, this.canvas.height] = size;
    }

    draw() {
      const {part, clock, link, shape, old, under} = this, [kind, ...numbers] = link.dataset.lies.split(' '), values = numbers.map(Number);
      if (!this.textures) {
        const drawing = light.drawing(old);
        this.textures = [drawing, light.times(this.wakes ?? UNKNOWN), under ? light.drawing(under) : drawing];
      }
      const flickers = 0.05 * Math.sin(clock * 13) * Math.sin(clock * 7.3) * (1 - part) * Math.min(1, part * 4), lean = soft(within(part / 0.55, 0, 1));
      const lies = kind === 'behind' ? behind(lean, shape, values) : tilted(lean, shape, [Number(kind), ...values]);
      const stands = link.dataset.stands?.split(' ').map(Number) ?? [0, 0, 0, 0];
      light.draw(this.pen, this.textures, {
        time: clock, lift: Number(link.dataset.lifts ?? 1), warm: [0, 2, 4].map(at => parseInt(link.dataset.light.slice(at, at + 2), 16) / 255), front: between(-0.42, 1.12, between(part, soft(part), 0.6)) + flickers,
        size: [old.width, old.height], lies, stands, stood: stands[2] ? standing(lies, shape, stands, soft(lean), values[4] * soft(lean) * DEGREE) : stands,
      });
    }

    /** Light the lamps. Without a way to draw that, the picture is simply there. */
    async wake() {
      if (this.awake) return;
      this.awake = true;
      await Promise.all([this.load(), loaded(this.image)]).catch(() => {});
      await this.image.decode().catch(() => {});
      await this.look();
      if (this.ended) return;
      this.box.classList.add('awake');
      if (!canLight() || !this.old) return this.finish();
      if (this.textures) light.drop(this.textures.splice(1, 1, light.times(this.wakes ?? UNKNOWN)));
      this.fit();
      this.draw();
      this.start();
    }
    async look() {
      if (canLight() && this.image.naturalWidth) this.wakes ??= await wakesOf(this.image, this.lamps);
    }
    start() {
      this.now = performance.now();
      if (!lit.size) requestAnimationFrame(go);
      lit.add(this);
    }
    step(now) {
      if (!canLight()) return this.finish();
      const passed = within((now - this.now) / 1000, 0, 0.05), speed = this.held ? -1 / 1.15 : this.link.dataset.lies.startsWith('behind') ? 1 / 3.4 : 1 / 2.7;
      this.now = now;
      this.clock += passed;
      this.speed = between(speed, this.speed, Math.exp(-passed / 0.1));
      this.part = within(this.part + this.speed * passed, 0, 1);
      if (this.part === 1 && !this.held) return this.finish();
      this.draw();
      return this.part > 0 || !this.held;
    }
    finish() {
      Object.assign(this, {awake: true, part: 1, speed: 0});
      this.box.classList.add('awake');
      this.forget();
      this.canvas.width = this.canvas.height = 0;
      return false;
    }
    forget() {
      if (this.textures && canLight()) light.drop(this.textures);
      this.textures = null;
    }

    /** The light goes back to its lamps, or comes again. */
    async hold(on) {
      if (!this.awake || this.held === on) return;
      this.held = on;
      await this.load().catch(() => {});
      await this.look();
      if (this.held !== on || this.ended || !this.old) return;
      if (!canLight()) return on ? this.rest() : this.finish();
      this.fit();
      this.start();
    }
    end() {
      this.ended = true;
      lit.delete(this);
      this.forget();
      this.canvas.remove();
    }
  }

  /** Holds what `scene` gives while a finger, the mouse button or the space bar stays down on the box, and if it `rests` also once for a mouse that lies still */
  let last = {};  // where the mouse was, as the page also moves below one that lies still
  function holds(box, scene, rests) {
    let from = null, held = false, rested = !rests || quiet, until = 0, timers = [];
    const hold = on => {
      timers.forEach(clearTimeout);
      timers = [];
      if (held !== on) scene()?.hold(on);
      held = on;
    };
    const later = (seconds, action) => timers.push(setTimeout(action, seconds * 1000));
    box.addEventListener('pointerdown', event => {
      if (event.button || !event.isPrimary) return;
      from = event;
      hold(false);
      later(0.24, () => hold(true));
    });
    box.addEventListener('pointermove', event => {
      if (from) {
        if (!held && Math.hypot(event.clientX - from.clientX, event.clientY - from.clientY) > 9) hold(false);
        return;
      }
      if (event.pointerType !== 'mouse' || last.clientX === event.clientX && last.clientY === event.clientY) return;
      last = event;
      hold(false);
      if (!rested) later(1.3, () => {
        if (scene().part < 1) return;
        rested = true;
        hold(true);
        later(3.2, () => hold(false));
      });
    });
    const release = event => {
      if (held && from && event.timeStamp - from.timeStamp > 450) until = event.timeStamp + 400;  // that was no click
      from = null;
      hold(false);
    };
    for (const kind of ['pointerup', 'pointercancel']) box.addEventListener(kind, release);
    box.addEventListener('pointerleave', event => {
      release(event);
      rested = !rests || quiet;
    });
    box.addEventListener('click', event => {
      if (event.timeStamp > until) return;
      event.preventDefault();
      event.stopImmediatePropagation();
    }, true);
    box.addEventListener('contextmenu', event => { if (from?.pointerType === 'touch') event.preventDefault(); });
    box.addEventListener('dragstart', event => event.preventDefault());
    box.addEventListener('keydown', event => {
      if (event.key !== ' ' || event.target.matches('button')) return;
      event.preventDefault();
      if (!event.repeat) hold(true);
    });
    box.addEventListener('keyup', event => { if (event.key === ' ') hold(false); });
    box.addEventListener('focusout', () => hold(false));
  }

  const links = $$('#world a'), narrow = matchMedia('(max-width:700px)'), full = $('dialog'), stage = $('.large', full);
  const scenes = links.map(link => {
    const box = document.createElement('span'), image = $('img', link);
    box.append(...link.childNodes);
    link.append(box);
    return new Scene(box, image, link, narrow.matches);
  });

  // They wake one after the other, in the order of the page.
  const sleepers = new Set();
  let waits = 0;
  function wakeNext() {
    const next = scenes.find(scene => sleepers.has(scene));
    waits = 0;
    if (!next) return;
    sleepers.delete(next);
    next.wake().then(direct);
    waits = setTimeout(wakeNext, 420);
  }

  // Some of them move, one at a time: that nearest to the middle of the window. On a phone only those as wide as the page do.
  const newer = document.createElement('video').canPlayType('video/mp4; codecs="av01.0.08M.10"');
  const moves = ({link, upright}) => !calm && 'moves' in link.dataset && (!upright || 'lightPhone' in link.dataset);
  function direct() {
    const off = ({box}) => Math.abs(box.getBoundingClientRect().top + box.getBoundingClientRect().bottom - innerHeight);
    const best = !full.open && scenes.filter(scene => scene.seen && scene.awake && moves(scene)).sort((a, b) => off(a) - off(b))[0];
    for (const scene of scenes) if (scene !== best) scene.film?.pause();
    if (!best) return;
    if (!best.film) {
      const {name} = best, shape = best.upright ? '-phone' : '', kind = newer ? '-av1' : '';
      best.film = Object.assign(document.createElement('video'), {loop: true, playsInline: true, disablePictureInPicture: true, tabIndex: -1,
        src: asset(`media/world/${name}${shape}${kind}.mp4`)});
      best.film.setAttribute('aria-hidden', 'true');
      best.film.addEventListener('playing', event => event.target.classList.add('on'), {once: true});
      best.canvas.before(best.film);
    }
    play(best.film);
  }

  for (const scene of scenes) {
    const {link} = scene;
    link.setAttribute('aria-haspopup', 'dialog');
    scene.box.style.transformOrigin = scene.lamps[0].map(value => value * 100 + '%').join(' ');
    if (quiet) scene.finish();
    new ResizeObserver(() => { if (!scene.awake || scene.held) scene.rest(); }).observe(scene.box);
    holds(link, () => scene, true);
  }

  // The film at the top comes first. None of them is asked for before it runs, and none wakes before somebody scrolls.
  const film = $('.film video'), first = (what, on) => new Promise(done => on.addEventListener(what, done, {once: true, passive: true}));
  const runs = calm || film.currentTime > 0 ? Promise.resolve() : Promise.race([first('playing', film), new Promise(done => setTimeout(done, 5000))]);
  const scrolls = scrollY > 0 ? Promise.resolve() : first('scroll', window);
  const fetches = ahead => scenes.forEach(scene => watch(scene.link, near => {
    if (!near) return;
    scene.link.classList.add('near');
    if (scene.awake) return;
    if (canLight()) scene.load().catch(() => scene.finish()); else scene.finish();
  }, ahead));
  runs.then(() => fetches('40% 0px'));
  scrolls.then(() => {
    fetches('150% 0px');
    scenes.forEach(wakes);
  });
  function wakes(scene) {
    const {link} = scene;
    watch(link, (seen, {intersectionRect, boundingClientRect}) => {
      scene.seen = seen;
      link.classList.toggle('seen', seen);
      if (!seen) sleepers.delete(scene);
      else if (!scene.awake && intersectionRect.height > 0.42 * Math.min(boundingClientRect.height, innerHeight)) {
        sleepers.add(scene);
        waits ||= setTimeout(wakeNext, 120);
      }
      direct();
    }, '0px', [0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1]);
  }
  narrow.addEventListener('change', () => {
    for (const scene of scenes) {
      scene.upright = narrow.matches;
      scene.wakes = null;
      scene.film?.remove();
      scene.film = null;
    }
    direct();
  });

  // One of them, as large as the window
  let shown = 0, scene = null;
  const moved = {duration: quiet ? 0 : 420, easing: 'cubic-bezier(.2,.7,.2,1)'};
  const placeOf = link => {
    const place = link.getBoundingClientRect(), own = stage.getBoundingClientRect();
    return {transform: `translate(${place.left + place.width / 2 - own.left - own.width / 2}px, ${place.top + place.height / 2 - own.top - own.height / 2}px) scale(${place.width / own.width})`};
  };
  function show(at, grows) {
    shown = (at + links.length) % links.length;
    const link = links[shown], own = scenes[shown], small = own.image, other = $('source', link), upright = Boolean(other) && innerHeight > innerWidth;
    const address = upright ? other.srcset : link.href, sharp = Object.assign(new Image(), {src: address, alt: small.alt});
    // What the page already has, until the large one is there
    const first = Object.assign(new Image(), {src: upright === (Boolean(other) && narrow.matches) && small.currentSrc || address, alt: small.alt});
    [first.width, first.height] = ['width', 'height'].map(side => (upright ? other : small).getAttribute(side));
    scene?.end();
    stage.replaceChildren(first);
    stage.style.setProperty('--shape', first.getAttribute('width') / first.getAttribute('height'));
    if (!full.open) full.showModal();
    const now = scene = new Scene(stage, first, link, upright);
    sharp.decode().then(() => {
      if (now.ended) return;
      first.replaceWith(sharp);
      now.image = sharp;
    }).catch(() => {});
    if (own.awake) now.finish();
    else {
      own.finish();
      now.load().then(() => now.wake()).catch(() => now.finish());
    }
    stage.animate(grows ? [placeOf(link), {transform: 'none'}] : [{opacity: 0}, {opacity: 1}], moved);
    direct();
  }
  async function close() {
    if (full.classList.contains('leaves')) return;
    const link = links[shown], {top, bottom} = link.getBoundingClientRect();
    if (bottom < 80 || top > innerHeight - 80) link.scrollIntoView({block: 'center', behavior: 'instant'});
    full.classList.add('leaves');
    await stage.animate([{}, placeOf(link)], moved).finished;
    full.close();
    link.focus({preventScroll: true});
  }
  links.forEach((link, at) => link.addEventListener('click', event => {
    if (event.ctrlKey || event.metaKey || event.shiftKey) return;
    event.preventDefault();
    show(at, true);
  }));
  holds(full, () => scene);
  $('.prev', full).onclick = () => show(shown - 1);
  $('.next', full).onclick = () => show(shown + 1);
  full.addEventListener('click', event => { if (!event.target.matches('.prev,.next')) close(); });
  full.addEventListener('cancel', event => {
    event.preventDefault();
    close();
  });
  full.addEventListener('close', () => {
    full.classList.remove('leaves');
    scene?.end();
    scene = null;
    direct();
  });
  full.addEventListener('wheel', event => { if (!event.ctrlKey) event.preventDefault(); }, {passive: false});
  full.addEventListener('keydown', event => {
    if (event.key === 'ArrowLeft') show(shown - 1);
    if (event.key === 'ArrowRight') show(shown + 1);
    if (/Arrow|Page|Home|End/.test(event.key)) event.preventDefault();
  });
  // Its buttons are there while somebody looks for them.
  let stirred = 0;
  for (const kind of ['pointermove', 'pointerdown', 'focusin']) full.addEventListener(kind, () => {
    full.classList.add('stirs');
    clearTimeout(stirred);
    stirred = setTimeout(() => full.classList.remove('stirs'), 2400);
  });
  // A finger to the side shows the next one, and one down closes.
  let finger = null;
  full.addEventListener('pointerdown', event => { finger = event.pointerType === 'touch' && event.isPrimary && !(visualViewport?.scale > 1.01) ? event : null; });
  full.addEventListener('pointermove', event => {
    if (finger?.pointerId !== event.pointerId) return;
    if (scene?.held) finger = null;
    stage.style.translate = finger ? `${event.clientX - finger.clientX}px ${Math.max(0, event.clientY - finger.clientY)}px` : '';
  });
  for (const kind of ['pointerup', 'pointercancel']) full.addEventListener(kind, event => {
    const across = finger ? event.clientX - finger.clientX : 0, down = finger ? event.clientY - finger.clientY : 0;
    finger = null;
    stage.style.translate = '';
    if (kind === 'pointercancel') return;
    if (Math.abs(across) > 50 && Math.abs(across) > Math.abs(down)) show(shown - Math.sign(across));
    else if (down > 90) close();
  });
}
