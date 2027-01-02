'use strict';

const $ = (selector, from = document) => from.querySelector(selector);
const assets = new URL('.', document.currentScript.src);
const asset = path => new URL(path, assets).href;
const $$ = (selector, from = document) => [...from.querySelectorAll(selector)];

// Calls back whenever the element comes into view or leaves it, and at the parts of it that are asked for.
function watch(element, change, margin = '0px', parts = 0) {
  new IntersectionObserver(entries => change(entries.at(-1).isIntersecting, entries.at(-1)), {rootMargin: margin, threshold: parts}).observe(element);
}
function play(video) {
  video.muted = true;
  video.play().catch(() => {});
}

// The bar at the top gets its ground when the name of the header runs under it, and takes over once that and the buttons are gone.
watch($('.name'), (seen, {boundingClientRect: name, rootBounds: free}) => document.documentElement.classList.toggle('over', name.top < free.top),
  '-60px 0px 0px', [0, 0.25, 0.5, 0.75, 1]);
watch($('.name .actions'), seen => document.documentElement.classList.toggle('past', !seen), '-60px 0px 0px');

// The film of the header has four scenes, and each button knows how many seconds its own one takes. It fades into the next one in the last 0.4 of them.
$('.film').append(intro);
const cinema = $('.cinema');
if (!calm) {
  const film = $('.film'), video = intro, panel = $('.scenes');
  const scenes = $$('button:not(.pause)', panel), pause = $('.pause', panel);
  const starts = scenes.map((_, i) => scenes.slice(0, i).reduce((time, button) => time + Number(button.value), 0));
  let seen = false, stopped = false;
  const go = () => { if (seen && !stopped && !cinema.open) play(video); };  // it rests while the trailer plays over it
  cinema.addEventListener('close', go);
  upright.onchange = () => {
    film.classList.remove('on');
    video.src = headerFilm();
    go();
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
    pause.setAttribute('aria-label', stopped ? words.play : words.pause);
    if (stopped) video.pause(); else play(video);
  };
  watch(film, value => {
    seen = value;
    if (seen) go(); else video.pause();
  });
  panel.hidden = false;
}

// The trailer. Its picture plays it in its own place, the link in the header over the page. There is one frame for both, so it never plays twice.
// Before a click YouTube is asked for nothing, and without this script both are links to it.
{
  const link = $('.actions .trailer'), poster = $('.poster');
  const frame = Object.assign(document.createElement('iframe'), {
    title: link.textContent, allow: 'autoplay; encrypted-media; fullscreen; picture-in-picture', allowFullscreen: true,
    referrerPolicy: 'strict-origin-when-cross-origin',  // YouTube wants to know the page that shows it (error 153)
    src: `https://www.youtube-nocookie.com/embed${new URL(link.href).pathname}?autoplay=1&rel=0&playsinline=1`,
  });
  const show = (event, place) => {
    if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;  // it is wanted in another tab
    event.preventDefault();
    poster.inert = place.contains(poster);
    if (!poster.inert) cinema.showModal();
    place.append(frame);
  };
  link.setAttribute('aria-haspopup', 'dialog');
  link.onclick = event => {
    show(event, $('.screen', cinema));
    if (cinema.open) intro.pause();
  };
  poster.onclick = event => {
    show(event, poster.parentElement);
    if (!poster.inert) return;
    frame.focus({preventScroll: true});
    frame.scrollIntoView({block: 'nearest'});
  };
  cinema.onclick = ({target}) => { if (target === cinema || target.matches('.close')) cinema.close(); };
  cinema.addEventListener('wheel', event => { if (!event.ctrlKey) event.preventDefault(); }, {passive: false});
  cinema.addEventListener('close', () => frame.remove());
}

const words = JSON.parse($('#words').textContent);
const languages = $('.languages');
document.addEventListener('keydown', event => {
  if (languages.open && event.key === 'Escape') {
    languages.open = false;
    $('summary', languages).focus();
  }
});
document.addEventListener('click', event => {
  if (!languages.contains(event.target)) languages.open = false;
  const link = event.target.closest('a[hreflang]');
  if (!link) return;
  try {
    localStorage.setItem('beyond.pageLanguage', link.hreflang);
  } catch {
    // Even when the browser refuses storage, the visitor can still ask for English.
    if (link.hreflang === 'en') link.search = '?english';
  }
});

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
    $('.deep', box).src = asset(`media/${scene}-deep.webp`);
    $('.flat', box).src = asset(`media/${scene}-flat.png`);
    if (calm) return;
    video.src = asset(`media/both-${scene}.mp4`);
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
    if (!video.src) video.src = asset(`media/both-${scene}.mp4`);
    play(video);
  }, '120px 0px');
}

