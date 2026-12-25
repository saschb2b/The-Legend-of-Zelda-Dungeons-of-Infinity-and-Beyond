'use strict';

// Tells the owner's Umami what is done on this website: which button is taken, what is downloaded and whether the game opens in the
// browser. Never by whom. docs/STATISTICS.md has the list and what each of it is for. Umami could count the links by itself, but then
// each of them would wait for its answer. This file only listens, so every page works the same if Umami is slow, blocked or out of reach.
{
  const umami = document.querySelector('script[data-website-id]');
  const waiting = [];
  let send = (...event) => waiting.push(event);
  umami.addEventListener('load', () => {
    send = (...event) => window.umami?.track(...event);
    send();  // the page has been seen. Umami would only say so once the last picture is there, and many have gone on by then
    for (const event of waiting) send(...event);
  });

  /** For the pages themselves: window.tellUmami?.('play-open', {seconds: 4}). Umami lists every value that it has got, so a time is one
      of a few, rounded up. */
  const TIMES = [1, 2, 3, 5, 10, 20, 30, 60, 120, 300, 600];
  window.tellUmami = (name, {seconds, ...data}) => {
    if (seconds !== undefined) data.seconds = TIMES.find(time => time >= seconds) || 600;
    send(name, data);
  };

  const place = link => link.closest('nav') ? 'nav' : link.closest('footer') ? 'footer' : link.closest('.hero') ? 'hero'
    : link.closest('section[id]')?.id;
  // The device that the visitor has chosen beside this link
  const chosen = link => link.closest('section')?.querySelector('select#platform, [name=platform]:checked')?.value;
  const OUTSIDE = [[/\/releases/, 'releases'], [/\/issues/, 'issues'], [/CHANGELOG/, 'changelog'], [/PLATFORMS|#install/, 'guide'],
    [/^https:\/\/github\.com/, 'github']];

  /** The event for a link by where it leads, or nothing if nobody needs to know. */
  function meaning(link) {
    const {hash, href, hostname, pathname, search} = link;
    const file = pathname.split('/').pop();
    if (/\.(zip|apk)$/.test(file) && chosen(link)) {
      return ['download', {file, version: pathname.match(/\/releases\/download\/v([^/]+)/)?.[1] || umami.dataset.tag}];
    }
    if (pathname.endsWith('/play/')) return [search.includes('download') ? 'go-download' : 'go-play'];
    if (/\.(png|webp)$/.test(file)) return ['screenshot', {file}];
    if (hostname && hostname !== location.hostname) return ['outbound', {to: OUTSIDE.find(([part]) => part.test(href))?.[1] || hostname}];
    if (hash && pathname === location.pathname) return ['navigate', {to: hash.slice(1)}];
    return [];
  }

  function clicked(event) {
    const link = event.button < 2 && event.target.closest('a[href]');
    if (!link) return;
    const [name, data] = meaning(link);
    if (name) send(name, {from: place(link), platform: chosen(link), ...data});
  }
  document.addEventListener('click', clicked);
  document.addEventListener('auxclick', clicked);  // the middle button, which opens another tab
}
