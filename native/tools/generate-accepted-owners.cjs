'use strict';
// Authentication and address recovery happen here. Compilation needs only the
// qualified catalog, imported sources and pinned Editor toolchain.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {readAcceptedEvidence, digest} = require('./decomp-evidence.cjs');
const {compilerFlags, assemblerFlags, validateMembers, recoverDataRelocations} = require('./lib/compile-producer.cjs');
const pins = require('../rebuild/toolchain.json').tools;

function bind(group, name, value) {
  value >>>= 0;
  assert.match(name, /^(?:\.[a-z]+|[A-Za-z_][A-Za-z0-9_]*)$/);
  const map = name.startsWith('.') ? group.sections : group.bindings;
  if (name in map) assert.equal(map[name], value, group.source + ': ' + name);
  map[name] = value;
}

function qualifyUnit(group, unit, evidence, proof) {
  const {shared, memberCount, members, dataOwners, rodataOwners} = unit;
  const first = members[0].owners[0];
  Object.assign(group, {tuId: shared.id, textSection: shared.tuTextSection, textBytes: shared.bytes,
    trailingZeroBytes: shared.trailingZeroBytes, memberCount,
    romBase: first.romStart - members[0].translationUnit.tuOffset - first.logicalOffset,
    dataSymbols: {'.data': shared.dataSymbols, '.rodata': shared.rodataSymbols},
    members: [], switchTables: [], bssContract: shared.bssContract, dataRelocations: []});
  for (const part of [...dataOwners, ...rodataOwners]) {
    bind(group, part.section, part.address - part.offset);
    group.parts.push({...part, kind: 'tu' + part.section, code: 0});
  }
  const relocations = ['Data', 'Rodata'].flatMap(kind =>
    (shared['expected' + kind + 'Relocations'] || []).map(r => {
      const section = '.' + kind.toLowerCase();
      assert.equal(r.type, 'R_MIPS_32');
      assert.equal(r.section, '.rel' + section);
      return {...r, section, offset: Number(r.offset)};
    }));
  if (!relocations.length) return;
  group.dataRelocations = recoverDataRelocations(group, evidence.readAssemblerObject(proof), relocations);
  for (const [i, r] of group.dataRelocations.entries()) {
    const {section, offset, addend} = r, explicit = relocations[i].addend;
    if (explicit !== undefined) assert.equal(addend, Number(explicit), 'Incorrect explicit addend: ' + shared.id);
    const part = group.parts.find(p => p.section === section && offset >= p.offset && offset + 4 <= p.offset + p.size);
    assert.ok(part && offset % 4 === 0, 'Invalid data relocation: ' + shared.id);
    const address = evidence.readWord(part.start + offset - part.offset);
    bind(group, r.symbol, address - addend);
  }
}

