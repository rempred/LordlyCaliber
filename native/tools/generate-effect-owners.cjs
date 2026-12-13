'use strict';
// Maintainer-only: qualify link addresses from authenticated accepted proofs.
// Normal builds need only the carried sources and this generated manifest.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {readAcceptedEvidence, digest} = require('./decomp-evidence.cjs');
function generate(root, native, stateFile, evidence = readAcceptedEvidence(root, stateFile), baseline) {
  const upstreamInventory = path.join(root, 'docs/Plans/attack-effects-program-draft/inventory.json');
  const stagedInventory = path.join(native, 'game/accepted/effect-inventory.json');
  const localInventory = fs.existsSync(stagedInventory) ? stagedInventory :
    path.join(__dirname, '..', 'game/accepted/effect-inventory.json');
  const inventoryBytes = fs.readFileSync(fs.existsSync(upstreamInventory) ? upstreamInventory : localInventory);
  const inventory = JSON.parse(inventoryBytes);
  const inventorySha256 = inventory.originalInventorySha256 || digest(inventoryBytes);
  const supplemental = ['000458f0', '00045934', '00045a50', '00050918', '000509f4',
    '00042dc4', '00042e64', '00042f68', '00043000', '0021D7F0', '0021DCA4', '0021E50C', '002213DC'];
  const selectedStarts = new Set([...inventory.targets.map(t => Number(t.romStart)),
    ...supplemental.map(id => parseInt(id, 16))]);
  const imports = JSON.parse(fs.readFileSync(path.join(native, 'game/accepted/library-imports.json')));
  assert.equal(imports.fingerprint, evidence.state.fingerprint, 'Import the accepted library first');
  baseline ??= JSON.parse(fs.readFileSync(path.join(native, 'game/accepted/rom-owners.json')));
  assert.equal(baseline.fingerprint, imports.fingerprint);
  const byTarget = new Map(baseline.sources.flatMap(g => g.targets.map(name => [name, g])));
  const owners = [];
  for (const t of evidence.targets) {
    const address = t.owners[0].vramStart, start = t.owners[0].romStart;
    if (!selectedStarts.has(start) || t.sourceClass !== 'PURE_C') continue;
    const g = byTarget.get(t.symbol);
    assert.ok(g && g.sourceSha256 === t.sourceSha256, 'Missing effect producer: ' + t.symbol);
    const proof = evidence.readProof(t);
    const parts = [];
    let size = 0;
    for (const owner of t.owners) {
      assert.equal(owner.vramStart, address + size);
      assert.equal(owner.romStart, start + size);
      parts.push({offset: size, size: owner.bytes, sha256: owner.linkedSha256});
      size += owner.bytes;
    }
    const tables = g.parts.filter(p => !p.code && (p.symbol === t.symbol || (!g.tuId && !p.symbol)))
      .map(p => ({romStart: p.start, vramStart: p.address, bytes: p.size, expectedLinkedSha256: p.sha256}));
    owners.push({symbol: t.symbol, ownerSymbol: t.ownerSymbol, source: g.source, sourceSha256: g.sourceSha256,
      tuId: g.tuId, mode: proof.textContract.mode, address, start, size, parts, tables});
  }
  // The historical inventory includes original owner suffixes. Current accepted
  // ownership defines the C extent; retain the suffix in the loaded ROM. A former
  // entry that is now a continuation must be fully covered by its coupled producer.
  owners.sort((a,b) => a.start - b.start);
  for (let i = 1; i < owners.length; ++i)
    assert.ok(owners[i-1].start + owners[i-1].size <= owners[i].start, 'Overlapping compiled owners');
  let retainedSuffixBytes = 0;
  for (const target of inventory.targets) {
    const start = Number(target.romStart), end = Number(target.romEndExclusive), address = Number(target.ramStart);
    assert.equal(end - start, target.bytes);
    const named = owners.find(o => o.start === start || o.symbol.toLowerCase() === target.symbol.toLowerCase());
    if (named) { assert.equal(named.start, start); assert.equal(named.address, address); }
    const acceptedEnd = named ? Math.min(end, named.start + named.size) : end;
    retainedSuffixBytes += end - acceptedEnd;
    let cursor = start;
    for (const owner of owners) {
      if (owner.start > cursor || owner.start + owner.size <= cursor) continue;
      assert.equal(owner.address + cursor - owner.start, address + cursor - start, target.symbol + ': RAM mapping');
      cursor = Math.min(acceptedEnd, owner.start + owner.size);
      if (cursor === acceptedEnd) break;
    }
    assert.equal(cursor, acceptedEnd, 'Missing accepted C coverage: ' + target.symbol);
  }
  evidence.assertStable();
  assert.equal(owners.length, 541);
  return {schemaVersion: 2, generator: 'native/tools/generate-effect-owners.cjs',
    fingerprint: evidence.state.fingerprint, revision: imports.revision,
    scope: {inventorySha256, targets: inventory.targets.length,
      inventoryBytes: inventory.targets.reduce((sum, t) => sum + t.bytes, 0), retainedSuffixBytes,
      programCallbacks: inventory.counts.programCallbacks, effectSlots: inventory.counts.attackEffectSlots},
    purpose: 'Compile accepted C for isolated previews; retain modified ROM owners and unconverted code.',
    owners};
}
if (require.main === module) {
  const args = process.argv.slice(2), index = args.indexOf('--native');
  const native = index < 0 ? path.resolve(__dirname, '..') : path.resolve(args.splice(index, 2)[1]);
  const result = generate(path.resolve(args[0]), native, args[1]);
  fs.writeFileSync(path.join(native, 'game/accepted/effect-owners.json'), JSON.stringify(result, null, 2) + '\n');
  console.log('Qualified ' + result.owners.length + ' accepted C owners');
}
module.exports = {generate};
