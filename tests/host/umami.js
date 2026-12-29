// Stands before the scripts of a page and keeps what they send to Umami, so that nothing of it leaves this computer, and the errors that stop them.
'use strict';
const accept = new URLSearchParams(location.search).getAll('accept');
Object.defineProperty(navigator, 'languages', {value: accept.length ? accept : ['en-US']});
window.umami = {told: [], errors: []};
addEventListener('error', ({message}) => umami.errors.push(message));
{
  const outside = window.fetch;
  window.fetch = (address, how) => {
    if (address !== 'https://umami.saschb2b.com/api/send') return outside(address, how);
    umami.told.push({...JSON.parse(how.body).payload, visit: how.headers['x-umami-cache']});
    return Promise.resolve(new Response('{"cache": "this visit"}'));
  };
}
