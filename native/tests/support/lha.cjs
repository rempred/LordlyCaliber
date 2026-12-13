'use strict';
// Independent LH5 reader. Build canonical codes directly from the block lengths.
const assert = require('node:assert/strict');
function crc16(bytes) {
  let crc = 0;
  for (const byte of bytes) {
    crc ^= byte;
    for (let i = 0; i < 8; ++i) crc = (crc >>> 1) ^ (crc & 1 ? 0xa001 : 0);
  }
  return crc;
}
function lh5Decompress(input, size) {
  let bit = 0;
  function read(n) {
    assert(bit + n <= input.length * 8, 'truncated LH5 stream');
    let value = 0;
    while (n--) {
      value = value * 2 + ((input[bit >> 3] >> (7 - (bit & 7))) & 1);
      ++bit;
    }
    return value;
  }
  function tree(width, limit, lengths) {
    const count = read(width);
    assert(count <= limit);
    if (!count) {
      const symbol = read(width);
      assert(symbol < limit);
      return () => symbol;
    }
    const lens = [];
    while (lens.length < count) lengths(lens);
    assert.equal(lens.length, count);
    const codes = new Map();
    let code = 1;
    for (let len = 1; len <= 16; ++len) {
      code *= 2;
      lens.forEach((n, i) => { if (n === len) codes.set(code++, i); });
    }
    assert.equal(code, 1 << 17, 'incomplete LH5 tree');
    return () => {
      let prefix = 1;
      while (prefix < 65536) {
        prefix = prefix * 2 + read(1);
        if (codes.has(prefix)) return codes.get(prefix);
      }
      throw Error('invalid LH5 code');
    };
  }
  function length(lens) {
    let n = read(3);
    if (n === 7) while (read(1)) ++n;
    lens.push(n);
  }
  const out = Buffer.alloc(size);
  let pos = 0;
  while (pos < size) {
    let tokens = read(16);
    assert(tokens > 0);
    const meta = tree(5, 19, lens => {
      length(lens);
      if (lens.length === 3) lens.push(...Array(read(2)).fill(0));
    });
    const literal = tree(9, 510, lens => {
      const sym = meta();
      if (sym > 2) lens.push(sym - 2);
      else lens.push(...Array(sym === 0 ? 1 : sym === 1 ? read(4) + 3 : read(9) + 20).fill(0));
    });
    const distance = tree(4, 14, length);
    while (tokens--) {
      const sym = literal();
      if (sym < 256) out[pos++] = sym;
      else {
        const bits = distance();
        const back = 1 + (bits ? (1 << (bits - 1)) + read(bits - 1) : 0);
        for (let n = sym - 253; n; --n, ++pos) out[pos] = pos < back ? 32 : out[pos - back];
      }
    }
  }
  assert.equal(pos, size);
  return out;
}
module.exports = {lh5Decompress, crc16};
