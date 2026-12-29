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

// ---- The whole trailer. Every cut is on a beat of the music (120 a minute; 80 from 15, 39 and 76.5; 160 from 54). Nearly all of it is seen from above, and the view moves by a fifth of the picture at most:
// `part` is what one sees of the recording at the beginning and at the end, [left, top, wide]
const HALL = [[0.5, 0.4], [0.28, 0.25], [0.72, 0.25]], POOL = [[0.19, 0.34], [0.81, 0.35], [0.41, 0.15]];
/** Recordings one after the other, each as long as the list says: [name, first picture, part, more] */
const after = (from, long, ...films) => films.map(([film, starts, part, more], i) => {
  const begins = from + long.slice(0, i).reduce((sum, each) => sum + each, 0);
  return {from: begins, to: begins + long[i], kind: 'film', film, starts, part, ...more};
});
/** All systems of a release in groups: a drawing (stage.js, SIGNS), the name, and with which second of `any-screen` it lights up */
const SYSTEMS = [
  [['computer', 'Windows', 6], ['laptop', 'macOS', 4], ['terminal', 'Linux', 5]], [['deck', 'Steam Deck', 4], ['handheld', 'PortMaster', 2]],
  [['phone', 'Android', 0], ['slim', 'iPhone', 0], ['tablet', 'iPad', 3]], [['globe', 'Browser', 1]],
];
/** The colours of the four heroes, as the game marks them */
const FOUR = ['#7fdc5c', '#ff5b48', '#56a9ff', '#b98cff'];
CUTS.trailer = {
  seconds: 97.5,
  shots: [
    CUTS['opening-glimpse'].shots[0],
    // The castle: four long pictures. Two of them begin as they were drawn
    {from: 15, to: 18, kind: 'film', film: 'castle-light', starts: 4, part: [[0.13, 0.03, 0.72], [0.02, 0.01, 0.72]]},
    {from: 18, to: 21, kind: 'light', old: 'castle-hall-old', first: 0, ours: 'castle-hall', starts: 0, light: [0.75, 1.9], lamps: HALL, part: [[0.125, 0.165, 0.75], [0.155, 0, 0.69]]},
    {from: 21, to: 24, kind: 'film', film: 'castle-windows', starts: 0, part: [[0.11, 0, 0.78], [0.17, 0, 0.67]], says: {text: 'An old world in a new light', from: 0.3, to: 2.9}},
    {from: 24, to: 27, kind: 'light', old: 'castle-pool-old', first: 0, ours: 'castle-pool', starts: 0, light: [0.75, 1.7], lamps: POOL, part: [[0.126, 0.13, 0.748], [0.13, 0.05, 0.73]]},
    // Every run is another one. One long, two short, as the drums do it
    ...after(27, [1, 0.5, 0.5, 1, 0.5, 0.5, 1, 1],
      ['run-door', 0, [[0.18, 0.12, 0.62], [0.18, 0.02, 0.62]]], ['run-chest', 20, [[0.16, 0.03, 0.62], [0.2, 0.06, 0.55]]], ['run-rupees', 14, [[0.22, 0.25, 0.56], [0.22, 0.23, 0.56]]],
      ['run-fight', 10, [[0.18, 0.25, 0.68], [0.22, 0.3, 0.6]]], ['run-shop', 4, [[0.17, 0.06, 0.68], [0.15, 0.02, 0.68]]], ['run-square', 24, [[0.09, 0.14, 0.86], [0.02, 0.14, 0.86]]],
      ['run-wheel', 6, [[0.16, 0.17, 0.7], [0.19, 0.2, 0.64]]], ['run-mines', 20, [[0.26, 0.27, 0.64], [0.31, 0.31, 0.58]]]),
    {from: 33, to: 34, kind: 'film', film: 'mosaic-4', starts: 0},
    {from: 34, to: 35, kind: 'film', film: 'mosaic-9', starts: 60},
    {from: 35, to: 37.5, kind: 'turns', films: ['mosaic-16-old', 'mosaic-16'], at: [0.5], takes: 0.9, starts: 120, lamps: [[0.5, 0.5]]},
    {from: 37.5, to: 39, kind: 'film', film: 'run-tent', starts: 0, part: [[0.28, 0.01, 0.56], [0.33, 0.04, 0.5]], goes: 0.4},
    // The village: one look into the sky, then one walk through the whole year
    {from: 39, to: 42, kind: 'film', film: 'village-morning', starts: 0, comes: 0.5},
    {from: 42, to: 48, kind: 'turns', films: ['village-spring', 'village-summer', 'village-autumn', 'village-winter'], at: [1.5, 3, 4.5], takes: 0.5, starts: 10, lamps: [[0.5, 0.6]],
      says: {text: 'A village for every season', from: 0.4, to: 5.6}},
    {from: 48, to: 51, kind: 'film', film: 'village-night', starts: 10, part: [[0, 0.02, 0.92], [0.08, 0.05, 0.92]]},
    ...after(51, [1.5, 1.5], ['village-hearth', 0, [[0.13, 0.03, 0.75], [0.17, 0.06, 0.67]]], ['village-feast', 6, [[0.14, 0.02, 0.76], [0.17, 0.04, 0.69]]]),
    // The arcade
    ...after(54, [3, 1.5, 2.25, 2.25], ['arcade-hall', 0, [[0.055, 0.07, 0.9], [0.115, 0.02, 0.8]]], ['arcade-dance', 0, [[0.17, 0.16, 0.64], [0.21, 0.19, 0.57]]],
      ['arcade-tower', 15, [[0.15, 0.055, 0.7], [0.16, 0.025, 0.68]]], ['arcade-cucco', 20, [[0.335, 0.09, 0.64], [0.38, 0.125, 0.58]]]),
    // Together: four on one screen until they part and the picture divides, then four programs in one adventure, each on a screen of its own shape
    {from: 63, to: 64.5, kind: 'film', film: 'together-one', starts: 36, says: {text: 'Up to four players', marks: FOUR, from: 0.3, to: 9}},
    {from: 64.5, to: 66, kind: 'film', film: 'together-one', starts: 412, says: {text: 'Up to four players', marks: FOUR, from: -1, to: 1.4}},
    {from: 66, to: 70.5, kind: 'windows', along: 'online', colours: FOUR, says: {text: 'On one screen · Or online', from: 0.5, to: 4.4}, goes: 0.3, windows: [
      {film: 'online-0', at: -0.7, frame: [275, 56, 854, 366], part: [0, 0, 1]}, {film: 'online-1', at: 0.5, frame: [275, 450, 706, 398], part: [0, 0, 1]},
      {film: 'online-2', at: 1, frame: [1009, 450, 636, 398], part: [0, 0, 1]}, {film: 'online-3', at: 1.5, frame: [1157, 56, 488, 366], part: [0, 0, 1]}]},
    // Further down
    ...after(70.5, [1.5, 1.5, 1.5, 1.5], ['deep-sand', 0, [[0.18, 0.33, 0.62], [0.18, 0.18, 0.62]]], ['deep-lake', 0, [[0.03, 0.17, 0.78], [0.21, 0.17, 0.76]]],
      ['deep-falls', 0, [[0.2, 0.18, 0.62], [0.2, 0.13, 0.62]]], ['deep-fountain', 0, [[0.17, 0.28, 0.69], [0.21, 0.29, 0.6]]]),
    // The castle in the sky, behind him
    {from: 76.5, to: 79.5, kind: 'film', film: 'sky-arrival', starts: 115, comes: 0.3},
    {from: 79.5, to: 82.5, kind: 'film', film: 'sky-door', starts: 0, goes: 0.5},
    // Any screen: its window changes on every beat, and below it the systems light up that have such a one. They stay for the card, and so does the name
    {from: 82.5, to: 90.5, kind: 'shapes', film: 'any-screen', along: 'any-screen', beats: [0, 1, 2, 3, 4, 5, 6, 7], systems: SYSTEMS},
    {from: 90.5, to: 97.5, kind: 'card', film: 'heroes', starts: 0, part: [[0.205, 0.215, 0.56], [0.219, 0.232, 0.53]], lamps: [[0.34, 0.489], [0.466, 0.547], [0.553, 0.547], [0.632, 0.484]], takes: 1, lens: [0.5, 0.475, 0.35, 0.2], title: {film: 'any-screen', starts: 480}, systems: SYSTEMS,
      offers: ['Available now', 'Free download'], address: 'saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond', whose: 'Based on Dungeons of Infinity\nby Justin Bohemier.\nUnofficial fan project. The Legend\nof Zelda belongs to Nintendo.'},
  ],
};