// The pictures below the header wait for world.js, which says when each of them is loaded. If it does not come, they are simply there.
$('script[src$="world.js"]').addEventListener('error', () => $$('.mosaic a').forEach(link => link.classList.add('near')));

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

// The file for the visitor's own device comes first.
function detectPlatform() {
  const ua = navigator.userAgent;
  const platform = navigator.userAgentData?.platform || navigator.platform;
  if (/xbox/i.test(ua)) return 'xbox';  // Edge also reports Windows on the console
  if (/nintendo switch/i.test(ua)) return 'switch';
  if (/new nintendo [23]ds/i.test(ua)) return 'n3ds';
  if (/playstation vita/i.test(ua)) return 'vita';
  if (/nintendo wiiu/i.test(ua)) return 'wiiu';
  if (/android/i.test(ua)) return 'android';
  if (/iphone|ipad|ipod/i.test(ua) || (/mac/i.test(platform) && navigator.maxTouchPoints > 1)) return 'ios';
  if (/steamos|steam deck|valve steam/i.test(ua)) return 'deck';
  if (/win/i.test(platform)) return 'windows';
  if (/mac/i.test(platform)) return 'macos';
  if (/linux/i.test(platform) && !/cros/i.test(ua)) return 'linux';
  return 'portmaster';
}
const repo = 'saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond';
const get = $('#get'), guide = $('#guide'), also = $('#also');
const own = name => 'Dungeons-of-Infinity-and-Beyond-' + name;
const source = encodeURIComponent(new URL('./altstore.json', $('link[hreflang=x-default]').href));  // what both stores read, from where it is online
const first = $('#first'), usual = first.textContent;
const systems = {
  portmaster: {title: $('#package').textContent, details: $('#details').textContent, file: own('PortMaster.zip'), label: get.textContent, how: 'handhelds'},
  android: {details: words.android_details,
    file: own('Android.apk'), label: words.android_label, how: 'android'},
  windows: {details: words.windows_details,
    file: own('Windows-Setup.exe'), label: words.windows_label, how: 'windows'},
  macos: {details: words.macos_details,
    file: own('macOS.dmg'), label: words.macos_label, how: 'macos'},
  linux: {details: words.linux_details,
    file: own('Linux.AppImage'), label: words.linux_label, how: 'linux-and-steam-deck'},
  deck: {details: words.deck_details,
    file: own('Linux.AppImage'), label: words.deck_label, how: 'linux-and-steam-deck'},
  ios: {details: words.ios_details,
    page: `sidestore://source?url=${source}`, label: words.ios_label, others: {[words.altstore]: `altstore://source?url=${source}`, [words.safari]: asset('play/')}, how: 'iphone-and-ipad'},
  switch: {details: words.switch_details,
    file: own('Switch.nro'), label: words.switch_label, how: 'nintendo-switch'},
  xbox: {details: words.xbox_details, note: words.xbox_data,
    file: own('Xbox-UWP.zip'), label: words.xbox_label, how: 'xbox-series-x-and-s'},
  n3ds: {details: words.n3ds_details, note: words.n3ds_data,
    file: own('3DS.zip'), label: words.n3ds_label, how: 'new-nintendo-3ds'},
  vita: {details: words.vita_details, note: words.console_data,
    file: own('Vita.vpk'), label: words.vita_label, how: 'playstation-vita'},
  wiiu: {details: words.wiiu_details, note: words.console_data,
    file: own('WiiU.zip'), label: words.wiiu_label, guide: 'WIIU.md'},
};
// The version of this page, until GitHub says which one is the newest that has the file
const named = $('script[data-version]').dataset.version;
const mac = $('script[data-version]').dataset.mac || named;
const installed = document.currentScript.dataset;
const cia = own('3DS.cia');
const newest = {[systems.macos.file]: mac, [systems.n3ds.file]: installed.n3ds, [cia]: installed.cia,
  [systems.vita.file]: installed.vita, [systems.wiiu.file]: installed.wiiu};
