'use strict';
// Synthetic, hash-bound evidence exercises intake failure paths without altering
// Decomp. This tests authentication/import behavior, not upstream C matching.
const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {readAcceptedEvidence, digest} = require('../decomp-evidence.cjs');
const {importAccepted} = require('../import-accepted-c.cjs');
const {recoverDataRelocations} = require('../lib/compile-producer.cjs');
const local = path.resolve(__dirname, '../../.local');
const canonical = v => Array.isArray(v) ? v.map(canonical) : v && typeof v === 'object' ?
  Object.fromEntries(Object.keys(v).sort().map(k => [k, canonical(v[k])])) : v;
const hashObject = v => digest(Buffer.from(JSON.stringify(canonical(v))));
const hash = digest(Buffer.from('fixture'));
function fixture(t, version = 6, cutRow) {
  fs.mkdirSync(local, {recursive: true});
  const root = fs.mkdtempSync(path.join(local, 'decomp-intake-test-'));
  t.after(() => {
    // This exact, newly-created fixture is the only recursive removal target.
    assert.equal(path.dirname(fs.realpathSync(root)), fs.realpathSync(local));
    assert.ok(path.basename(root).startsWith('decomp-intake-test-'));
    fs.rmSync(root, {recursive: true});
  });
  const destination = path.join(root, 'imported'), output = path.join(root, 'proofs');
  function write(relative, bytes) {
    const file = path.join(root, relative);
    fs.mkdirSync(path.dirname(file), {recursive: true});
    fs.writeFileSync(file, bytes);
  }
  const source = Buffer.from('#include "pair.h"\nint alpha(void) { return 1; }\nint beta(void) { return 2; }\n');
  const header = Buffer.from('/* retained header bytes */\r\n');
  write('src/lib/pair.c', source); write('include/pair.h', header);
  const dependencies = [{path: 'include/pair.h', sha256: digest(header)}];
  const producer = {id: 'paired', source: 'src/lib/pair.c', mode: 'native-text-owner-projection',
    members: [{symbol: 'alpha', functionSymbols: ['alpha', 'interior']}, {symbol: 'beta', functionSymbols: ['beta']}]};
  const compiler = {executableSha256: hash, manifestSha256: hash, flags: ['-O2', '-funsigned-char']};
  const build = {schemaVersion: 8, status: 'constructed', compiler: {sha256: hash, compileFlags: compiler.flags},
    objects: {manifest: {path: 'objects/manifest.json', bytes: 10, sha256: hash}}};
  function document(relative, value) {
    const data = Buffer.from(JSON.stringify(value));
    write(relative, data);
    return {bytes: data.length, sha256: digest(data)};
  }
  // The separate-checkout test also needs the authenticated inputs on its
  // source side, even when the local evidence there is older.
  const profile = {id: 'kmc-o2', pipeline: 'kmc-cc1-as', manifestPath: 'kmc.json',
    manifestSha256: hash, sha256: hash, compileFlags: compiler.flags};
  const config = document('config/compiler-profiles.json', {profile: 'us-rev0', defaultProfile: profile.id,
    profiles: {'kmc-o2': {pipeline: profile.pipeline, manifest: profile.manifestPath, manifestSha256: hash,
      executableSha256: hash, compileFlags: compiler.flags}}});
  const targets = ['alpha', 'beta'].map(symbol => ({symbol, source: producer.source}));
  if (cutRow) for (const target of targets) target.translationUnit = 'pair';
  const matching = document('config/matching-c-targets.json', {targets});
  const units = cutRow ? [{id: 'pair', source: producer.source, members: ['alpha', 'beta'],
    dataOwners: [{rowIndex: 2, sliceIndex: 0}], rodataOwners: [{rowIndex: 2, sliceIndex: 2}]}] : [];
  const structural = {translationUnitsConfig: document('config/translation-units.json', {units}),
    linkageConfig: document('config/matching-c-linkage.json', {}),
    compilationGroupConfig: document('config/matching-c-compilation-groups.json', {groups: []}),
    phase7Model: [{path: 'config/overlays/us_rev0.json', ...document('config/overlays/us_rev0.json', {})}]};
  const tools = {id: 'fixture', sourceCommit: 'fixture', tools: {assembler: 'as'}, compilerAssemblerFlags: ['-EB']};
  const manifestPath = 'config/toolchain.json', buildProvenancePath = 'config/gnu-binutils-2.6-build.json';
  const gnu = {manifestPath, buildProvenancePath, manifestSha256: document(manifestPath, tools).sha256,
    buildProvenanceSha256: document(buildProvenancePath, {outputs: {as: {sha256: hash}}}).sha256};
  const frontend = 'config/c-interface-frontend.json';
  const cInterfaceFrontend = {path: frontend, ...document(frontend, {})};
  const assembler = {...gnu, id: tools.id, sourceCommit: tools.sourceCommit,
    assemblerExecutableSha256: hash, assemblerFlags: tools.compilerAssemblerFlags};
  if (version === 7) {
    compiler.manifestPath = profile.manifestPath;
    build.compilerProfiles = {'kmc-o2': profile};
    build.acceptedInputs = {...structural, compilerProfilesConfig: config, phase8Config: matching, gnuBinutils26: gnu};
    const slices = targets.map((t, i) => ({executable: true, romStart: i * 16, romEndExclusive: i * 16 + 4,
      vramStart: 0x80000000 + i * 16, sectionName: '.part' + i + '_0'}));
    if (cutRow) for (const slice of slices) Object.assign(slice, {placementKind: 'overlay', overlayDescriptorId: 3, loadSlabId: null});
    const owners = slices.map((slice, index) => ({index, slices: [slice]}));
    const sections = [], programHeaders = [], rom = Buffer.alloc(40);
    if (cutRow) {
      const parts = [24, 28, 32].map((romStart, index) => {
        const sectionName = '.row2.s' + index, vramStart = 0x80100000 + romStart;
        sections.push({name: sectionName, offset: romStart, address: vramStart, size: 4, type: 1});
        programHeaders.push({offset: romStart, paddr: romStart, vaddr: vramStart, fileSize: 4, type: 1});
        rom.writeUInt32BE(index + 1, romStart);
        return {sectionName, romStart, romEndExclusive: romStart + 4, vramStart, vramEndExclusive: vramStart + 4,
          executable: false, placementKind: 'overlay', overlayDescriptorId: 3, loadSlabId: null};
      });
      owners.push({index: 2, romStart: 24, romEndExclusive: 36, bytes: 12, slices: parts});
    }
    build.basePhase7 = {outputs: {layout: document('baseline/layout.json', {owners})}};
    const elf = Buffer.from(rom);
    if (cutRow) {
      const parts = owners[2].slices;
      for (const i of [0, 2]) Object.assign(parts[i], {inputKind: 'matching-c', source: producer.source,
        translationUnitId: 'pair', linkedOwner: 'objects/c/tu/pair.o', matchingCDataKind: i ? 'rodata' : 'data'});
      cutRow(parts, elf);
    }
    const layout = document('proofs/layout.json', {owners,
      phase8MatchingCTargets: slices.map((slice, i) => ({...slice, symbol: targets[i].symbol})), phase8AuxiliarySections: []});
    write('proofs/phase8.us_rev0.z64', rom);
    write('proofs/phase8.elf', elf);
    build.outputs = {layout, rom: {bytes: rom.length, sha256: digest(rom)}, elf: {bytes: elf.length, sha256: digest(elf)},
      elfReport: document('proofs/phase8.elf-report.json', {sections, programHeaders})};
  }
  const buildBytes = Buffer.from(JSON.stringify(build));
  const buildReport = version === 7 ? {bytes: buildBytes.length, sha256: digest(buildBytes)} : {bytes: 100, sha256: hash};
  const state = {schemaVersion: version, status: 'verified', fingerprint: hash, verifiedAt: '2026-10-17T00:00:00Z',
    output, buildReport, rom: {bytes: 40, sha256: hash}};
  const verification = {schemaVersion: version, status: 'pass', buildReport,
    verification: {schemaVersion: version, status: 'pass', outputs: {rom: state.rom}, targets: []}};
  const fresh = {schemaVersion: version, status: 'pass', buildReport, compilerSha256: hash, toolchain: {id: 'fixture'}, targets: []};
  if (version === 7) {
    state.baseline = {phase7Output: path.join(root, 'baseline')};
    const ci = document('c-interface-report.json', {});
    Object.assign(state.rom, build.outputs.rom, {path: path.join(output, 'phase8.us_rev0.z64')});
    fresh.cInterfaceEvidence = {cInterfaceContract: 2, cInterfaceReport: path.join(root, 'c-interface-report.json'),
      cInterfaceReportSha256: ci.sha256, cInterfaceReportRawSha256: ci.sha256, cInterfaceReportBytes: ci.bytes,
      cInterfaceFrontend};
    Object.assign(state, fresh.cInterfaceEvidence);
    state.verificationReport = path.join(output, 'verification.json');
    state.freshCompilationReport = path.join(output, 'fresh-compilation.json');
    state.baselineFingerprint = hash;
    verification.output = '.';
    verification.verification.elfRomBinding = {status: 'pass', bytes: 40};
    Object.assign(fresh, {mode: 'single-isolated-build', emptyOutputAtLaunch: true,
      inputFingerprint: hash, baselineFingerprint: hash, outputSealSha256: hash, linkerInputs: build.objects.manifest});
    write('proofs/build-report.json', buildBytes);
  }
  const proofs = [];
  for (const [index, symbol] of ['alpha', 'beta'].entries()) {
    const functions = (index ? ['beta'] : ['alpha', 'interior']).map((symbol, i) => ({symbol, offset: i * 4, bytes: 4}));
    // Alpha spans two physical sections; its complete C producer also owns beta.
    const owners = functions.map((_, i) => ({sectionName: `.part${index}_${i}`, romStart: 16 * index + 4 * i,
      romEndExclusive: 16 * index + 4 * i + 4, bytes: 4, linkedSha256: hash, expectedSha256: hash, rawBytesExact: true}));
    if (version === 7) Object.assign(owners[0], {rowIndex: index, vramStart: 0x80000000 + index * 16});
    const target = {symbol, source: 'src/lib/pair.c', sourceSha256: digest(source), sourceClass: 'PURE_C',
      sourcePolicyDigest: hash, dependencies: structuredClone(dependencies), compilerAssemblyRewritten: false,
      compilationInput: {path: 'src/lib/pair.c', bytes: source.length, sha256: digest(source)}};
    const linkedFunctions = functions.map(f => ({...f, offset: '0x' + f.offset.toString(16)}));
    const match = {symbol, source: target.source, sectionName: owners[0].sectionName, owners,
      compilerTextFunctions: linkedFunctions, rawBytesExact: true, differingByteCount: 0,
      linkedTargetSha256: hash, expectedTargetSha256: hash,
      sourceObjectEvidence: {symbol, sourceClass: target.sourceClass, sourcePolicyDigest: hash,
        dependencies: structuredClone(dependencies), compilerAssemblyRewritten: false,
        compilationInput: {bytes: source.length, sha256: digest(source)}}};
    const proof = {schemaVersion: 4, kind: 'ob64-source-to-object-load-evidence',
      target: {...target, compilationInput: match.sourceObjectEvidence.compilationInput,
        sectionName: match.sectionName, ownerSections: owners.map(o => o.sectionName)},
      textContract: {mode: 'native', owners, compilerTextFunctions: functions, producer}, objectEvidence: {},
      linkEvidence: {fullOwnerExact: true}, assemblyContract: {compilerAssemblyRewritten: false},
      toolchain: {compiler, assembler: version === 7 ? assembler : fresh.toolchain}, finalTarget: {compilerTextFunctions: linkedFunctions,
        textOwners: owners.map(({romStart, romEndExclusive, rowIndex, vramStart, ...o}) => o)}};
    if (cutRow) {
      for (const fn of functions) fn.binding = 1;
      for (const [i, o] of owners.entries()) o.logicalOffset = i * 4;
      const translationUnit = {id: 'pair', source: producer.source, compilerProfile: 'kmc-o2', memberCount: 2,
        memberIndex: index, isLocalFunction: false, tuOffset: index * 8, bytes: 12, trailingZeroBytes: 0,
        owners: ['.part0_0', '.part0_1', '.part1_0'].map((sectionName, i) => ({sectionName, bytes: 4, tuOffset: i * 4})),
        dataOwners: [{rowIndex: 2, sectionName: '.row2.s0', tuOffset: 0, bytes: 4}],
        rodataOwners: [{rowIndex: 2, sectionName: '.row2.s2', tuOffset: 0, bytes: 4}]};
      proof.textContract = {mode: 'translation-unit', translationUnit, compilerTextFunctions: functions,
        owners: owners.map(o => ({...o, outputSection: o.sectionName, expectedLinkedSha256: o.linkedSha256}))};
    }
    if (version === 7) delete target.dependencies;
    fresh.targets.push(target); verification.verification.targets.push(match); proofs.push(proof);
  }
  function publish() {
    for (let i = 0; i < proofs.length; i++) {
      const target = fresh.targets.find(t => t.symbol === proofs[i].target.symbol);
      const match = verification.verification.targets.find(t => t.symbol === proofs[i].target.symbol);
      if (!target || !match) continue;
      if (version === 5) {
        target.textContract = proofs[i].textContract;
        match.linkEvidence = proofs[i].linkEvidence;
      } else {
        const bytes = Buffer.from(JSON.stringify(proofs[i]));
        const descriptor = {path: `generated/c/${target.symbol}.source-object-proof.json`, bytes: bytes.length, sha256: digest(bytes)};
        write('proofs/' + descriptor.path, bytes);
        target.sourceObjectProof = descriptor; match.sourceObjectEvidence.proof = structuredClone(descriptor);
        match.representationSha256 = hashObject({textContract: proofs[i].textContract,
          objectEvidence: proofs[i].objectEvidence, linkEvidence: proofs[i].linkEvidence});
        target.freshRepresentationSha256 = hashObject({textContract: proofs[i].textContract, objectEvidence: proofs[i].objectEvidence});
      }
    }
    reports();
  }
  function reports() {
    const v = Buffer.from(JSON.stringify(verification)), f = Buffer.from(JSON.stringify(fresh));
    state.verificationSha256 = digest(v); state.freshCompilationSha256 = digest(f);
    const directory = version === 7 ? 'proofs/' : 'build/current/';
    write(directory + 'verification.json', v); write(directory + 'fresh-compilation.json', f);
    write('build/current/state.json', JSON.stringify(state));
  }
  publish();
  return {root, destination, state, verification, fresh, proofs, source, header, write, publish, reports};
}
for (const version of [5, 6, 7]) test(`schema ${version}: complete producer, interior function and exact source bytes import`, t => {
  const f = fixture(t, version), manifest = importAccepted(f.root, f.destination, true);
  assert.deepEqual(manifest.counts, {owners: 2, functions: 3, producerSources: 1, sourceAndHeaderFiles: 2});
  assert.deepEqual(fs.readFileSync(path.join(f.destination, 'game/accepted/library/src/lib/pair.c')), f.source);
  assert.deepEqual(fs.readFileSync(path.join(f.destination, 'game/accepted/library/include/pair.h')), f.header);
  assert.deepEqual(manifest.imports[0].symbols, ['alpha', 'beta', 'interior']);
  if (version >= 6) {
    assert.equal(manifest.imports[0].producer.members.length, 2);
    assert.equal(manifest.imports[0].owners[0].physicalOwners.length, 2);
    assert.deepEqual(manifest.imports[0].compiler.flags, ['-O2', '-funsigned-char']);
  }
});
test('shared physical row keeps an unclaimed interval between two authenticated sections', t => {
  const f = fixture(t, 7, () => {});
  const evidence = readAcceptedEvidence(f.root), unit = evidence.units.get('pair');
  assert.equal(unit.dataOwners[0].sha256, digest(Buffer.from([0, 0, 0, 1])));
  assert.equal(unit.rodataOwners[0].sha256, digest(Buffer.from([0, 0, 0, 3])));
  const sibling = evidence.dataSections.get(2).get('.row2.s1');
  assert.equal(sibling.slice.romStart, 28);
  assert.equal(sibling.bytes, 4);
  assert.equal(sibling.owner.matchingCDataKind, undefined);
  f.proofs[0].textContract.translationUnit.dataOwners[0].sliceIndex = 2;
  f.publish();
  assert.throws(() => readAcceptedEvidence(f.root), /Invalid TU data owner/);
});
for (const [name, change, reason] of [
  ['scope', parts => parts[2].overlayDescriptorId++, /Phase 7 slice/],
  ['owner', parts => parts[0].translationUnitId = 'other', /TU data owner/],
  ['digest', (_, elf) => elf[32]++, /linked ELF/]
]) test('reject changed shared slice ' + name, t => {
  const f = fixture(t, 7, change);
  assert.throws(() => importAccepted(f.root, f.destination, true), reason);
  assert.equal(fs.existsSync(f.destination), false);
});
test('recover a named REL addend only from the specified ELF relocation and symbol', () => {
  // ELF32, big endian MIPS. The payload is a pointer to element 3, with
  // the byte offset encoded in .data and no addend in the proof.
  const names = '\0.shstrtab\0.strtab\0.symtab\0.ob64.tu.pair.data\0.rel.ob64.tu.pair.data\0';
  const elf = Buffer.alloc(512);
  elf.write('7f454c46010201', 'hex');
  elf.writeUInt16BE(8, 18);
  elf.writeUInt32BE(52, 32);
  elf.writeUInt16BE(40, 46);
  elf.writeUInt16BE(6, 48);
  elf.writeUInt16BE(1, 50);
  function section(index, name, type, flags, offset, size, link = 0, info = 0, stride = 0) {
    [names.indexOf(name), type, flags, 0, offset, size, link, info, 4, stride]
      .forEach((value, i) => elf.writeUInt32BE(value, 52 + 40 * index + 4 * i));
  }
  section(1, '.shstrtab', 3, 0, 300, names.length);
  section(2, '.strtab', 3, 0, 380, 7);
  section(3, '.symtab', 2, 0, 400, 32, 2, 1, 16);
  section(4, '.ob64.tu.pair.data', 1, 3, 432, 8);
  section(5, '.rel.ob64.tu.pair.data', 9, 0, 440, 8, 3, 4, 8);
  elf.write(names, 300);
  elf.write('\0table\0', 380);
  elf.writeUInt32BE(1, 416);
  elf[428] = 0x10;
  elf.writeUInt32BE(12, 436);
  elf.writeUInt32BE(4, 440);
  elf.writeUInt32BE(0x102, 444);
  const record = {section: '.data', offset: 4, symbol: 'table'};
  const recover = bytes => recoverDataRelocations({tuId: 'pair'}, bytes, [record]);
  assert.deepEqual(recover(elf), [{...record, symbolIndex: 1, addend: 12}]);
  for (const [at, value] of [[52 + 40 * 5 + 28, 3], [440, 0], [444, 0x101], [444, 0x202], [416, 2]]) {
    const changed = Buffer.from(elf);
    changed.writeUInt32BE(value, at);
    assert.throws(() => recover(changed), /Invalid (ELF relocation section|R_MIPS_32)/);
  }
});
test('dry run does not create a destination', t => {
  const f = fixture(t); importAccepted(f.root, f.destination);
  assert.equal(fs.existsSync(f.destination), false);
});
test('separate verified build authenticates sources in the selected checkout', t => {
  const proof = fixture(t, 7), checkout = fixture(t, 6);
  const stateFile = path.join(proof.root, 'build/current/state.json');
  const manifest = importAccepted(checkout.root, checkout.destination, false, stateFile);
  assert.equal(manifest.evidenceSchemaVersion, 7);
  assert.equal(manifest.counts.functions, 3);
  checkout.write('include/pair.h', 'different header');
  assert.throws(() => importAccepted(checkout.root, checkout.destination, true, stateFile), /Checkout differs/);
  assert.equal(fs.existsSync(checkout.destination), false);
  const older = path.join(checkout.root, 'build/current/state.json');
  assert.throws(() => readAcceptedEvidence(proof.root, older), /requires hash-bound schema 7/);
});
test('accepted hybrid C imports intact and still rejects altered source bytes', t => {
  const f = fixture(t, 7);
  for (let i = 0; i < f.fresh.targets.length; ++i) {
    f.fresh.targets[i].sourceClass = 'HYBRID_C';
    f.verification.verification.targets[i].sourceObjectEvidence.sourceClass = 'HYBRID_C';
    f.proofs[i].target.sourceClass = 'HYBRID_C';
  }
  f.publish();
  const manifest = importAccepted(f.root, f.destination, true);
  assert.equal(manifest.counts.owners, 2);
  assert.equal(manifest.imports[0].sourceClass, 'HYBRID_C');
  assert.deepEqual(fs.readFileSync(path.join(f.destination, 'game/accepted/library/src/lib/pair.c')), f.source);
  f.write('src/lib/pair.c', Buffer.concat([f.source, Buffer.from('// changed\n')]));
  assert.throws(() => importAccepted(f.root, f.destination, true), /source|hash|bytes/i);
});
const failures = [
  ['unsupported schema', f => { f.state.schemaVersion = 8; f.reports(); }, /unsupported/],
  ['changed report', f => f.write('build/current/verification.json', '{}'), /unsupported/],
  ['different build identity', f => { f.fresh.buildReport = {bytes: 9, sha256: hash}; f.reports(); }, /different builds/],
  ['missing linked target', f => { f.verification.verification.targets.pop(); f.reports(); }, /census differs/],
  ['duplicate target', f => { f.fresh.targets.push(f.fresh.targets[0]); f.reports(); }, /duplicate/],
  ['changed source', f => f.write('src/lib/pair.c', 'unfinished work'), /Checkout differs/],
  ['changed included header', f => f.write('include/pair.h', 'unfinished work'), /Checkout differs/],
  ['unsafe dependency', f => { f.fresh.targets[0].dependencies[0].path = '../outside.h'; f.reports(); }, /Unsupported source/],
  ['nonexact physical owner', f => { f.verification.verification.targets[0].owners[1].rawBytesExact = false; f.reports(); }, /exact physical owner/],
  ['nonexact target', f => { f.verification.verification.targets[0].differingByteCount = 4; f.reports(); }, /exact linked target/],
  ['changed proof file', f => f.write('proofs/generated/c/alpha.source-object-proof.json', '{}'), /Changed source-object proof/],
  ['unbound proof', f => { f.fresh.targets[0].sourceObjectProof.sha256 = hash; f.reports(); }, /inconsistent source-object proof/],
  ['proof from another source', f => { f.proofs[0].target.sourceSha256 = hash; f.publish(); }, /proof binding differs/],
  ['unmatched representation', f => { f.fresh.targets[0].freshRepresentationSha256 = hash; f.reports(); }, /Representation identity/],
  ['missing function census', f => { f.proofs[0].textContract.compilerTextFunctions = []; f.publish(); }, /function\/owner census/],
  ['missing complete-producer companion', f => {
    f.fresh.targets.pop(); f.verification.verification.targets.pop(); f.reports();
  }, /complete producer/],
  ['inconsistent producer compiler flags', f => {
    f.proofs[1].toolchain.compiler = {...f.proofs[1].toolchain.compiler, flags: ['-O0']}; f.publish();
  }, /Inconsistent producer identity/],
  ['unknown source class', f => { f.fresh.targets[0].sourceClass = 'UNKNOWN'; f.reports(); }, /source binding/]
];
for (const [name, change, message] of failures) test(`reject ${name} before writing`, t => {
  const f = fixture(t); change(f);
  assert.throws(() => importAccepted(f.root, f.destination, true), message);
  assert.equal(fs.existsSync(f.destination), false);
});
test('an acceptance change after read is detected', t => {
  const f = fixture(t), snapshot = readAcceptedEvidence(f.root);
  f.state.verifiedAt = '2026-10-18T00:00:00Z'; f.reports();
  assert.throws(() => snapshot.assertStable(), /changed during read/);
});
test('schema 7 uses authoritative reports and ignores stale compatibility copies', t => {
  const f = fixture(t, 7);
  f.write('build/current/verification.json', '{}');
  f.write('build/current/fresh-compilation.json', '{}');
  assert.equal(importAccepted(f.root, f.destination, true).counts.functions, 3);
});
for (const [name, change, message] of [
  ['changed interface binding', f => { f.state.cInterfaceReportBytes++; f.reports(); }, /C-interface/],
  ['changed interface report', f => f.write('c-interface-report.json', '[]'), /Changed accepted input/],
  ['changed profile config', f => f.write('config/compiler-profiles.json', '{}'), /Changed accepted input/],
  ['changed matching config', f => f.write('config/matching-c-targets.json', '{}'), /Changed accepted input/],
  ['changed TU config', f => f.write('config/translation-units.json', '{}'), /Changed accepted input/],
  ['changed linkage', f => f.write('config/matching-c-linkage.json', '[]'), /Changed accepted input/],
  ['changed compilation groups', f => f.write('config/matching-c-compilation-groups.json', '{}'), /Changed accepted input/],
  ['changed overlays', f => f.write('config/overlays/us_rev0.json', '[]'), /Changed accepted input/],
  ['changed layout', f => f.write('proofs/layout.json', '{}'), /Changed accepted input/],
  ['changed normalized ROM', f => f.write('proofs/phase8.us_rev0.z64', Buffer.alloc(40, 1)), /Changed accepted input/],
  ['wrong assembler', f => { f.proofs[0].toolchain.assembler.assemblerFlags = []; f.publish(); }, /compiler identity/],
  ['wrong flags', f => { f.proofs[0].toolchain.compiler.flags = ['-O0']; f.publish(); }, /compiler identity/],
  ['relocated report changed', f => f.write('proofs/verification.json', '{}'), /unsupported/],
  ['report outside build', f => { f.state.verificationReport = path.join(f.root, 'elsewhere.json'); f.reports(); }, /outside its build/],
  ['build changed', f => f.write('proofs/build-report.json', '{}'), /Changed accepted build/],
  ['wrong input fingerprint', f => { f.fresh.inputFingerprint = digest(Buffer.from('wrong')); f.reports(); }, /isolated-build/],
  ['nonempty build', f => { f.fresh.emptyOutputAtLaunch = false; f.reports(); }, /isolated-build/],
  ['missing ELF binding', f => { delete f.verification.verification.elfRomBinding; f.reports(); }, /isolated-build/],
  ['unbound dependencies', f => { f.verification.verification.targets[0].sourceObjectEvidence.dependencies = []; f.reports(); }, /proof binding/],
  ['changed header', f => f.write('include/pair.h', 'unfinished work'), /Checkout differs/],
  ['changed proof', f => f.write('proofs/generated/c/alpha.source-object-proof.json', '{}'), /Changed source-object proof/]
]) test(`schema 7 rejects ${name} before writing`, t => {
  const f = fixture(t, 7); change(f);
  assert.throws(() => importAccepted(f.root, f.destination, true), message);
  assert.equal(fs.existsSync(f.destination), false);
});
for (const modified of [false, true]) test(`retired source refresh ${modified ? 'preserves local edits' : 'removes only prior imports'}`, t => {
  const f = fixture(t), manifest = importAccepted(f.root, f.destination, true);
  const library = path.join(f.destination, 'game/accepted/library/src/lib');
  const retired = Buffer.from('/* previous accepted producer */');
  fs.writeFileSync(path.join(library, 'retired.c'), modified ? 'local work' : retired);
  fs.writeFileSync(path.join(library, 'unrelated.c'), 'unrelated work');
  manifest.imports.push({source: 'src/lib/retired.c', sourceSha256: digest(retired),
    file: 'game/accepted/library/src/lib/retired.c', symbols: ['retired'], dependencies: []});
  const manifestPath = path.join(f.destination, 'game/accepted/library-imports.json');
  fs.writeFileSync(manifestPath, JSON.stringify(manifest));
  const before = fs.readFileSync(manifestPath);
  if (modified) {
    assert.throws(() => importAccepted(f.root, f.destination, true), /local edits/);
    assert.deepEqual(fs.readFileSync(manifestPath), before);
    assert.equal(fs.readFileSync(path.join(library, 'retired.c'), 'utf8'), 'local work');
  } else {
    importAccepted(f.root, f.destination); // Dry runs preserve retired files, too.
    assert.ok(fs.existsSync(path.join(library, 'retired.c')));
    importAccepted(f.root, f.destination, true);
    assert.equal(fs.existsSync(path.join(library, 'retired.c')), false);
  }
  assert.equal(fs.readFileSync(path.join(library, 'unrelated.c'), 'utf8'), 'unrelated work');
});
