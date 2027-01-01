'use strict';

// Tells the owner's Umami what is done on this website: which button is taken, what is downloaded and whether the game opens in the
// browser. Never by whom. docs/STATISTICS.md has the list and what each of it is for. Umami has a script for this, too, but the saves of the
// game belong to the address of this website, and a script on any of its pages can read them. So all scripts here are our own. This file only
// listens, so every page works the same if Umami is slow, blocked or out of reach.
{
  const UMAMI = 'https://umami.saschb2b.com/api/send', WEBSITE = 'a6d39055-3396-4ebc-8686-1779db6378f3', HOST = 'saschb2b.github.io';
  const {version} = document.currentScript.dataset;
  const referrer = document.referrer.startsWith(location.origin) ? '' : document.referrer;
  let visit;  // the word that Umami gives back for a visit, and that all further messages carry

  /** An event, or without a name that the page has been seen. */
  async function send(name, data) {
    if (location.hostname !== HOST) return;
    // Whoever tells their browser that nobody shall follow them is not counted. The owner's own browsers have the mark of Umami's script.
    if (navigator.doNotTrack === '1' || navigator.globalPrivacyControl || localStorage.getItem('umami.disabled')) return;
    const payload = {website: WEBSITE, hostname: HOST, url: location.pathname + location.search, referrer, title: document.title, tag: version,
      screen: `${screen.width}x${screen.height}`, language: navigator.language, name, data};
    const headers = {'Content-Type': 'application/json', ...visit && {'x-umami-cache': visit}};
    const answer = await fetch(UMAMI, {method: 'POST', body: JSON.stringify({type: 'event', payload}), headers, credentials: 'omit', keepalive: true});
    visit = (await answer.json()).cache;
  }
  const tell = (...event) => send(...event).catch(() => {});
  tell();

  /** For the pages themselves: window.tellUmami?.('play-open', {seconds: 4}). Umami lists every value that it has got, so a time is one
      of a few, rounded up. */
  const TIMES = [1, 2, 3, 5, 10, 20, 30, 60, 120, 300, 600];
  window.tellUmami = (name, {seconds, ...data}) => {
    if (seconds !== undefined) data.seconds = TIMES.find(time => time >= seconds) || 600;
    tell(name, data);
  };

  const place = link => link.closest('nav') ? 'nav' : link.closest('footer') ? 'footer' : link.closest('.hero') ? 'hero'
    : link.closest('section[id]')?.id;
  // The device that the visitor has chosen beside this link
  const chosen = link => link.closest('section')?.querySelector('[name=platform]:checked')?.value;
  const OUTSIDE = [[/PLATFORMS|WIIU\.md|pre-releases/, 'guide'], [/\/releases/, 'releases'], [/\/issues/, 'issues'], [/CHANGELOG/, 'changelog'],
    [/^https:\/\/github\.com/, 'github']];

  /** The event for a link by where it leads, or nothing if nobody needs to know. */
  function meaning(link) {
    const {hash, href, hostname, pathname, protocol} = link;
    const file = pathname.split('/').pop();
    if (/\.(zip|apk|exe|dmg|AppImage|nro|vpk|cia)$/.test(file) && chosen(link)) {
      return ['download', {file, version: pathname.match(/\/releases\/download\/v([^/]+)/)?.[1] || version}];
    }
    if (pathname.endsWith('/play/')) return ['go-play'];
    if (/\.(png|webp)$/.test(file)) return ['screenshot', {file}];
    if (protocol.endsWith('store:')) return ['outbound', {to: protocol.slice(0, -1)}];  // it opens SideStore or AltStore on an iPhone
    if (hostname && hostname !== location.hostname) return ['outbound', {to: OUTSIDE.find(([part]) => part.test(href))?.[1] || hostname}];
    if (hash && pathname === location.pathname) return ['navigate', {to: hash.slice(1)}];
    return [];
  }

  function clicked(event) {
    const link = event.button < 2 && event.target.closest('a[href]');
    if (!link) return;
    const [name, data] = meaning(link);
    if (name) tell(name, {from: place(link), platform: chosen(link), ...data});
  }
  document.addEventListener('click', clicked);
  document.addEventListener('auxclick', clicked);  // the middle button, which opens another tab
}
