'use strict';

const $ = (selector, from = document) => from.querySelector(selector);
const $$ = (selector, from = document) => [...from.querySelectorAll(selector)];
// Films only move for visitors who want movement and have the data for it. The pictures below them say the same.
const calm = matchMedia('(prefers-reduced-motion: reduce)').matches || navigator.connection?.saveData;

// Calls back whenever the element comes into view or leaves it.
function watch(element, change, margin = '0px') {
  new IntersectionObserver(entries => change(entries.at(-1).isIntersecting), {rootMargin: margin}).observe(element);
}
function play(video) {
  video.muted = true;
  video.play().catch(() => {});
}

// The bar at the top takes over once the name and the buttons of the header are gone.
watch($('.name .actions'), seen => document.documentElement.classList.toggle('past', !seen), '-60px 0px 0px');

// The film of the header has four scenes, and each button knows how many seconds its own one takes. It fades into the next one in the last 0.4 of them.
if (!calm) {
  const film = $('.film'), video = $('video', film), panel = $('.scenes');
  const scenes = $$('button:not(.pause)', panel), pause = $('.pause', panel);
  const starts = scenes.map((_, i) => scenes.slice(0, i).reduce((time, button) => time + Number(button.value), 0));
  const upright = matchMedia('(max-aspect-ratio: 1/1)');
  let seen = false, stopped = false;
  const load = () => {
    film.classList.remove('on');
    video.src = upright.matches ? 'media/header-tall.mp4' : 'media/header.mp4';
    if (seen && !stopped) play(video);
  };
  const show = () => {
    const now = Math.max(0, starts.findLastIndex(start => start <= video.currentTime + 0.2)) % scenes.length;
    scenes.forEach((button, i) => i === now ? button.setAttribute('aria-current', 'true') : button.removeAttribute('aria-current'));
    scenes[now].style.setProperty('--part', Math.max(0, Math.min(1, (video.currentTime - starts[now]) / scenes[now].value)));
    if (!video.paused) requestAnimationFrame(show);
  };
  video.addEventListener('playing', () => { film.classList.add('on'); show(); });
  scenes.forEach((button, i) => button.onclick = () => {
    video.currentTime = starts[i];
    stopped = false;
    pause.classList.remove('off');
    play(video);
  });
  pause.onclick = () => {
    stopped = !video.paused;
    pause.classList.toggle('off', stopped);
    pause.setAttribute('aria-label', stopped ? 'Play the film' : 'Pause the film');
    if (stopped) video.pause(); else play(video);
  };
  upright.onchange = load;
  watch(film, value => {
    seen = value;
    if (stopped) return;
    if (seen) play(video); else video.pause();
  });
  panel.hidden = false;
  load();
}

// Two views of the same steps. One film holds both: HD-2D on its left, the flat picture on its right, with twice its pixels.
{
  const box = $('.both'), video = $('video', box), canvas = $('canvas', box), range = $('input', box), pen = canvas.getContext('2d');
  const choices = $$('.choose button');
  let seen = false, scene = choices[0].value;
  const move = value => {
    range.value = value;
    box.style.setProperty('--at', range.value + '%');
  };
  const point = event => {
    const area = box.getBoundingClientRect();
    move(100 * (event.clientX - area.left) / area.width);
  };
  box.onpointerdown = event => {
    if (event.button) return;
    // A finger may still scroll the page up and down. The browser then ends this gesture.
    if (event.pointerType === 'mouse') event.preventDefault();
    box.setPointerCapture(event.pointerId);
    point(event);
  };
  box.onpointermove = event => { if (box.hasPointerCapture(event.pointerId)) point(event); };
  range.oninput = () => move(range.value);

  const draw = () => {
    pen.imageSmoothingEnabled = false;
    pen.drawImage(video, 1120, 0, 512, 448, 0, 0, canvas.width, canvas.height);
    if (!box.classList.contains('on')) {
      canvas.hidden = false;
      box.classList.add('on');
    }
  };
  const next = () => {
    if (video.paused) return;
    draw();
    wait();
  };
  const wait = () => video.requestVideoFrameCallback ? video.requestVideoFrameCallback(next) : requestAnimationFrame(next);
  video.addEventListener('playing', wait);
  const load = () => {
    box.classList.remove('on');
    canvas.hidden = true;
    $('.deep', box).src = `media/${scene}-deep.webp`;
    $('.flat', box).src = `media/${scene}-flat.png`;
    if (calm) return;
    video.src = `media/both-${scene}.mp4`;
    if (seen) play(video);
  };
  choices.forEach(button => button.onclick = () => {
    choices.forEach(other => other.setAttribute('aria-pressed', other === button));
    scene = button.value;
    load();
  });
  if (!calm) watch(box, value => {
    seen = value;
    if (!seen) return video.pause();
    if (!video.src) video.src = `media/both-${scene}.mp4`;
    play(video);
  }, '120px 0px');
}

// The close-ups that move
if (!calm) for (const video of $$('.board video')) {
  Object.assign(video, {muted: true, loop: true, playsInline: true, tabIndex: -1});
  video.setAttribute('aria-hidden', 'true');
  video.addEventListener('playing', () => video.parentElement.classList.add('on'));
  watch(video.parentElement, seen => {
    if (!seen) return video.pause();
    if (!video.src) video.src = video.dataset.src;
    play(video);
  }, '80px 0px');
}

