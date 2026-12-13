'use strict';
// Refresh the native model fields from the ROM. generate-consumable-c.cjs owns the C source.
const fs = require('node:fs');
const {retailRom, sha256} = require('./lib/retail-rom.cjs');
const file = require.resolve('../game/consumables/effects.json');
const catalog = require(file), rom = retailRom(process.argv[2]);
const {start, size, address, dispatch, models} = catalog;
const code = rom.subarray(start, start + size);
catalog.input = 'US Rev0 z64 SHA256 ' + sha256(rom);
catalog.retailSha256 = sha256(code);
dispatch.retailSha256 = sha256(rom.subarray(dispatch.start, dispatch.start + dispatch.size));
catalog.calls = {};
for (let i = 0; i < size; i += 4) {
  const word = code.readUInt32BE(i);
  if (![2, 3].includes(word >>> 26)) continue;
  const target = 0x80000000 + (word & 0x3ffffff) * 4;
  if (target < address || target >= address + size)
    catalog.calls['service_' + target.toString(16)] = target;
}
const seen = new Set();
for (const model of models) for (const field of model.fields) {
  if (field.offset % 4 || seen.has(field.offset)) throw Error('Invalid effect parameter ' + field.symbol);
  seen.add(field.offset);
  field.retail = code.readUInt32BE(field.offset);
}
fs.writeFileSync(file, JSON.stringify(catalog, null, 2) + '\n');
