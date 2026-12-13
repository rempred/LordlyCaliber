'use strict';
// Qualify the fixed C allocations using zeroed artwork. Export binds the actual CI4 pixels.
const fs = require('node:fs'), path = require('node:path');
const assert = require('node:assert/strict');
const {build,bindings} = require('./compile-member.cjs');
const {member} = require('./accepted-member.cjs');
const callers = require('./display-patches.cjs');
const catalog = require('../../game/accepted/rom-owners.json');
const native = path.resolve(__dirname, '../..');
const directory = path.join(native, 'game/tools');
const read = file => fs.readFileSync(path.join(directory, file), 'utf8');

module.exports = function compile(name, site, definition) {
  const entry = definition.sites.find(s => s.name === 'source-module');
  const config = '#define LC_'+name.toUpperCase()+' 1\n#define LC_SIGNATURE '+entry.signature+
    'U\n#define LC_VERSION '+entry.version+'\n#define LC_ROM '+entry.rom+'\n#define LC_BYTES '+entry.payloadBytes+'\n';
  if (site.name === 'native-hook') {
    if (name === 'chaos') {
      const owner = require('../../game/tools/chaos-call.json').active;
      return build(read('chaos-task.c'), site.ram, site.size, owner.symbols);
    }
    const {g, symbol} = member(catalog, site.rom);
    const symbols = bindings(g, symbol);
    return build(callers[name](), site.ram, site.size, {...symbols,...site.symbols});
  }
  if (site.name !== 'source-module') {
    const extra = site.name.endsWith('continuation') ? '#define LC_CONTINUATION 1\n' : '';
    return build(config + extra + read(site.source), site.ram, site.size, site.symbols);
  }
  const bytes = Buffer.alloc(site.size, 255);
  build(config + read(site.artwork), site.ram, site.payloadBytes, {}, '.data').copy(bytes);
  build(config + read(site.source), site.ram+256, site.codeBytes, site.symbols).copy(bytes,256);
  return bytes;
};
