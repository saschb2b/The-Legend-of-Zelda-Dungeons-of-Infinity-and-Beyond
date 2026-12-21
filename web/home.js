'use strict';

const strip = document.querySelector('.shots');
const frames = [...strip.querySelectorAll('a')];
const modal = document.querySelector('dialog');
let index = 0;

function show(i) {
  index = (i + frames.length) % frames.length;
  const image = modal.querySelector('img');
  image.src = frames[index].href;
  image.alt = frames[index].firstElementChild.alt;
  modal.querySelector('span').textContent = image.alt;
  if (!modal.open) modal.showModal();
}
frames.forEach((frame, i) => frame.addEventListener('click', event => {
  if (!modal.showModal || event.ctrlKey || event.metaKey || event.shiftKey) return;
  event.preventDefault();
  show(i);
}));
modal.querySelector('.close').onclick = () => modal.close();
modal.onclick = event => { if (event.target === modal) modal.close(); };
modal.onkeydown = event => {
  if (event.key === 'ArrowLeft') show(index - 1);
  if (event.key === 'ArrowRight') show(index + 1);
};
for (const [direction, sign] of [['prev', -1], ['next', 1]]) {
  modal.querySelector('.' + direction).onclick = () => show(index + sign);
  document.querySelector('.gallery .' + direction).onclick = () => {
    const max = strip.scrollWidth - strip.clientWidth;
    const stride = frames[1].offsetLeft - frames[0].offsetLeft;
    const left = sign === 1 && strip.scrollLeft >= max - 1 ? 0
      : sign === -1 && strip.scrollLeft <= 1 ? max : strip.scrollLeft + sign * stride;
    strip.scrollTo({left, behavior: matchMedia('(prefers-reduced-motion: reduce)').matches ? 'instant' : 'smooth'});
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
const picker = document.querySelector('#platform');
const get = document.querySelector('#get');
const portmaster = {
  title: document.querySelector('#package').textContent,
  details: document.querySelector('#details').textContent,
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
for (const [id, title] of [['windows','Windows'], ['macos','macOS'], ['linux','Linux']]) {
  systems[id] = {title: title + ' launcher',
    details: 'Extract the ZIP and open ' + (id === 'windows' ? 'Beyond.cmd' : id === 'macos' ? 'Beyond.command' : 'Beyond.sh') +
      '. The launcher opens the web app if you do not have a local player. The first launch needs internet access.',
    href: 'Beyond.zip', label: 'Download launcher ZIP', guide: guide + '#desktop'};
}
function choose() {
  const item = systems[picker.value];
  document.querySelector('#package').textContent = item.title;
  document.querySelector('#details').textContent = item.details;
  get.textContent = item.label;
  get.href = item.href;
  const help = document.querySelector('#guide');
  help.hidden = !item.guide;
  help.href = item.guide || guide;
}
picker.disabled = false;
picker.value = detectPlatform();
picker.onchange = choose;
choose();

// Keep the known-good PortMaster link and local tools when GitHub is offline or rate limited.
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
    if (available(apk)) {
      systems.android.href = base + apk;
      if (['v2.2.0', 'v2.2.1'].includes(release.tag_name)) {
        systems.android.details = 'This older installer requires the separate gmRunner app. Use Play in browser for automatic setup.';
      }
    }
    choose();
  }).catch(() => {});
