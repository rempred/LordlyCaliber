'use strict';
// The native catalog owns launch ranges. Only hashes come from the private ROM.
const fs = require('node:fs');
const {retailRom, sha256} = require('./lib/retail-rom.cjs');
const rom = retailRom(process.argv[2]);
const file = require.resolve('../game/director/background-owners.json');
const catalog = require(file);
catalog.input = 'US Rev 0 launch functions and routing tables';
for (const owner of catalog.owners) {
  const bytes = rom.subarray(owner.rom, owner.rom + owner.size);
  if (!bytes.length || bytes.length !== owner.size) throw Error('Invalid extent for ' + owner.name);
  owner.sha256 = sha256(bytes);
}
fs.writeFileSync(file, JSON.stringify(catalog, null, 2) + '\n');