function qualifyRelocations(group, t, proof) {
  const {producer, retainedLiteralBinding: literal} = proof.textContract;
  const bindReference = (name, value) => {
    value >>>= 0;
    if (!name) {
      assert.equal(value, literal?.base, t.symbol + ': retained literal base');
    } else if (name === '.bss') {
      assert.equal(value, group.bssContract?.staticBaseNumber, t.symbol + ': .bss anchor');
    } else if (name === '.rodata' && group.switchTables?.some(table => group.sections[table.section] === value)) {
      // A member can reference both its switch table and TU-level constants.
      return;
    } else {
      if (name.startsWith('.')) assert.ok(['.text', '.data', '.rodata'].includes(name));
      bind(group, name, value);
    }
  };
  // Legacy groups projected relocation words into per-member objects. Recover
  // original addends by group offset. TU words already use unsplit addends.
  const pending = new Map(), signed = n => (n << 16) >> 16;
  for (const linked of proof.linkEvidence.relocations) {
    assert.equal(linked.linkedWordExact, true);
    assert.equal(linked.linkedWord, linked.expectedWord);
    const raw = producer?.relocations.find(r => r.offset === linked.groupOffset);
    if (producer) assert.ok(raw, 'Missing original producer relocation: ' + t.symbol);
    const name = raw ? raw.symbol : linked.symbol;
    const word = raw ? raw.word : linked.rawWord;
    if (linked.type === 'R_MIPS_26') {
      bindReference(name, ((linked.linkedWord & 0x3ffffff) - (word & 0x3ffffff)) * 4 + (group.address & 0xf0000000));
    } else if (linked.type === 'R_MIPS_HI16') {
      if (!pending.has(name)) pending.set(name, []);
      pending.get(name).push((linked.linkedWord - word) << 16);
    } else {
      assert.equal(linked.type, 'R_MIPS_LO16');
      const highs = pending.get(name), low = signed(linked.linkedWord) - signed(word);
      if (highs) {
        for (const high of highs) bindReference(name, high + low);
        pending.delete(name);
      } else {
        // Reused high half. Require a previously established full binding.
        const base = name === '.bss' ? group.bssContract?.staticBaseNumber :
          group.sections[name || '.rodata'] ?? group.bindings[name];
        assert.ok(Number.isInteger(base) && (base & 65535) === (low & 65535), 'Unbound low half: ' + t.symbol);
      }
    }
  }
  assert.equal(pending.size, 0, 'Unpaired HI16: ' + t.symbol);
}

function qualifyMember(group, t, proof, evidence) {
  const tu = t.translationUnit, producer = proof.textContract.producer;
  if (tu) {
    group.members.push({symbol: t.symbol, ownerSymbol: t.ownerSymbol, memberIndex: tu.memberIndex,
      tuOffset: tu.tuOffset, isLocalFunction: tu.isLocalFunction, functions: t.functions,
      proofSha256: t.provenance.proof.sha256});
  } else assert.equal(group.address, producer?.vramStart ?? t.owners[0].vramStart);
  group.targets.push(t.symbol);
  group.targetRanges[t.symbol] = t.owners.map(o => ({start: o.romStart, address: o.vramStart, size: o.bytes}));
  for (const o of t.owners) {
    const offset = tu ? tu.tuOffset + o.logicalOffset : o.vramStart - group.address;
    if (tu) {
      assert.equal(o.vramStart - offset, group.address, 'Non-affine TU VRAM: ' + t.symbol);
      assert.equal(o.romStart - offset, group.romBase, 'Non-affine TU ROM: ' + t.symbol);
    }
    group.parts.push({section: '.text', offset, symbol: t.symbol, start: o.romStart,
      address: o.vramStart, size: o.bytes, sha256: o.linkedSha256, code: 1});
  }
  const literal = proof.textContract.retainedLiteralBinding;
  if (literal) {
    const {contract, base} = literal;
    bind(group, contract.compilerSection, base);
    const trim = contract.discardedTrailingZeroPadding ? contract.trailingZeroPaddingBytes || 0 : 0;
    assert.ok(contract.bytes > trim, t.symbol + ': retained literal size');
    group.parts.push({section: contract.compilerSection, offset: 0, kind: 'literal', symbol: t.symbol,
      start: contract.romStart, address: base, size: contract.bytes - trim,
      ...(trim ? {trailingZeroPadding: trim} : {}), sha256: contract.expectedPayloadSha256, code: 0});
  }
  const mixed = proof.objectEvidence.mixedReadonly?.binding;
  if (mixed) bind(group, '.rodata', mixed.base);
  const projection = proof.objectEvidence.auxiliaryProjection;
  for (const pair of projection?.occurrence?.pairs || []) {
    if (!pair.anchorDelta) continue;
    for (const [offset, info] of [[pair.highPlace, pair.highInfo], [pair.lowPlace, pair.lowInfo]])
      group.projections.push({offset, info, value: pair.effectiveAddress - pair.addend});
  }
  const tables = proof.finalTarget.auxiliarySections || [];
  if (!tu) qualifyRelocations(group, t, proof);
  for (const table of tables) {
    const start = Number(table.romStart), address = Number(table.vramStart);
    let section = table.compilerSection;
    if (tu) {
      const aux = evidence.auxiliaries.get(start);
      assert.ok(aux?.symbol === t.symbol && aux.bytes === table.bytes && section === '.rodata',
        'Unbound TU switch table: ' + t.symbol);
      section = '.ob64.tu.' + tu.id + '.ro' + group.switchTables.length;
      group.switchTables.push({section, occurrences: aux.occurrences, mixed: aux.mixed, discarded: aux.discarded});
      group.sections[section] = address;
    } else if (!(section in group.sections)) bind(group, section, address);
    const segment = projection?.contract?.segments.find(s => s.outputSection === table.outputSection);
    group.parts.push({section, offset: segment ? segment.offset : address - group.sections[section],
      kind: tu ? 'switch' : 'auxiliary', symbol: t.symbol, start, address, size: table.bytes,
      sha256: table.expectedLinkedSha256, code: 0});
  }
  if (tu) qualifyRelocations(group, t, proof);
}

