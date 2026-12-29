// The cuts of the trailer: what one sees, second by second. The recordings are those of film.py.
const soft = part => part * part * (3 - 2 * part);

export const CUTS = {
  // Its clock is the one of the music: 9.0 the light, 11.0 all of it is ours, 12.0 the camera sinks behind him, 13.5 lightning, 15.0 the castle
  opening: {
    seconds: 16.5,
    fades: time => 1 - soft(Math.max(0, time - 15.9) / 0.6),
    shots: [{
      from: 0, to: 15, kind: 'light', old: 'forest-old', first: 0, along: 'forest-room', ours: 'forest', starts: 530, light: [9, 11], lamp: [0.498, 0.68], rim: 0, high: 0, below: 15, lift: 2.3,
      near: {scale: 1.7, at: [0.5, 0.6], from: 0.4, to: 4.3}, // it begins close to him, or nobody would see him on a phone
      spreads: part => 0.55 * part + 0.45 * soft(part),
      melts: {film: 'forest-above', starts: 710, at: 11.9, for: 0.25}, // the game changes its lens in one step when the camera sets off
      name: {comes: 4.5, joins: 11, goes: 12.9, wide: 0.54, top: 0.05},
    }, {from: 15, to: 16.5, kind: 'film', film: 'castle-dais', starts: 20}],
  },
};

// The same with a lightning in the second second that shows our forest for a moment
const {opening} = CUTS;
CUTS['opening-glimpse'] = {...opening, shots: opening.shots.map((shot, i) => i ? shot : {...shot,
  glimpse: {film: 'glimpse', starts: 80, at: 1.5, holds: 0.28, fades: 0.4, light: 1.15, stands: [0.629, 0.49], was: [0.617, 0.549]}})};
