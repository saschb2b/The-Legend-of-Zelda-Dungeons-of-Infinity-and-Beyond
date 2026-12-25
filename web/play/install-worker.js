'use strict';

importScripts('config.js', 'fflate.js', 'patch.js');

self.onmessage = async ({data: {file, platform, remember}}) => {
  const status = text => postMessage({status: text});
  try {
    const [original, patch] = await Promise.all([file || downloadPort(status), downloadPatch()]);
    if (!file) postMessage({loaded: true});
    const files = await prepare(original, platform, status, patch);
    if (platform) {
      status('Building your ZIP…');
      const response = await fetch('Beyond.nro?v=' + beyondConfig.switchHash);
      const player = new Uint8Array(await response.arrayBuffer());
      if (!response.ok || await sha256(player) !== beyondConfig.switchHash) throw Error('Could not verify the Switch player.');
      const archive = exportZip(files, platform, player);
      postMessage({archive}, [archive.buffer]);
    } else {
      const transfer = new Set(Object.values(files).map(bytes => bytes.buffer));
      postMessage({files, original: remember ? original : null}, [...transfer]);
    }
  } catch (error) {
    const message = error instanceof TypeError ? 'Download failed. Check your connection and try again.' : error.message;
    postMessage({error: message});
  }
};
