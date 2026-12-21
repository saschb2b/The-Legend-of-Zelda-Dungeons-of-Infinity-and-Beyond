'use strict';

importScripts('config.js', 'fflate.js', 'patch.js');

self.onmessage = async ({data: {file, platform, remember}}) => {
  const status = text => postMessage({status: text});
  try {
    const [original, patch] = await Promise.all([file || downloadPort(status), downloadPatch()]);
    const files = await prepare(original, platform, status, patch);
    if (platform) {
      status('Building your ZIP…');
      const archive = exportZip(files, platform);
      postMessage({archive}, [archive.buffer]);
    } else {
      const transfer = new Set(Object.values(files).map(bytes => bytes.buffer));
      postMessage({files, original: remember ? original : null}, [...transfer]);
    }
  } catch (error) {
    const message = error instanceof TypeError ? 'Download failed. Check your connection or use the original ZIP.' : error.message;
    postMessage({error: message});
  }
};
