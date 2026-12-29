/** The squares of a code to scan (QR, versions 1 to 6, repair level M) that holds this text: rows of 0 and 1, without the white edge of four that it needs */
export function code(text) {
  const BLOCKS = [, [16, 10, 1], [28, 16, 1], [44, 26, 1], [32, 18, 2], [43, 24, 2], [27, 16, 4]]; // words of data and of repair in a block, and how many blocks
  const bytes = [...new TextEncoder().encode(text)], version = BLOCKS.findIndex((one, i) => i && bytes.length + 2 <= one[0] * one[2]);
  if (version < 0) throw new Error('too long for a code: ' + text);
  const [data, repair, blocks] = BLOCKS[version], wide = 17 + 4 * version, bits = [], put = (value, many) => { while (many--) bits.push(value >> many & 1); };
  put(4, 4);
  put(bytes.length, 8);
  for (const one of bytes) put(one, 8);
  put(0, 4);
  const words = [];
  for (let i = 0; i < bits.length; i += 8) words.push(parseInt(bits.slice(i, i + 8).join(''), 2));
  while (words.length < data * blocks) words.push(words.length % 2 === bytes.length % 2 ? 0xEC : 0x11);

  // Reed and Solomon's repair words, in the field of 256 numbers
  const power = [], log = [];
  for (let i = 0, one = 1; i < 255; ++i) { power[i] = one; log[one] = i; one = one << 1 ^ (one & 128 ? 0x11D : 0); }
  const times = (a, b) => a && b ? power[(log[a] + log[b]) % 255] : 0;
  let divisor = [1];
  for (let i = 0; i < repair; ++i) { const next = [...divisor, 0]; divisor.forEach((one, k) => { next[k + 1] ^= times(one, power[i]); }); divisor = next; }
  const rest = part => {
    const left = [...part, ...Array(repair).fill(0)];
    for (let i = 0; i < part.length; ++i) { const first = left[i]; divisor.forEach((one, k) => { left[i + k] ^= times(one, first); }); }
    return left.slice(part.length);
  };
  const parts = Array.from({length: blocks}, (_, i) => words.slice(i * data, (i + 1) * data)), repairs = parts.map(rest), all = [];
  for (const [rows, many] of [[parts, data], [repairs, repair]]) for (let i = 0; i < many; ++i) for (const part of rows) all.push(part[i]);

  const grid = Array.from({length: wide}, () => Array(wide).fill(null)), set = (x, y, on) => { if (grid[y]?.[x] !== undefined) grid[y][x] = Number(on); };
  for (let i = 8; i < wide - 8; ++i) { set(i, 6, i % 2 === 0); set(6, i, i % 2 === 0); }
  for (const [left, top] of [[0, 0], [wide - 7, 0], [0, wide - 7]]) for (let y = -1; y < 8; ++y) for (let x = -1; x < 8; ++x) {
    const ring = Math.max(Math.abs(x - 3), Math.abs(y - 3));
    set(left + x, top + y, ring !== 2 && ring < 4);
  }
  if (version > 1) for (let y = -2; y < 3; ++y) for (let x = -2; x < 3; ++x) set(wide - 7 + x, wide - 7 + y, Math.max(Math.abs(x), Math.abs(y)) !== 1);
  const MASK = 2;
  let sum = MASK;
  for (let i = 0; i < 10; ++i) sum = sum << 1 ^ (sum >> 9) * 0x537;
  const kind = (MASK << 10 | sum) ^ 0x5412, bit = i => kind >> i & 1;
  for (let i = 0; i < 15; ++i) {
    if (i < 6) set(8, i, bit(i)); else if (i < 8) set(8, i + 1, bit(i)); else if (i === 8) set(7, 8, bit(i)); else set(14 - i, 8, bit(i));
    if (i < 8) set(wide - 1 - i, 8, bit(i)); else set(8, wide - 15 + i, bit(i));
  }
  set(8, wide - 8, true);
  let next = 0;
  for (let right = wide - 1; right > 0; right -= 2) {
    if (right === 6) right = 5;
    for (let row = 0; row < wide; ++row) for (const x of [right, right - 1]) {
      const y = right + 1 & 2 ? row : wide - 1 - row;
      if (grid[y][x] === null) { grid[y][x] = (next < 8 * all.length ? all[next >> 3] >> 7 - (next & 7) & 1 : 0) ^ (x % 3 === 0); ++next; }
    }
  }
  return grid;
}
