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

// The film of the header has four scenes of four seconds. Each fades into the next in its last 0.4 seconds.
if (!calm) {
  const film = $('.film'), video = $('video', film), panel = $('.scenes');
  const scenes = $$('button:not(.pause)', panel), pause = $('.pause', panel), length = 4;
  const upright = matchMedia('(max-aspect-ratio: 1/1)');
  let seen = false, stopped = false;
  const load = () => {
    film.classList.remove('on');
    video.src = upright.matches ? 'media/header-tall.mp4' : 'media/header.mp4';
    if (seen && !stopped) play(video);
  };
  const show = () => {
    const now = Math.floor((video.currentTime + 0.2) / length) % scenes.length;
    scenes.forEach((button, i) => i === now ? button.setAttribute('aria-current', 'true') : button.removeAttribute('aria-current'));
    scenes[now].style.setProperty('--part', Math.max(0, Math.min(1, video.currentTime / length - now)));
    if (!video.paused) requestAnimationFrame(show);
  };
  video.addEventListener('playing', () => { film.classList.add('on'); show(); });
  scenes.forEach((button, i) => button.onclick = () => {
    video.currentTime = i * length;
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

// The same platform hints as Cyberworld, with an explicit choice for handhelds.
function detectPlatform() {
  const ua = navigator.userAgent;
  const platform = navigator.userAgentData?.platform || navigator.platform;
  if (/nintendo switch/i.test(ua)) return 'switch';
  if (/playstation/i.test(ua)) return 'ps';
  if (/android/i.test(ua)) return 'android';
  if (/iphone|ipad|ipod/i.test(ua) || (/mac/i.test(platform) && navigator.maxTouchPoints > 1)) return 'ios';
  if (/steamos|steam deck|valve steam/i.test(ua)) return 'deck';
  if (/win/i.test(platform)) return 'windows';
  if (/mac/i.test(platform)) return 'macos';
  if (/linux/i.test(platform) && !/cros/i.test(ua)) return 'linux';
  return 'portmaster';
}
const repo = 'saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond';
const github = 'https://github.com/' + repo;
const guide = github + '/blob/main/docs/PLATFORMS.md';
const get = $('#get');
const portmaster = {
  title: $('#package').textContent, details: $('#details').textContent,
  href: get.href, label: get.textContent, guide: github + '#install'
};
const systems = {
  portmaster,
  deck: {title: 'Steam Deck', details: 'Open the game in Desktop Mode. Install it from your browser menu to play offline after the first launch.',
    href: 'play/?play', label: 'Open game', guide: guide + '#steam-deck-and-flatpak'},
  ios: {title: 'iPhone and iPad', details: 'Open in Safari and choose Share → Add to Home Screen. Launch from the icon for fullscreen play. The game downloads on first launch.',
    href: 'play/', label: 'Open game', guide: guide + '#iphone-and-ipad'},
  android: {title: 'Android', details: 'Install the signed APK and open it once online. The game starts automatically and works offline afterward.',
    href: github + '/releases/latest/download/doi-beyond-installer.apk', label: 'Download APK', guide: guide + '#android'},
  switch: {title: 'Nintendo Switch', details: 'Prepare one download with the game and its launcher. Extract it to your SD card and open Dungeons of Infinity and Beyond. Requires homebrew support.',
    href: 'play/?download=switch', label: 'Prepare SD card', guide: guide + '#switch'},
  ps: {title: 'PlayStation · Experimental', details: 'Vita needs YoYo Loader and a compatible ARMv7 runner. PS4 and PS5 require GameMaker console development tools. There are no ready-to-install builds.',
    href: guide + '#playstation-development', label: 'View requirements'},
};
for (const [id, title] of [['windows', 'Windows'], ['macos', 'macOS'], ['linux', 'Linux']]) {
  systems[id] = {title: title + ' launcher',
    details: 'Extract the ZIP and open ' + (id === 'windows' ? 'Beyond.cmd' : id === 'macos' ? 'Beyond.command' : 'Beyond.sh') +
      '. The launcher opens the web app if you do not have a local player. The first launch needs internet access.',
    href: 'Beyond.zip', label: 'Download launcher ZIP', guide: guide + '#desktop'};
}
const pickers = $$('[name=platform]');
function choose() {
  const item = systems[pickers.find(picker => picker.checked).value];
  $('#package').textContent = item.title;
  $('#details').textContent = item.details;
  get.textContent = item.label;
  get.href = item.href;
  const help = $('#guide');
  help.hidden = !item.guide;
  help.href = item.guide || guide;
}
pickers.find(picker => picker.value === detectPlatform()).checked = true;
pickers.forEach(picker => picker.onchange = choose);
choose();

// Without an answer from GitHub, the button leads to the page of the latest release.
fetch('https://api.github.com/repos/' + repo + '/releases/latest')
  .then(response => response.ok ? response.json() : null)
  .then(release => {
    if (!release || !/^v\d+\.\d+\.\d+$/.test(release.tag_name)) return;
    const base = github + '/releases/download/' + release.tag_name + '/';
    const available = name => release.assets.some(a => a.name === name && a.browser_download_url === base + name);
    const patch = 'Dungeons-of-Infinity-and-Beyond-' + release.tag_name + '-Patch-Installer.zip';
    if (available(patch)) portmaster.href = base + patch;
    const desktop = 'Beyond-Desktop-Launcher.zip';
    if (available(desktop)) {
      for (const id of ['windows', 'macos', 'linux']) systems[id].href = base + desktop;
    }
    const apk = 'doi-beyond-installer.apk';
    if (available(apk)) systems.android.href = base + apk;
    choose();
  }).catch(() => {});
