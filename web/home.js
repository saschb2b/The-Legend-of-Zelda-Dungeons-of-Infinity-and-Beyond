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
  deck: {title: 'Steam Deck · Local build', details: 'Build the Flatpak from source in Desktop Mode with the Freedesktop SDK. Add the installed game to your Steam library.',
    href: github + '/archive/refs/heads/main.zip', label: 'Download source ZIP', guide: guide + '#steam-deck-and-flatpak'},
  ps: {title: 'PlayStation · Experimental', details: 'Vita needs YoYo Loader and a compatible ARMv7 runner. PS4 and PS5 require GameMaker console development tools. There are no ready-to-install builds.',
    href: guide + '#playstation-development', label: 'View requirements'},
};
for (const [id, title] of [['windows','Windows'], ['macos','macOS'], ['linux','Linux']]) {
  systems[id] = {title: title + ' launcher',
    details: 'Includes the patch and launch scripts. You need Python 3.11+ and gmRunner 0.3.1. The setup guide walks you through building the runner with CMake and SDL2.',
    href: 'Beyond.zip', label: 'Download launcher ZIP', guide: guide + '#desktop'};
}
for (const [id, title, section] of [['android','Android','android'], ['ios','iPhone and iPad','iphone-and-ipad'], ['switch','Nintendo Switch','switch']]) {
  systems[id] = {title: title + ' · gmRunner',
    details: 'Download from PortMaster and build a game folder on this device. Install gmRunner separately. ' +
      (id === 'android' ? 'Requires ARM64 Android.' : 'Hardware testing is still pending.'),
    href: 'play/?download=' + id, label: 'Prepare game ZIP', guide: guide + '#' + section};
}
function choose() {
  const item = systems[picker.value];
  document.querySelector('#package').textContent = item.title;
  document.querySelector('#details').textContent = item.details;
  get.textContent = item.label;
  get.href = item.href;
  document.querySelector('#prepare').hidden = !item.prepare;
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
    if (available(apk)) Object.assign(systems.android, {
      title: 'Android installer', label: 'Download installer APK', href: base + apk,
      prepare: true,
      details: release.tag_name === 'v2.2.0'
        ? 'Choose the PortMaster ZIP in the installer or download automatically in your browser. Play with gmRunner on ARM64 Android.'
        : 'Download the original from PortMaster in the signed installer or your browser. You can also choose a ZIP offline. Play with gmRunner on ARM64 Android.'
    });
    choose();
  }).catch(() => {});
