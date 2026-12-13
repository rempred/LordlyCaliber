'use strict';
const fs = require('node:fs');
const sha256 = bytes => require('node:crypto').createHash('sha256').update(bytes).digest('hex');
function retailRom(file = process.env.LORDLY_TEST_ROM) {
  if (!file) throw Error('Supply the US Rev 0 ROM path or set LORDLY_TEST_ROM');
  const rom = fs.readFileSync(file);
  if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
  if (rom.readUInt32BE(0) === 0x40123780) rom.swap32();
  if (sha256(rom) !== '571e83396bc81e70da4c0a20313d82dbd7dfe685f2c37418c8e27f927e2cc67a')
    throw Error('Unmodified US Rev 0 ROM required');
  return rom;
}
module.exports = {retailRom, sha256};
