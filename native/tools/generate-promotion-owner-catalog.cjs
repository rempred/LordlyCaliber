'use strict';
// Qualify complete C owners, including the actual relocation records of the
// retail-size family edit. Expanded layouts collect their own ELF references.
const fs = require('node:fs'), path = require('node:path'), os = require('node:os');
const assert = require('node:assert/strict');
const {retailRom, sha256} = require('./lib/retail-rom.cjs');
const {member} = require('./lib/accepted-member.cjs');
const {source} = require('./lib/class-patches.cjs');
const compile = require('./lib/compile-owned-c.cjs');
const accepted = require('../game/accepted/rom-owners.json');
const native = path.resolve(__dirname, '..'), file = require.resolve('../game/promotion/owners.json');
const catalog = require(file), rom = retailRom(process.argv[2]);
const read = name => fs.readFileSync(path.join(native, 'game/promotion', name), 'utf8');
const config = read('class_menu_config.h');
const headers = new Map(accepted.sources.flatMap(g => g.headers.map(h => [h.path, h])));
const work = fs.mkdtempSync(path.join(os.tmpdir(), 'lc-wave32a-owners-'));
catalog.input = 'US Rev 0, accepted C member extents, KMC C output and ELF relocations';
const common = {g_army_org_workspace:0x80196af8, g_player_character_records:0x80193bc0,
  g_class_records:0x80187c14, lc_class_lines:0x801ef2cc, lc_bit_masks:0x801ef370,
  lc_discovery_flags:0x80196a76, lc_named_class_map:0x801ef3b8, army_org_can_change_class:0x801d2358};
function qualify(owner) {
  const {start, size} = owner, m = member(accepted, start), {g, symbol} = m;
  const baseline = rom.subarray(start, start + size);
  assert.equal(baseline.length, size);
  const extent = m.text.reduce((sum, p) => sum + p.size, 0);
  assert(extent <= size && extent > 0);
  const result = {name:owner.name, start, size, retailSha256:sha256(baseline), tuPatch:symbol};
  for (const key of ['keySite','directGateSha256','onMaskEdit','onFlagsEdit','requiresFamilyResource','cSource'])
    if (key in owner) result[key] = owner[key];
  if (extent !== size) result.cExtent = extent;
  if (start === 0xc37ec) result.cSource = 'class-compatibility.c';
  const bindings = {...g.bindings};
  for (const [name, ranges] of Object.entries(g.targetRanges)) bindings[name] = ranges[0].address;
  delete bindings[symbol];
  const symbols = {...owner.symbols};
  for (const key of ['lc_army_owner','lc_roster','lc_class_records','lc_class_coordinates','lc_class_matrix'])
    delete symbols[key];
  const text = (result.cSource ? read(result.cSource) : source(start)).replaceAll('#include "class_menu_config.h"', config);
  for (const [key, address] of Object.entries(common))
    if (text.includes(key) && !(key in bindings)) symbols[key] = address;
  const includes = new Map(g.headers.map(h => [h.path,h]));
  function stage(body) {
    for (const [,key] of body.matchAll(/#include "([^"]+)"/g)) {
      const h = headers.get('include/' + key);
      if (h && !includes.has(h.path)) {
        includes.set(h.path,h);
        stage(fs.readFileSync(path.join(native,h.file),'utf8'));
      }
    }
  }
  stage(text);
  const sections = {'.text':m.text[0].address};
  if (m.tables.length) {
    assert.equal(m.tables.length,1);
    sections['.rodata'] = m.tables[0].address;
    if ([0xa4a00,0xc01dc].includes(start)) result.inlineTables = true;
    else result.verifyTables = true;
  }
  const b = compile(native, {name:owner.name, headers:[...includes.values()], bindings, sections,
    inlineTables:result.inlineTables}, text, work, symbols);
  const code = Buffer.from(baseline), linked = b.linked['.text'].bytes;
  assert(linked.subarray(extent).every(x => x === 0), 'Exceeded ' + owner.name);
  code.fill(0,0,extent);
  linked.copy(code,0,0,extent);
  if (result.verifyTables)
    assert.equal(sha256(b.linked['.rodata'].bytes.subarray(0,m.tables[0].size)),m.tables[0].sha256.toLowerCase());
  const used = fs.readFileSync(path.join(work,owner.name,'source.ld'),'utf8');
  result.symbols = Object.fromEntries(Object.entries(symbols).filter(([key]) => used.includes(key + ' = ')));
  result.cSourceSha256 = sha256(code);
  const refs = b.refs.filter(ref => ref.symbol === 'g_class_records');
  if (refs.length) result.cReferences = refs.map(({high,low,addend})=>({high,low,group:'classes',addend:addend+72}));
  return result;
}
catalog.owners = catalog.owners.map(qualify);
catalog.expandedOwners = catalog.expandedOwners.map(qualify);
fs.writeFileSync(file, JSON.stringify(catalog, null, 2) + '\n');
