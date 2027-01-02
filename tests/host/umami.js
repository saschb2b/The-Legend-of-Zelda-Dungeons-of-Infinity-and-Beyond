// Stands before the scripts of a page and keeps what they send to Umami, so that nothing of it leaves this computer, and the errors that stop them.
'use strict';
const accept = new URLSearchParams(location.search).getAll('accept');
Object.defineProperty(navigator, 'languages', {value: accept.length ? accept : ['en-US']});
window.umami = {told: [], errors: []};
addEventListener('error', ({message}) => umami.errors.push(message));
{
  const outside = window.fetch;
  window.fetch = (address, how) => {
    const listing = new URLSearchParams(location.search).get('packages');
    if (typeof address === 'string' && address.includes('/releases?')) {
      if (!listing) return Promise.resolve(new Response('[]'));
      const release = (tag_name, zip, cia) => ({tag_name, assets: ['zip', 'cia'].map((type, i) => ({
        name: 'Dungeons-of-Infinity-and-Beyond-3DS.' + type, state: [zip, cia][i]}))});
      const title = {forest: 'v3.3.1', packed: 'v3.4.0', archive: 'v3.4.1'}[listing];
      if (title) return Promise.resolve(new Response(JSON.stringify([release(title, 'uploaded', 'uploaded')])));
      const rows = [
        {...release('v4.0.2', 'uploaded', 'uploaded'), draft: true},
        {...release('v4.0.1', 'uploaded', 'uploaded'), prerelease: true},
        release('v4.0.0', 'uploaded', listing === 'both' ? 'uploaded' : 'new'),
      ];
      if (listing !== 'withdrawn') rows.push(release('v3.9.9', 'uploaded', 'uploaded'));
      return Promise.resolve(new Response(JSON.stringify(rows)));
    }
    if (address !== 'https://umami.saschb2b.com/api/send') return outside(address, how);
    umami.told.push({...JSON.parse(how.body).payload, visit: how.headers['x-umami-cache']});
    return Promise.resolve(new Response('{"cache": "this visit"}'));
  };
}
