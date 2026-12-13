'use strict';
// Preserve qualified compatibility hashes and site layouts in the native catalogs.
const fs = require('node:fs');
const assemble = require('./lib/assemble-display-tool.cjs');
const {retailRom, sha256} = require('./lib/retail-rom.cjs');
const rom = retailRom(process.argv.slice(2).find(arg => arg !== '--remember-current'));

function qualify(name, definition) {
  for (const site of definition.sites) {
    const retail = rom.subarray(site.rom, site.rom + site.size);
    if (!retail.length || retail.length !== site.size) throw Error('Invalid site in ' + name);
    site.retailSha256 = sha256(retail);
    if (name === 'experience') {
      site.ram = site.rom + (0x801d5ddc - 0x2190ac);
      continue;
    }
    // The whole task-submission function is qualified by generate-chaos-call.cjs.
    if (name === 'chaos' && site.name === 'native-hook') continue;
    const history = new Set(site.previousNativeSha256);
    if (process.argv.includes('--remember-current')) history.add(site.normalizedSha256);
    site.normalizedSha256 = sha256(assemble(name, site, definition));
    history.delete(site.normalizedSha256);
    if (history.size) site.previousNativeSha256 = [...history].sort();
    else delete site.previousNativeSha256;
  }
}
for (const name of ['experience', 'chaos', 'displays']) {
  const file = require.resolve('../game/tools/' + name + '.json');
  const catalog = require(file);
  catalog.inputs = ['US Rev 0 ROM and native site definitions'];
  if (name === 'chaos') catalog.inputs.push('chaos-call.json and maintained Chaos Frame assembly');
  if (name === 'displays') catalog.inputs.push('Maintained Luck and Alignment display assembly');
  for (const feature of catalog.features || [catalog]) qualify(feature.name || name, feature);
  fs.writeFileSync(file, JSON.stringify(catalog, null, 2) + '\n');
}
