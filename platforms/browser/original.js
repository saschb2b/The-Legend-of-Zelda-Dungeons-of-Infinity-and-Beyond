'use strict';

// The original game as PortMaster publishes it, in two halves of 50 MiB. The ZIP of its release would be smaller, but other
// websites may not read it. The files lie in there as they are, each with its place, length and SHA-256. The rest is not loaded.
const ORIGINAL = {
  address: 'https://raw.githubusercontent.com/PortsMaster-MV/PortMaster-MV-New/1ad33356c0f94a7949a4ad46eb670d3387e7078c/ports/zeldadoi/zeldadoi/zeldadoi.port.part.',
  half: 52428800,
  size: 104829399,
  // In the second package the offsets count from the start of the uncompressed ZIP.
  second: {
    address: 'https://raw.githubusercontent.com/PortsMaster-MV/PortMaster-MV-New/59452226ced94e6d82e851cdff2b57543357de24/ports/zeldadoi/zeldadoi/gamedata.gz',
    size: 39878369,
    starts: [161, 1203177, 19906196, 19908640, 71480806],
    game: [8779240, '0ec71167c24eda8470a00efe3719b51ae2d1786e64bb1ce15dfb95e1b12a7253']
  },
  files: {
    'audiogroup1.dat': [89, 1202928, 'd19accb5180deb245164ae74c8f112916ea1234f7db26e16106d830fba6208f5'],
    'audiogroup2.dat': [1203069, 9336832, '06a035cd39691fc23a167ecb75b4df96e751a4cd80403a46cc588f9cec12ba72'],
    'data/controller_db/controllerblacklist.csv': [19888952, 2333, 'ad72f174d082b391c01fee86fd4fe03a52f24f105919644174b8671890a5e548'],
    'data/controller_db/controllertypes.csv': [19891360, 11229, '632eb7eea672a5e5d62c62efca5865a20302b9bb84d0a6eab055851f86a9d94b'],
    'game.droid': [71463238, 5048816, 'd1c7f76420650d27d1abd6003657e81841efe5c28d35f012166a3ec4b981c047'],
    'options.ini': [76512102, 1962, 'c5a9d0415484d25ab473f02910092ad02c58fb0343727f2b3d03323e2ad78355']
  }
};
