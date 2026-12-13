'use strict';
// Qualify each C allocation against the clean source and its linked output.
const fs = require('node:fs');
const compile = require('./lib/compile-display.cjs');
const {retailRom, sha256} = require('./lib/retail-rom.cjs');
const rom = retailRom(process.argv[2]);

function qualify(name, definition) {
  for (const site of definition.sites) {
    const retail = rom.subarray(site.rom, site.rom + site.size);
    if (!retail.length || retail.length !== site.size) throw Error('Invalid site in ' + name);
    site.retailSha256 = sha256(retail);
    if (name === 'experience') {
      site.ram = site.rom + (0x801d5ddc - 0x2190ac);
      continue;
    }
    site.normalizedSha256 = sha256(compile(name, site, definition));
  }
}
for (const name of ['experience', 'chaos', 'displays']) {
  const file = require.resolve('../game/tools/' + name + '.json');
  const catalog = require(file);
  catalog.inputs = ['US Rev 0 ROM and native site definitions'];
  if (name === 'chaos') catalog.inputs.push('chaos-call.json and maintained Chaos Frame C');
  if (name === 'displays') catalog.inputs.push('Maintained Luck and Alignment display C');
  for (const feature of catalog.features || [catalog]) qualify(feature.name || name, feature);
  fs.writeFileSync(file, JSON.stringify(catalog, null, 2) + '\n');
}
