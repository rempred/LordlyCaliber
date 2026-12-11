'use strict';
// Qualify the complete accepted C library for a source-built ROM baseline.
// Upstream is read-only; only its named, hash-bound proofs supply placement.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {readAcceptedEvidence, digest} = require('./decomp-evidence.cjs');
function generate(root, native, stateFile, evidence = readAcceptedEvidence(root, stateFile)) {
  const imports = JSON.parse(fs.readFileSync(path.join(native, 'game/accepted/library-imports.json')));
  assert.equal(imports.fingerprint, evidence.state.fingerprint, 'Import accepted sources first');
  const groups = new Map();
  for (const t of evidence.targets.filter(t => ['PURE_C', 'HYBRID_C'].includes(t.sourceClass))) {
    const descriptor = t.provenance.proof;
    const bytes = fs.readFileSync(path.join(evidence.state.output, descriptor.path));
    assert.equal(digest(bytes), descriptor.sha256);
    const proof = JSON.parse(bytes), producer = proof.textContract.producer;
    const base = producer ? producer.vramStart : t.owners[0].vramStart;
    let group = groups.get(t.source);
    if (!group) {
      const source = 'game/accepted/library/' + t.source;
      assert.equal(digest(fs.readFileSync(path.join(native, source))), t.sourceSha256);
      const headers = t.dependencies.map(d => {
        const file = 'game/accepted/library/' + d.path;
        assert.equal(digest(fs.readFileSync(path.join(native, file))), d.sha256);
        return {path: d.path, file, sha256: d.sha256};
      });
      group = {name: t.symbol, source, sourcePath: t.source, sourceSha256: t.sourceSha256, headers,
        address: base, bindings: {}, sections: {'.text': base}, projections: [], parts: [], targets: [], targetRanges: {},
        ...(proof.textContract.mode === 'section-assigned' ? {sectionAssigned: true} : {})};
      groups.set(t.source, group);
    }
    assert.equal(group.address, base, 'Non-affine producer text: ' + t.source);
    group.targets.push(t.symbol);
    group.targetRanges[t.symbol] = t.owners.map(o => ({start: o.romStart, address: o.vramStart, size: o.bytes}));
    const bind = (name, value) => {
      value >>>= 0;
      if (!name) {
        assert.ok(proof.textContract.retainedLiteralBinding, 'Unidentified relocation: ' + t.symbol);
        assert.equal(value, proof.textContract.retainedLiteralBinding.base, t.symbol + ': retained literal base');
        return;
      }
      if (name.startsWith('.')) {
        assert.ok(['.text', '.rodata'].includes(name), 'Unknown source section: ' + name);
        if (name in group.sections) assert.equal(group.sections[name], value, t.symbol + ': ' + name);
        group.sections[name] = value;
      } else {
        assert.match(name, /^[A-Za-z_][A-Za-z0-9_]*$/);
        if (name in group.bindings) assert.equal(group.bindings[name], value, t.symbol + ': ' + name);
        group.bindings[name] = value;
      }
    };
    for (const o of t.owners) group.parts.push({section: '.text', offset: o.vramStart - base,
      start: o.romStart, address: o.vramStart, size: o.bytes, sha256: o.linkedSha256, code: 1});
    const literal = proof.textContract.retainedLiteralBinding;
    if (literal) {
      bind(literal.contract.compilerSection, literal.base);
      const trim = literal.contract.discardedTrailingZeroPadding
        ? (literal.contract.trailingZeroPaddingBytes || 0) : 0;
      const romSize = literal.contract.bytes - trim;
      assert.ok(romSize > 0, t.symbol + ': retained literal size');
      group.parts.push({section: literal.contract.compilerSection, offset: 0,
        start: literal.contract.romStart, address: literal.base, size: romSize,
        ...(trim ? {trailingZeroPadding: trim} : {}),
        sha256: literal.contract.expectedPayloadSha256, code: 0});
    }
    const mixed = proof.objectEvidence.mixedReadonly?.binding;
    if (mixed) bind('.rodata', mixed.base);
    const projection = proof.objectEvidence.auxiliaryProjection;
    for (const pair of projection?.occurrence?.pairs || []) {
      if (!pair.anchorDelta) continue;
      for (const [offset, info] of [[pair.highPlace, pair.highInfo], [pair.lowPlace, pair.lowInfo]])
        group.projections.push({offset, info, value: pair.effectiveAddress - pair.addend});
    }
    // A grouped proof describes projected owners. Use its original compiler
    // relocation addends when recovering the unsplit object's link bindings.
    const pending = new Map(), signed = n => (n << 16) >> 16;
    for (const linked of proof.linkEvidence.relocations) {
      assert.equal(linked.linkedWordExact, true); assert.equal(linked.linkedWord, linked.expectedWord);
      const raw = producer?.relocations.find(r => r.offset === linked.groupOffset);
      if (producer) assert.ok(raw, 'Missing original producer relocation: ' + t.symbol);
      const r = {...linked, symbol: raw ? raw.symbol : linked.symbol, rawWord: raw ? raw.word : linked.rawWord};
      if (r.type === 'R_MIPS_26')
        bind(r.symbol, ((r.linkedWord & 0x3ffffff) - (r.rawWord & 0x3ffffff)) * 4 + (base & 0xf0000000));
      else if (r.type === 'R_MIPS_HI16') {
        if (!pending.has(r.symbol)) pending.set(r.symbol, []);
        pending.get(r.symbol).push(r);
      } else {
        assert.equal(r.type, 'R_MIPS_LO16');
        const highs = pending.get(r.symbol);
        if (!highs?.length) {
          // Some literal loads reuse an earlier high half. The accepted literal
          // contract or another complete relocation must establish the section.
          const name = r.symbol || '.rodata';
          assert.equal((r.linkedWord - r.rawWord) & 65535, group.sections[name] & 65535,
            'Unbound low-half relocation: ' + t.symbol);
          assert.ok(name in group.sections);
        } else {
          for (const h of highs) bind(r.symbol,
            ((h.linkedWord & 65535) - (h.rawWord & 65535)) * 65536 + signed(r.linkedWord) - signed(r.rawWord));
          pending.delete(r.symbol);
        }
      }
    }
    assert.equal(pending.size, 0);
    for (const table of proof.finalTarget.auxiliarySections || []) {
      const section = table.compilerSection;
      if (!(section in group.sections)) bind(section, Number(table.vramStart));
      const segment = projection?.contract?.segments.find(s => s.outputSection === table.outputSection);
      group.parts.push({section, offset: segment ? segment.offset : Number(table.vramStart) - group.sections[section],
        start: Number(table.romStart), address: Number(table.vramStart), size: table.bytes,
        sha256: table.expectedLinkedSha256, code: 0});
    }
  }
  const sources = [...groups.values()].sort((a,b) => a.source.localeCompare(b.source));
  for (const group of sources) {
    const unique = new Map();
    for (const part of group.parts) {
      const key = part.start + ':' + part.size;
      if (unique.has(key)) assert.deepEqual(unique.get(key), part);
      unique.set(key, part);
    }
    group.parts = [...unique.values()].sort((a,b) => a.start - b.start);
    group.targets.sort();
  }
  assert.equal(sources.length, imports.counts.producerSources);
  assert.equal(sources.reduce((sum,g) => sum + g.targets.length, 0), imports.counts.owners);
  evidence.assertStable();
  return {schemaVersion: 1, generator: 'native/tools/generate-accepted-owners.cjs',
    fingerprint: evidence.state.fingerprint, revision: imports.revision, counts: imports.counts, sources};
}
// These runtime patches recompile the complete retail owner before applying an edit.
function exportOwners(native, evidence, baseline) {
  const names = ['func_0022EDD4','func_0022EC08','func_0022A964','func_000c37ec',
    'func_0013C060','func_00101DDC','func_000E5968','func_00215CF0','func_002159D0',
    'func_0010DDB4','func_0021EBBC','battle_recruit_side_one_member','battle_update_persuasion_sequence','stage_unit_tick_rest_recovery',
    'battle_compute_alignment_delta','stage_unit_recover_fatigue_and_hp','battle_actor_apply_stat_modifier','battle_compute_leader_class_bonus',
    'func_0023B048','battle_roll_persuasion_outcome','battle_actor_can_trigger_persuasion','func_00214750',
    'stage_unit_tick_fatigue','stage_site_calc_bonus_soldiers','func_002190AC','func_0010D1E8',
    'func_0010D2B0','func_00120080','battle_compute_attack_amount','func_0021D784',
    'func_0021D7A8','func_00074a9c','func_00074f90','func_00153898','func_001F265C',
    'func_000cc828','func_000cd3e8','func_000c3900'];
  const owners = names.map(symbol => {
    const target = evidence.targets.find(t => t.symbol === symbol);
    const group = baseline.sources.find(g => g.targets.includes(symbol));
    assert.ok(target && group && group.targets.length === 1, symbol);
    const text = group.parts.filter(p => p.code);
    const start = text[0].start, address = group.address;
    let size = 0;
    for (const part of text) {
      assert.equal(part.start, start + size);
      assert.equal(part.address, address + size);
      assert.equal(part.offset, size);
      size += part.size;
    }
    const source = target.sourceClass === 'HYBRID_C' ? 'accepted/hybrid/' + path.basename(group.source)
        : group.source.slice('game/'.length);
    assert.equal(digest(fs.readFileSync(path.join(native, 'game', source))), group.sourceSha256);
    return {start, size, address, symbol, source, sourceClass: target.sourceClass,
      sourceSha256: group.sourceSha256.toLowerCase(), sha256: target.linkedTargetSha256.toLowerCase(),
      symbols: group.bindings,
      headers: group.headers.map(h => ({name:h.path.slice('include/'.length),
        source:h.file.slice('game/'.length), sha256:h.sha256.toLowerCase()})),
      tables: group.parts.filter(p => !p.code).map(p => ({offset:p.offset, size:p.size,
        address:p.address, sha256:p.sha256.toLowerCase()}))};
  });
  return {generator: 'native/tools/generate-accepted-owners.cjs', revision:baseline.revision,
    acceptedFingerprint:baseline.fingerprint, owners};
}
if (require.main === module) {
  const native = path.resolve(__dirname, '..');
  const root = path.resolve(process.argv[2]), stateFile = process.argv[3];
  const evidence = readAcceptedEvidence(root, stateFile);
  const result = generate(root, native, stateFile, evidence);
  const patches = exportOwners(native, evidence, result);
  const effects = require('./generate-effect-owners.cjs').generate(root, native, stateFile, evidence);
  for (const [name, catalog] of Object.entries({'owners.json':patches, 'effect-owners.json':effects,
                                                'rom-owners.json':result})) {
    const file = path.join(native, 'game/accepted', name), contents = JSON.stringify(catalog, null, 2) + '\n';
    if (!fs.existsSync(file) || fs.readFileSync(file, 'utf8') !== contents) fs.writeFileSync(file, contents);
  }
  require('node:child_process').execFileSync(process.execPath,
    [path.join(__dirname, 'generate-agent-rom-index.cjs'), path.resolve(process.argv[2])], {stdio: 'inherit'});
  console.log('Qualified ' + result.sources.length + ' complete accepted C sources');
}
module.exports = {generate};
