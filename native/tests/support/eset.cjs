'use strict';
const assert = require('node:assert/strict');
function parseEset(bytes) {
  const nodes = bytes.readUInt16BE(4), extra = bytes.readUInt16BE(6);
  function rows(start, count, width) {
    assert(start + count * width <= bytes.length);
    return Array.from({length:count}, (_, i) => bytes.subarray(start + width*i, start + width*(i+1)));
  }
  return {header:bytes.subarray(8, 14), seed:bytes.subarray(16, 18),
    squads:rows(18, bytes.readUInt16BE(14), 18),
    nodes:rows(nodes+1, bytes.readUInt8(nodes), 18),
    extra:extra ? rows(extra+1, bytes.readUInt8(extra), 10) : null};
}
function serializeEset({header, seed, squads, nodes, extra}) {
  assert(!squads.length || nodes.length);
  // The count and first node byte share the final squad's tail (or the seed).
  const second = 16 + 18*squads.length, third = second + 1 + 18*nodes.length;
  const out = Buffer.alloc(third + (extra ? 1 + 10*extra.length : 0));
  [8, 15, second, extra ? third : 0].forEach((word, i) => out.writeUInt16BE(word, 2*i));
  header.copy(out, 8);
  out.writeUInt16BE(squads.length, 14);
  seed.copy(out, 16);
  Buffer.concat(squads).copy(out, 18);
  out[second] = nodes.length;
  Buffer.concat(nodes).copy(out, second+1);
  if (extra) {
    out[third] = extra.length;
    Buffer.concat(extra).copy(out, third+1);
  }
  return out;
}
module.exports = {parseEset, serializeEset};
