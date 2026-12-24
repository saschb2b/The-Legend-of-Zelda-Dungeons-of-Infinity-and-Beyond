'use strict';

// Keeps the page and the program, so that the game starts without a network. The build writes the files and a hash of them all in
// here. The page asks for them with that hash, so parts of two versions never meet. The original game and the saves lie in
// databases of their own.
const files = @@FILES@@;
const prefix = 'doi-beyond-' + self.registration.scope + '-';
const current = prefix + '@@HASH@@';

self.addEventListener('install', event => {
  self.skipWaiting();
  event.waitUntil(caches.open(current).then(cache => cache.addAll(files.map(name => new Request(name, {cache: 'reload'})))));
});
self.addEventListener('fetch', event => {
  const {request} = event;
  if (request.method !== 'GET' || new URL(request.url).origin !== self.location.origin) return;
  if (request.mode === 'navigate') event.waitUntil(clearAway());
  event.respondWith(request.mode === 'navigate' ? page(request) : kept(request).then(answer => answer || fetch(request)));
});

// A page that is still open asks for the files of its own version, wherever they are kept. Up to version 2.2.4 they had no hash.
const kept = async request => await (await caches.open(current)).match(request) || await caches.match(request)
  || caches.match(request.url.split('?')[0]);

// So what older versions have kept stays until none of their pages is open.
async function clearAway() {
  const pages = await self.clients.matchAll({includeUncontrolled: true});
  if (pages.some(page => page.url.startsWith(self.registration.scope))) return;
  for (const name of await caches.keys()) if (name.startsWith(prefix) && name !== current) await caches.delete(name);
}

// The page itself comes from the network if there is one, although the browser may keep it for ten minutes. So a new version is there with
// the next visit, and when the program asks its player to reload the page.
async function page(request) {
  try {
    return await Promise.race([fetch(request.url, {cache: 'no-cache'}), new Promise((_, reject) => setTimeout(reject, 4000))]);
  } catch {
    return await (await caches.open(current)).match('./') || fetch(request);
  }
}
