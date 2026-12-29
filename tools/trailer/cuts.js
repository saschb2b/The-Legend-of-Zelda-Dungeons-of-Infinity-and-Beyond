// The cuts of the trailer: what one sees, second by second. The recordings are those of film.py.
const soft = part => part * part * (3 - 2 * part);

export const CUTS = {
  // Its clock is the one of the music: 9.0 the light, 11.0 all of it is ours, 12.7 the camera sinks behind him, 14.0 lightning, 15.0 the castle
  opening: {
    seconds: 18.5,
    shots: [{
      from: 0, to: 15, kind: 'light', old: 'forest-old', first: 0, along: 'forest-room', ours: 'forest', starts: 530, light: [9, 11], lamps: [[0.498, 0.68]], rim: 0, high: 0, below: 15, lift: 2.3,
      near: {scale: 1.7, at: [0.5, 0.6], from: 0.4, to: 4.3}, // it begins close to him, or nobody would see him on a phone
      spreads: part => 0.55 * part + 0.45 * soft(part),
      melts: {film: 'forest-above', starts: 758, at: 12.7, for: 0.25}, // the game changes its lens in one step when the camera sets off
      name: {comes: 4.5, joins: 11, goes: 12.7, wide: 0.54, top: 0.05},
    }, {from: 15, to: 18.5, kind: 'film', film: 'castle-dais', starts: 20}],
  },
};

// The same with a lightning in the second second that shows our forest for a moment
const {opening} = CUTS;
CUTS['opening-glimpse'] = {...opening, shots: opening.shots.map((shot, i) => i ? shot : {...shot,
  glimpse: {film: 'glimpse', starts: 80, at: 1.5, holds: 0.28, fades: 0.4, light: 1.15, stands: [0.629, 0.49], was: [0.617, 0.549]}})};

// ---- The whole trailer. Every part begins with a second that all sketches of the music share, and what is quick changes on their beats
const HALL = [[0.5, 0.4], [0.28, 0.25], [0.72, 0.25]], POOL = [[0.19, 0.34], [0.81, 0.35], [0.41, 0.15]];
/** Recordings one after the other, each so many seconds long: [name, first picture, more] */
const after = (from, long, ...films) => films.map(([film, starts, more], i) => ({from: from + i * long, to: from + (i + 1) * long, kind: 'film', film, starts, ...more}));
CUTS.trailer = {
  seconds: 85.5,
  shots: [
    CUTS['opening-glimpse'].shots[0],
    // The castle: four long pictures. Two of them begin as they were drawn
    {from: 15, to: 18, kind: 'film', film: 'castle-dais', starts: 20},
    {from: 18, to: 21, kind: 'light', old: 'castle-hall-old', first: 0, ours: 'castle-hall', starts: 0, light: [0.75, 1.9], lamps: HALL},
    {from: 21, to: 24, kind: 'film', film: 'castle-windows', starts: 10, says: {text: 'An old world in a new light.', from: 0.3, to: 2.9}},
    {from: 24, to: 27, kind: 'light', old: 'castle-pool-old', first: 0, ours: 'castle-pool', starts: 0, light: [0.75, 1.7], lamps: POOL},
    // Every run is another one
    ...after(27, 0.75, ['run-door', 12], ['run-chest', 0], ['run-shop', 0], ['run-fight', 0], ['run-rupees', 0], ['run-square', 10], ['run-wheel', 5], ['run-mines', 0]),
    {from: 33, to: 34.5, kind: 'film', film: 'mosaic-4', starts: 0},
    {from: 34.5, to: 36, kind: 'film', film: 'mosaic-9', starts: 90},
    {from: 36, to: 37.5, kind: 'turns', films: ['mosaic-16-old', 'mosaic-16'], at: [0.375], takes: 0.75, starts: 180, lamps: [[0.5, 0.5]]},
    {from: 37.5, to: 39, kind: 'film', film: 'run-tent', starts: 0, part: [0.38, 0.06, 0.5], goes: 0.4},
    // The village: he never stops walking
    {from: 39, to: 42, kind: 'film', film: 'village-morning', starts: 0, comes: 0.5},
    {from: 42, to: 48, kind: 'turns', films: ['village-spring', 'village-summer', 'village-autumn', 'village-winter'], at: [1.5, 3, 4.5], takes: 0.5, starts: 10, lamps: [[0.5, 0.6]],
      says: {text: 'A village that changes with the year.', from: 0.4, to: 5.6}},
    {from: 48, to: 51, kind: 'film', film: 'village-night', starts: 0},
    ...after(51, 1.5, ['village-hearth', 20], ['village-feast', 10]),
    // The arcade
    {from: 54, to: 56.25, kind: 'film', film: 'arcade-hall', starts: 0},
    {from: 56.25, to: 58.5, kind: 'film', film: 'arcade-dance', starts: 0},
    {from: 58.5, to: 60.75, kind: 'film', film: 'arcade-tower', starts: 20},
    {from: 60.75, to: 63, kind: 'film', film: 'arcade-cucco', starts: 20},
    // Further down
    ...after(63, 1.5, ['deep-sand', 0], ['deep-green', 0], ['deep-lake', 0], ['deep-torches', 0], ['deep-fountain', 0]),
    // The castle in the sky
    {from: 70.5, to: 73.5, kind: 'film', film: 'sky-arrival', starts: 0, comes: 0.3},
    {from: 73.5, to: 76.5, kind: 'film', film: 'sky-door', starts: 0, goes: 0.8},
    {from: 76.5, to: 85.5, kind: 'card', film: 'sky-arrival', still: 90, light: 0.3, name: 'Out now. Free.', address: 'github.com/saschb2b',
      leads: 'https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond',
      systems: ['PortMaster handhelds · Steam Deck · Android · iPhone and iPad', 'Windows · macOS · Linux']},
  ],
};
