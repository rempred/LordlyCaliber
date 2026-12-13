'use strict';
// The native catalog owns launch ranges. Only hashes come from the private ROM.
const fs = require('node:fs');
const {retailRom, sha256} = require('./lib/retail-rom.cjs');
const rom = retailRom(process.argv[2]);
const file = require.resolve('../game/director/background-owners.json');
const catalog = require(file);
catalog.input = 'US Rev 0 launch functions and routing tables';
const ranges = new Map(require('../game/accepted/rom-owners.json').sources.flatMap(g =>
  Object.values(g.targetRanges).flat().map(p => [p.start, g.parts.find(part => part.code && part.start === p.start)])));
for (const owner of catalog.owners) {
  const region = ranges.get(owner.rom);
  if (region && sha256(rom.subarray(region.start, region.start + region.size)) !== region.sha256.toLowerCase())
    throw Error('Unexpected background member at ' + owner.rom.toString(16));
  const bytes = rom.subarray(owner.rom, owner.rom + owner.size);
  if (!bytes.length || bytes.length !== owner.size) throw Error('Invalid extent for ' + owner.name);
  owner.sha256 = sha256(bytes);
}
fs.writeFileSync(file, JSON.stringify(catalog, null, 2) + '\n');