const address = file => `https://github.com/${repo}/releases/download/v${newest[file] || named}/${file}`;
const pickers = $$('[name=platform]');

// FBI downloads an installable title directly. A ZIP belongs to the Homebrew Launcher and cannot be scanned.
async function homeMenu(show) {
  const box = $('#fbi'), link = $('#cia'), canvas = $('#fbi canvas');
  box.hidden = !show;
  if (box.hidden) {
    link.removeAttribute('href');
    return;
  }
  const url = address(cia);
  link.href = url;
  if (canvas.dataset.url === url) return;
  canvas.hidden = $('#fbi p').hidden = true;
  try {
    const {code} = await import(asset('code.js'));
    if (link.href !== url) return;
    const rows = code(url), ctx = canvas.getContext('2d');
    canvas.width = canvas.height = (rows.length + 8) * 4;
    ctx.fillStyle = '#fff';
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    ctx.fillStyle = '#000';
    rows.forEach((row, y) => row.forEach((on, x) => { if (on) ctx.fillRect(16 + 4 * x, 16 + 4 * y, 4, 4); }));
    canvas.dataset.url = url;
    canvas.hidden = $('#fbi p').hidden = false;
  } catch { /* The same download remains available as a link. */ }
}
// A late 3DS build can be older than the rest of the downloads.
function readsPortMaster(version) {
  const [major, minor, patch] = version.split('.').map(Number);
  return major > 3 || (major === 3 && (minor > 4 || (minor === 4 && patch > 0)));
}
function choose() {
  for (const picker of pickers) picker.parentElement.hidden = newest[systems[picker.value].file] === '';
  if (pickers.some(picker => picker.checked && picker.parentElement.hidden)) pickers[0].checked = true;
  const selected = pickers.find(picker => picker.checked);
  const {title, details, file, page, label, others, how, note, guide: manual} = systems[selected.value];
  $('#package').textContent = title || selected.parentElement.textContent;
  const launcher = selected.value === 'n3ds';
  $('#details').textContent = launcher && readsPortMaster(newest[file] || named) ? words.n3ds_portmaster : details;
  const pair = launcher && newest[cia] && newest[cia] === newest[file];
  first.textContent = note || usual;
  if (launcher && !pair) first.textContent = words.n3ds_zip;
  else if (pair && newest[file] === '3.3.1') first.textContent = words.n3ds_forest;
  get.hidden = !file && !page;
  get.textContent = label || '';
  get.href = page || address(file);
  guide.hidden = get.hidden;
  guide.href = `https://github.com/${repo}/blob/main/docs/` + (manual || 'PLATFORMS.md#' + how);
  homeMenu(pair);
  also.hidden = !others;
  if (others) {
    const stop = document.documentElement.matches(':lang(ja), :lang(zh)') ? '。' : '.';
    const links = Object.entries(others).flatMap(([text, href], at) => [at ? words.or : words.also, Object.assign(document.createElement('a'), {textContent: text, href})]);
    also.replaceChildren(...links, stop, detectPlatform() === 'ios' ? '' : words.ios_open);
  }
}
pickers.find(picker => picker.value === detectPlatform()).checked = true;
pickers.forEach(picker => picker.onchange = choose);
choose();

fetch(`https://api.github.com/repos/${repo}/releases?per_page=20`)
  .then(response => response.ok ? response.json() : [])
  .then(releases => {
    const published = releases.filter(r => !r.draft && !r.prerelease && /^v\d+\.\d+\.\d+$/.test(r.tag_name));
    for (const file of [cia, ...Object.values(systems).map(system => system.file).filter(Boolean)]) {
      const release = published.find(r => r.assets.some(asset => asset.name === file && asset.state === 'uploaded'));
      if (release) newest[file] = release.tag_name.slice(1);
      // If the listing includes our fallback release, it can also tell us that its installer was withdrawn.
      else if (file === cia && published.some(r => r.tag_name === 'v' + newest[cia])) newest[cia] = '';
    }
    choose();
  }).catch(() => {});
