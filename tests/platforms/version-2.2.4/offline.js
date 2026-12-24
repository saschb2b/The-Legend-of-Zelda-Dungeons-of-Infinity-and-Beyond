'use strict';

// The staged file list and its content hash keep the player and patch together
// across upgrades. The original download and saves live separately in IndexedDB.
const assets = @@ASSETS@@;
const prefix = 'doi-beyond-' + self.registration.scope + '-';
const current = prefix + '@@HASH@@';
self.addEventListener('install', event => {
  event.waitUntil(caches.open(current).then(cache =>
    cache.addAll(assets.map(path => new Request(path, {cache: 'reload'})))));
});
self.addEventListener('activate', event => {
  event.waitUntil(caches.keys().then(keys => Promise.all(
    keys.filter(key => key.startsWith(prefix) && key !== current).map(key => caches.delete(key)))));
});
self.addEventListener('fetch', event => {
  const request = event.request;
  if (request.method !== 'GET' || new URL(request.url).origin !== self.location.origin) return;
  event.respondWith(caches.open(current).then(async cache =>
    await cache.match(request, {ignoreSearch: true}) || fetch(request)));
});