function generate(root, native, stateFile, evidence = readAcceptedEvidence(root, stateFile)) {
  const imports = JSON.parse(fs.readFileSync(path.join(native, 'game/accepted/library-imports.json')));
  assert.equal(imports.fingerprint, evidence.state.fingerprint, 'Import accepted sources first');
  const targets = new Map(evidence.targets.map(t => [t.symbol, t]));
  const sources = [], excludedRegions = [];
  const functions = new Set();
  let excludedTargets = 0;
  for (const entry of imports.imports) {
    const members = entry.owners.map(owner => {
      const t = targets.get(owner.symbol);
      assert.ok(t && t.source === entry.source && t.sourceSha256 === entry.sourceSha256 &&
        entry.compilerProfile === t.compilerProfile && entry.tuId === t.translationUnit?.id &&
        t.provenance.proof.sha256 === owner.proof.sha256, 'Stale producer: ' + entry.source);
      targets.delete(owner.symbol);
      return t;
    });
    const t = members[0], profile = t.compilerProfile ?? 'kmc-o2';
    const verify = (relative, expected) => {
      const file = 'game/accepted/library/' + relative;
      assert.equal(digest(fs.readFileSync(path.join(native, file))), expected, 'Changed accepted source: ' + file);
      return file;
    };
    const source = verify(t.source, t.sourceSha256);
    const headers = t.dependencies.map(d => ({path: d.path, file: verify(d.path, d.sha256), sha256: d.sha256}));
    if (profile === 'ido-5.3-o2-mips2') {
      for (const member of members) {
        const info = {symbol: member.symbol, ownerSymbol: member.ownerSymbol, compilerProfile: profile, source};
        for (const o of member.owners) excludedRegions.push({...info, kind: 'text', start: o.romStart,
          address: o.vramStart, size: o.bytes, sha256: o.linkedSha256});
        for (const a of evidence.readProof(member).finalTarget.auxiliarySections || [])
          excludedRegions.push({...info, kind: 'auxiliary', start: Number(a.romStart),
            address: Number(a.vramStart), size: a.bytes, sha256: a.expectedLinkedSha256});
        excludedTargets++;
      }
      continue;
    }
    for (const member of members) {
      for (const fn of member.functions) functions.add(fn.symbol);
      assert.deepEqual(member.provenance.compiler.flags, compilerFlags(profile));
      assert.equal(member.provenance.compiler.executableSha256.toLowerCase(), pins['cc1.exe']);
    }
    const first = evidence.readProof(t), tu = t.translationUnit;
    assert.equal(first.toolchain.assembler.assemblerExecutableSha256.toLowerCase(), pins['mips-kmc-elf-as.exe']);
    assert.deepEqual(first.toolchain.assembler.assemblerFlags, assemblerFlags);
    const base = tu ? t.owners[0].vramStart - tu.tuOffset - t.owners[0].logicalOffset :
      first.textContract.producer?.vramStart ?? t.owners[0].vramStart;
    const group = {name: t.symbol, source, sourcePath: t.source, sourceSha256: t.sourceSha256, headers,
      compilerProfile: profile, address: base, bindings: {}, sections: {'.text': base},
      projections: [], parts: [], targets: [], targetRanges: {},
      ...(first.textContract.mode === 'section-assigned' ? {sectionAssigned: true} : {})};
    if (tu) qualifyUnit(group, evidence.units.get(tu.id), evidence, first);
    for (const member of members) qualifyMember(group, member, member === t ? first : evidence.readProof(member), evidence);
    const unique = new Map();
    for (const part of group.parts) {
      const key = part.start + ':' + part.size;
      if (unique.has(key)) {
        const other = unique.get(key);
        if (!part.code && other.symbol !== part.symbol) {
          delete other.symbol;
          delete part.symbol;
        }
        assert.deepEqual(other, part);
      }
      unique.set(key, part);
    }
    group.parts = [...unique.values()].sort((a, b) => a.start - b.start);
    validateMembers(group);
    sources.push(group);
  }
  assert.equal(targets.size, 0, 'Missing imported target');
  assert.equal(imports.imports.length, imports.counts.producerSources);
  assert.equal(evidence.targets.length, imports.counts.owners);
  evidence.assertStable();
  const counts = {...imports.counts, kmcProducers: sources.length, kmcTargets: evidence.targets.length - excludedTargets,
    kmcFunctions: functions.size,
    bssContracts: sources.filter(g => g.bssContract).length,
    dataRows: sources.flatMap(g => g.parts).filter(p => p.kind?.startsWith('tu.')).length,
    excludedText: excludedTargets, excludedAuxiliary: excludedRegions.length - excludedTargets};
  return {schemaVersion: 1, generator: 'native/tools/generate-accepted-owners.cjs',
    fingerprint: evidence.state.fingerprint, revision: imports.revision, counts, excludedRegions, sources};
}