// One open floor at a time, also in browsers that do not know that details can have a name.
const floors = $$('.floors details');
floors.forEach(floor => floor.addEventListener('toggle', () => {
  if (floor.open) floors.forEach(other => { if (other !== floor) other.open = false; });
}));

// Screenshots in full size
{
  const frames = $$('.shots a'), modal = $('dialog'), image = $('img', modal);
  let index = 0;
  const show = i => {
    index = (i + frames.length) % frames.length;
    image.src = frames[index].href;
    image.alt = $('img', frames[index]).alt;
    $('p', modal).textContent = image.alt;
    if (!modal.open) modal.showModal();
  };
  frames.forEach((frame, i) => frame.addEventListener('click', event => {
    if (event.ctrlKey || event.metaKey || event.shiftKey) return;
    event.preventDefault();
    show(i);
  }));
  $('.close', modal).onclick = () => modal.close();
  $('.prev', modal).onclick = () => show(index - 1);
  $('.next', modal).onclick = () => show(index + 1);
  modal.onclick = event => { if (event.target === modal) modal.close(); };
  modal.onkeydown = event => {
    if (event.key === 'ArrowLeft') show(index - 1);
    if (event.key === 'ArrowRight') show(index + 1);
  };
}

// The file for the visitor's own device comes first.
function detectPlatform() {
  const ua = navigator.userAgent;
  const platform = navigator.userAgentData?.platform || navigator.platform;
  if (/nintendo switch/i.test(ua)) return 'switch';
  if (/android/i.test(ua)) return 'android';
  if (/iphone|ipad|ipod/i.test(ua) || (/mac/i.test(platform) && navigator.maxTouchPoints > 1)) return 'ios';
  if (/steamos|steam deck|valve steam/i.test(ua)) return 'deck';
  if (/win/i.test(platform)) return 'windows';
  if (/mac/i.test(platform)) return 'macos';
  if (/linux/i.test(platform) && !/cros/i.test(ua)) return 'linux';
  return 'portmaster';
}
const repo = 'saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond';
const get = $('#get'), guide = $('#guide');
const own = name => 'Dungeons-of-Infinity-and-Beyond-' + name;
const systems = {
  portmaster: {title: $('#package').textContent, details: $('#details').textContent, file: own('PortMaster.zip'), label: get.textContent},
  android: {title: 'Android', details: 'Open the file on your phone and allow your browser or file manager to install it. The game can be held upright or across.',
    file: own('Android.apk'), label: 'Download for Android'},
  windows: {title: 'Windows', details: 'Extract the ZIP and open Dungeons of Infinity and Beyond. Windows does not know it yet: choose “More info”, then “Run anyway”.',
    file: own('Windows.zip'), label: 'Download for Windows'},
  macos: {title: 'macOS', details: 'Extract the ZIP, open the game and press “Done”. Then choose “Open Anyway” in System Settings, Privacy & Security. Your Mac asks for that only once.',
    file: own('macOS.zip'), label: 'Download for macOS'},
  linux: {title: 'Linux', details: 'Extract the ZIP and open Dungeons of Infinity and Beyond. Nothing else has to be installed.', file: own('Linux.zip'), label: 'Download for Linux'},
  deck: {title: 'Steam Deck', details: 'Extract the ZIP in Desktop Mode and add the game to Steam as a non-Steam game. Then it is there in Gaming Mode, too.', file: own('Linux.zip'),
    label: 'Download for Steam Deck'},
  ios: {title: 'iPhone and iPad', details: 'Open the game in Safari, tap “Share”, then “Add to Home Screen”. From its icon it fills the whole screen and plays without a network.', page: 'play/',
    label: 'Open the game'},
  switch: {title: 'Nintendo Switch', details: 'There is no file for the Switch yet. It comes with a later pre-release of 3.0.'},
};
// The version of this page, until GitHub says which one is the newest that has the file
const named = $('script[data-tag]').dataset.tag;
const newest = {};
const address = file => newest[file] || `https://github.com/${repo}/releases/download/v${named}/${file}`;
const pickers = $$('[name=platform]');
function choose() {
  const {title, details, file, page, label} = systems[pickers.find(picker => picker.checked).value];
  $('#package').textContent = title;
  $('#details').textContent = details;
  get.hidden = !file && !page;
  get.textContent = label || '';
  get.href = page || address(file);
  guide.hidden = get.hidden;
}
pickers.find(picker => picker.value === detectPlatform()).checked = true;
pickers.forEach(picker => picker.onchange = choose);
choose();

fetch(`https://api.github.com/repos/${repo}/releases?per_page=20`)
  .then(response => response.ok ? response.json() : [])
  .then(releases => {
    for (const {file} of Object.values(systems)) {
      const having = releases.filter(release => release.assets.some(asset => asset.name === file));
      const release = having.find(({prerelease}) => !prerelease) || having[0];
      if (release) newest[file] = `https://github.com/${repo}/releases/download/${release.tag_name}/${file}`;
    }
    choose();
  }).catch(() => {});
