'use strict';
const assert = require('node:assert/strict');
function decodeLz(bytes, at = 4, size = bytes.readUInt32BE(0)) {
  const out = Buffer.alloc(size);
  let pos = 0;
  function next() { return bytes.readUInt8(at++); }
  while (pos < size) {
    const op = next();
    let length, distance;
    if (op >= 128) {
      length = 3 + ((op >> 3) & 15);
      distance = ((op & 7) << 8) + next();
    } else if (op >= 64) {
      length = 1 + (op & 63);
      assert.equal(bytes.copy(out, pos, at, at+length), length);
      at += length;
    } else if (op >= 32) length = (op & 31) + 2;
    else if (op >= 16) {
      const high = next();
      distance = ((high & 63) << 8) + next();
      length = 4 + (op & 15) + ((high & 192) >> 2);
    } else if (!op) {
      length = next() + 5;
      distance = next()*256 + next();
    } else if (op <= 2) {
      length = next() + 3;
      if (op === 1) out.fill(255, pos, pos+length);
    } else continue;
    assert(pos + length <= size);
    if (distance !== undefined) {
      assert(distance < pos);
      for (let i = 0; i < length; ++i) out[pos+i] = out[pos+i-distance-1];
    }
    pos += length;
  }
  if (arguments.length === 1) assert.equal(at, bytes.length);
  return out;
}
function stored(rom, key) {
  const at = 0x594280 + key, end = at + 4 + rom.readUInt32BE(at);
  assert(key >= 0 && !(key & 1) && end <= rom.length);
  return rom.subarray(at+4, end);
}
const decoded = (rom, key) => decodeLz(stored(rom, key));
function actorBanks(rom) {
  const directory = stored(rom, 0x109f95e);
  return Array.from({length:directory.length/4}, (_, i) =>
    ({bank:i+1, descriptorKey:directory.readUInt32BE(i*4)}));
}
module.exports = {decodeLz, stored, decoded, actorBanks};