// Keep the runtime selection stable across renames and TU merges.
function exportOwners(native, evidence, baseline) {
  const selected = [
    [0x0022edd4, 'func_0022EDD4'], [0x0022ec08, 'func_0022EC08'],
    [0x0022a964, 'func_0022A964'], [0x000c37ec, 'func_000c37ec'],
    [0x0013c060, 'func_0013C060'], [0x00101ddc, 'func_00101DDC'],
    [0x000e5968, 'func_000E5968'], [0x00215cf0, 'func_00215CF0'],
    [0x002159d0, 'func_002159D0'], [0x0010ddb4, 'func_0010DDB4'],
    [0x0021ebbc, 'func_0021EBBC'], [0x002142c4, 'battle_recruit_side_one_member'],
    [0x00219a14, 'battle_update_persuasion_sequence'], [0x00133700, 'stage_unit_tick_rest_recovery'],
    [0x00233210, 'battle_compute_alignment_delta'], [0x00133be0, 'stage_unit_recover_fatigue_and_hp'],
    [0x0021d450, 'battle_actor_apply_stat_modifier'], [0x002347b8, 'battle_compute_leader_class_bonus'],
    [0x0023b048, 'func_0023B048'], [0x0021495c, 'battle_roll_persuasion_outcome'],
    [0x00214bdc, 'battle_actor_can_trigger_persuasion'], [0x00214750, 'func_00214750'],
    [0x00133944, 'stage_unit_tick_fatigue'], [0x00127c50, 'stage_site_calc_bonus_soldiers'],
    [0x002190ac, 'func_002190AC'], [0x0010d1e8, 'func_0010D1E8'],
    [0x0010d2b0, 'func_0010D2B0'], [0x00120080, 'func_00120080'],
    [0x0023697c, 'battle_compute_attack_amount'], [0x0021d784, 'func_0021D784'],
    [0x0021d7a8, 'func_0021D7A8'], [0x00074a9c, 'func_00074a9c'],
    [0x00074f90, 'func_00074f90'], [0x00153898, 'func_00153898'],
    [0x001f265c, 'func_001F265C'], [0x000cc828, 'func_000cc828'],
    [0x000cd3e8, 'func_000cd3e8'], [0x000c3900, 'func_000c3900']
  ];
  const physical = new Map(evidence.targets.map(t => [t.owners[0].romStart, t]));
  const owners = selected.map(([start, previous]) => {
    const target = physical.get(start);
    assert.ok(target && [target.symbol, target.ownerSymbol].includes(previous), 'Missing runtime owner: ' + previous);
    const {symbol, ownerSymbol, sourceClass} = target;
    const group = baseline.sources.find(g => g.targets.includes(symbol));
    const text = group.parts.filter(p => p.code && p.symbol === symbol);
    const address = text[0].address, offset = text[0].offset;
    let size = 0;
    for (const part of text) {
      assert.equal(part.start, start + size);
      assert.equal(part.address, address + size);
      assert.equal(part.offset, offset + size);
      size += part.size;
    }
    const source = group.source.slice('game/'.length);
    assert.equal(digest(fs.readFileSync(path.join(native, 'game', source))), group.sourceSha256);
    const tables = group.parts.filter(p => !p.code && p.symbol === symbol);
    const sharedData = group.parts.filter(p => !p.code && !p.symbol);
    return {start, size, address, symbol, ownerSymbol, source, sourceClass,
      reviewedPhysicalEntryOffset: target.reviewedPhysicalEntryOffset,
      producer: {source: group.source, tuId: group.tuId, compilerProfile: group.compilerProfile, address: group.address,
        memberOffset: offset, textSection: group.textSection || (group.sectionAssigned ? '.ob64.text' : '.text'),
        proofSha256: target.provenance.proof.sha256},
      sourceSha256: group.sourceSha256.toLowerCase(), sha256: target.linkedTargetSha256.toLowerCase(),
      symbols: group.bindings, text, sharedData,
      headers: group.headers.map(h => ({name: h.path.replace(/^include\//, ''),
        source: h.file.slice('game/'.length), sha256: h.sha256.toLowerCase()})),
      tables: tables.map(p => ({...p, sha256: p.sha256.toLowerCase()}))};
  });
  return {generator: baseline.generator, revision: baseline.revision, acceptedFingerprint: baseline.fingerprint, owners};
}

if (require.main === module) {
  const args = process.argv.slice(2);
  function option(name) {
    const index = args.indexOf(name);
    if (index < 0) return;
    const value = args.splice(index, 2)[1];
    if (!value || value.startsWith('--')) throw Error('Missing value for ' + name);
    return path.resolve(value);
  }
  const destination = option('--native'), native = destination || path.resolve(__dirname, '..');
  const skipEffects = args.includes('--skip-effects'), skipIndex = args.includes('--skip-rom-index');
  const decomp = option('--decomp'), state = option('--state');
  const positional = args.filter(a => !['--skip-effects', '--skip-rom-index'].includes(a));
  const root = decomp || path.resolve(positional.shift()), stateFile = state || positional.shift();
  assert.equal(positional.length, 0, 'Unexpected argument');
  const evidence = readAcceptedEvidence(root, stateFile);
  const result = generate(root, native, stateFile, evidence);
  const patches = exportOwners(native, evidence, result);
  const catalogs = {'owners.json': patches, 'rom-owners.json': result};
  if (!skipEffects) catalogs['effect-owners.json'] = require('./generate-effect-owners.cjs').generate(root, native, stateFile, evidence, result);
  for (const [name, catalog] of Object.entries(catalogs)) {
    const file = path.join(native, 'game/accepted', name), contents = JSON.stringify(catalog, null, 2) + '\n';
    if (!fs.existsSync(file) || fs.readFileSync(file, 'utf8') !== contents) fs.writeFileSync(file, contents);
  }
  if (!skipIndex) require('node:child_process').execFileSync(process.execPath,
    [path.join(__dirname, 'generate-agent-rom-index.cjs'), root, '--native', native], {stdio: 'inherit'});
  console.log(JSON.stringify({...result.counts, runtimeOwners: patches.owners.length}));
}
module.exports = {generate, exportOwners};
