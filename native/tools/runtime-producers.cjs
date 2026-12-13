'use strict';
// Build the portable placement recipe with the same authenticated KMC pipeline
// as the ROM baseline. The editor recompiles the C at export time.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {createCompiler} = require('./lib/compile-producer.cjs');

async function generate(native, tools, output) {
  const read = name => JSON.parse(fs.readFileSync(path.join(native, 'game/accepted', name + '.json')));
  const catalog = read('owners'), plans = {};
  const selected = new Set(catalog.owners.map(o => o.producer?.source).filter(Boolean));
  for (const file of ['art/body-policy-c', 'tools/goth-owner', 'campaign/flag-owners']) {
    const input = path.join(native, 'game', file + '.json');
    if (!fs.existsSync(input)) continue;
    const data = JSON.parse(fs.readFileSync(input));
    for (const o of [...(data.originals || []), data.retail, data.originalGetter])
      if (o?.producer) selected.add(o.producer.source);
  }
  if (selected.size) {
    const rom = read('rom-owners'), compiler = createCompiler(native, tools);
    assert.equal(catalog.acceptedFingerprint, rom.fingerprint);
    const work = path.join(path.dirname(output), 'runtime-producer-work');
    fs.mkdirSync(work, {recursive: true});
    for (const g of rom.sources.filter(g => selected.has(g.source))) {
      const plan = {tuId: g.tuId, compilerProfile: g.compilerProfile, address: g.address,
        sections: g.sections, bssContract: g.bssContract, projections: g.projections,
        switchTables: g.switchTables, bindings: g.bindings, sourceSha256: g.sourceSha256,
        headers: g.headers, targetRanges: g.targetRanges, tables: g.parts.filter(p => !p.code && p.symbol)};
      await compiler.compile(g, work, plan);
      plans[g.source] = plan;
    }
    assert.equal(Object.keys(plans).length, selected.size);
  }
  fs.writeFileSync(output, JSON.stringify(plans));
  console.log('Verified ' + selected.size + ' runtime producer recipes');
}
generate(...process.argv.slice(2).map(p => path.resolve(p))).catch(e => { console.error(e); process.exitCode = 1; });
