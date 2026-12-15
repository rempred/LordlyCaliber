'use strict';
// Read accepted evidence only. Never runs upstream tools or changes their output.
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const digest = bytes => crypto.createHash('sha256').update(bytes).digest('hex').toUpperCase();
const canonical = value => Array.isArray(value) ? value.map(canonical) :
  value && typeof value === 'object' ? Object.fromEntries(Object.keys(value).sort().map(k => [k, canonical(value[k])])) : value;
const same = (a, b) => JSON.stringify(canonical(a)) === JSON.stringify(canonical(b));
const hashObject = value => digest(Buffer.from(JSON.stringify(canonical(value))));
const isHash = value => typeof value === 'string' && /^[A-F0-9]{64}$/.test(value);
const nonempty = value => Array.isArray(value) && value.length > 0;
function requireEvidence(condition, message) {
  if (!condition) throw Error(message);
}
function sourcePath(relative) {
  requireEvidence(typeof relative === 'string' &&
    /^(src|include|third_party\/lha\/ob64)\/[A-Za-z0-9_./-]+\.(c|h)$/.test(relative) &&
    !relative.split('/').some(part => part === '..' || part === '.' || !part),
  'Unsupported source dependency: ' + relative);
  return relative;
}
function confinedFile(root, relative) {
  const base = fs.realpathSync(root), file = path.join(base, relative);
  const resolved = path.relative(base, fs.realpathSync(file));
  requireEvidence(resolved && !path.isAbsolute(resolved) && !resolved.split(path.sep).includes('..'),
    'Evidence path escapes its root: ' + relative);
  return fs.readFileSync(file);
}
function indexed(records) {
  requireEvidence(nonempty(records), 'Missing accepted target census');
  const result = new Map();
  for (const record of records) {
    requireEvidence(typeof record.symbol === 'string' && /^[A-Za-z_][A-Za-z0-9_]*$/.test(record.symbol) &&
      !result.has(record.symbol), 'Missing or duplicate accepted target: ' + record.symbol);
    result.set(record.symbol, record);
  }
  return result;
}
function exactOwners(owners, symbol) {
  requireEvidence(nonempty(owners), 'Missing physical owners: ' + symbol);
  for (const owner of owners) {
    requireEvidence(Number.isSafeInteger(owner.romStart) && owner.romStart >= 0 &&
      Number.isSafeInteger(owner.bytes) && owner.bytes > 0 && owner.romEndExclusive === owner.romStart + owner.bytes &&
      owner.rawBytesExact === true && isHash(owner.linkedSha256) && owner.linkedSha256 === owner.expectedSha256,
    'Missing exact physical owner: ' + symbol);
  }
}
function authenticated(root, relative, descriptor) {
  const bytes = confinedFile(root, relative);
  requireEvidence((descriptor?.path === undefined || descriptor.path === relative) &&
    (descriptor?.bytes === undefined || descriptor.bytes === bytes.length) &&
    digest(bytes) === descriptor?.sha256, 'Changed accepted input: ' + relative);
  return bytes;
}

function readStructuralInputs(root, state, build) {
  const inputs = build.acceptedInputs;
  const phase7Model = new Map();
  requireEvidence(nonempty(inputs.phase7Model), 'Missing Phase 7 model');
  for (const descriptor of inputs.phase7Model) {
    const file = descriptor.path;
    requireEvidence(!phase7Model.has(file), 'Duplicate Phase 7 input: ' + file);
    phase7Model.set(file, authenticated(root, file, descriptor));
  }
  const json = (file, descriptor) => JSON.parse(authenticated(root, 'config/' + file + '.json', descriptor));
  requireEvidence(phase7Model.has('config/overlays/us_rev0.json'), 'Missing US Rev 0 overlay model');
  const overlayConfig = JSON.parse(phase7Model.get('config/overlays/us_rev0.json'));
  const phase7Layout = JSON.parse(authenticated(state.baseline.phase7Output, 'layout.json', build.basePhase7.outputs.layout));
  return {phase7Model, phase7Layout, overlayConfig,
    translationUnitsConfig: json('translation-units', inputs.translationUnitsConfig),
    linkageConfig: json('matching-c-linkage', inputs.linkageConfig),
    compilationGroupConfig: json('matching-c-compilation-groups', inputs.compilationGroupConfig)};
}

// A cut row may contain several TUs and other owners. Keep the entire row
// addressable by physical section, and consume only the individual TU claims.
function indexDataSections(state, build, layout, structural, rom) {
  const {phase7Layout, translationUnitsConfig} = structural;
  const report = JSON.parse(authenticated(state.output, 'phase8.elf-report.json', build.outputs.elfReport));
  const elf = authenticated(state.output, 'phase8.elf', build.outputs.elf);
  const linked = new Map(report.sections.map(s => [s.name, s]));
  const loads = new Map(report.programHeaders.filter(p => p.type === 1).map(p => [p.offset, p]));
  const specs = new Map(translationUnitsConfig.units.map(u => [u.id, u]));
  requireEvidence(specs.size === translationUnitsConfig.units.length, 'Duplicate TU configuration');
  const sections = new Map(), pending = new Set();
  for (const row of layout.owners) {
    if (!row.matchingCDataKind && !row.slices.some(s => s.matchingCDataKind)) continue;
    const original = phase7Layout.owners[row.index], byName = new Map();
    requireEvidence(!sections.has(row.index) && original?.index === row.index &&
      original.primaryId === row.primaryId && original.romStart === row.romStart &&
      original.romEndExclusive === row.romEndExclusive && row.romEndExclusive === row.romStart + row.bytes &&
      row.romStart >= 0 && row.romEndExclusive <= rom.length && row.slices.length === original.slices.length,
    'Invalid physical data row: ' + row.index);
    sections.set(row.index, byName);
    let cursor = row.romStart;
    for (const [sliceIndex, slice] of row.slices.entries()) {
      const {sectionName, romStart, romEndExclusive, vramStart, vramEndExclusive} = slice;
      const bytes = romEndExclusive - romStart, base = original.slices[sliceIndex];
      requireEvidence(!byName.has(sectionName) && romStart === cursor && Number.isSafeInteger(bytes) && bytes > 0 &&
        Object.keys(base).every(key => slice[key] === base[key]), 'Invalid Phase 7 slice: ' + sectionName);
      cursor = romEndExclusive;
      const owner = slice.matchingCDataKind || !row.matchingCDataKind ? slice : row;
      const record = {rowIndex: row.index, sliceIndex, slice, owner, bytes};
      byName.set(sectionName, record);
      if (!owner.matchingCDataKind) continue;
      const section = linked.get(sectionName), load = loads.get(section?.offset);
      requireEvidence(['data', 'rodata'].includes(owner.matchingCDataKind) && owner.inputKind === 'matching-c' &&
        slice.executable === false && vramStart >= 0x80000000 && vramEndExclusive === vramStart + bytes &&
        section?.type === 1 && section.address === vramStart && section.size === bytes &&
        load?.paddr === romStart && load.vaddr === vramStart && load.fileSize === bytes,
      'Invalid TU data placement: ' + sectionName);
      record.sha256 = digest(rom.subarray(romStart, romEndExclusive));
      requireEvidence(digest(elf.subarray(section.offset, section.offset + bytes)) === record.sha256,
        'TU data differs from linked ELF: ' + sectionName);
      pending.add(record);
    }
    requireEvidence(cursor === row.romEndExclusive, 'Incomplete physical data row: ' + row.index);
  }
  return {sections, pending, specs};
}

function readBuildInputs(root, state, fresh, build) {
  const ci = fresh.cInterfaceEvidence;
  requireEvidence(ci?.cInterfaceContract === 2 && isHash(ci.cInterfaceReportSha256) &&
    isHash(ci.cInterfaceReportRawSha256) && ci.cInterfaceReportBytes > 0 &&
    ci.cInterfaceReport === path.join(path.dirname(state.output), 'c-interface-report.json') &&
    ci.cInterfaceFrontend?.path === 'config/c-interface-frontend.json' &&
    ['cInterfaceContract', 'cInterfaceReport', 'cInterfaceReportSha256', 'cInterfaceReportRawSha256',
      'cInterfaceReportBytes', 'cInterfaceFrontend'].every(k => same(ci[k], state[k])), 'Invalid C-interface evidence');
  authenticated(path.dirname(state.output), 'c-interface-report.json',
    {bytes: ci.cInterfaceReportBytes, sha256: ci.cInterfaceReportRawSha256});
  authenticated(root, ci.cInterfaceFrontend.path, ci.cInterfaceFrontend);

  const inputs = build.acceptedInputs;
  const config = JSON.parse(authenticated(root, 'config/compiler-profiles.json', inputs.compilerProfilesConfig));
  const matching = JSON.parse(authenticated(root, 'config/matching-c-targets.json', inputs.phase8Config));
  const profiles = build.compilerProfiles;
  requireEvidence(config.defaultProfile === 'kmc-o2' && config.profile === 'us-rev0' &&
    same(Object.keys(config.profiles).sort(), Object.keys(profiles).sort()) &&
    profiles['kmc-o2']?.sha256 === build.compiler.sha256 &&
    same(profiles['kmc-o2'].compileFlags, build.compiler.compileFlags), 'Invalid default compiler profile');
  for (const [id, p] of Object.entries(profiles)) {
    const spec = config.profiles[id], ido = id === 'ido-5.3-o2-mips2';
    requireEvidence(['kmc-o2', 'kmc-o0', 'ido-5.3-o2-mips2'].includes(id) && p.id === id &&
      p.pipeline === (ido ? 'ido-direct-object' : 'kmc-cc1-as') && p.pipeline === spec.pipeline &&
      p.manifestPath === spec.manifest && isHash(p.manifestSha256) && p.manifestSha256 === spec.manifestSha256 &&
      isHash(p.sha256) && p.sha256 === spec.executableSha256 && same(p.compileFlags, spec.compileFlags) &&
      (ido ? isHash(p.objcopySha256) && p.objcopySha256 === spec.objcopySha256 &&
        p.inputLineEndings === spec.inputLineEndings : p.sha256 === build.compiler.sha256 &&
        p.compileFlags.includes(id === 'kmc-o0' ? '-O0' : '-O2')), 'Invalid compiler profile: ' + id);
  }
  const gnu = inputs.gnuBinutils26;
  const tools = JSON.parse(authenticated(root, 'config/toolchain.json', {path: gnu.manifestPath, sha256: gnu.manifestSha256}));
  const provenance = JSON.parse(authenticated(root, 'config/gnu-binutils-2.6-build.json',
    {path: gnu.buildProvenancePath, sha256: gnu.buildProvenanceSha256}));
  const assembler = {...gnu, id: tools.id, sourceCommit: tools.sourceCommit,
    assemblerExecutableSha256: provenance.outputs[tools.tools.assembler].sha256,
    assemblerFlags: tools.compilerAssemblerFlags};
  requireEvidence(isHash(assembler.assemblerExecutableSha256) && nonempty(assembler.assemblerFlags),
    'Missing accepted assembler identity');

  requireEvidence(same(build.outputs.rom, {bytes: state.rom.bytes, sha256: state.rom.sha256}) &&
    state.rom.path === path.join(state.output, 'phase8.us_rev0.z64'), 'Invalid normalized ROM binding');
  const rom = authenticated(state.output, 'phase8.us_rev0.z64', build.outputs.rom);
  const layout = JSON.parse(authenticated(state.output, 'layout.json', build.outputs.layout));
  const configured = indexed(matching.targets);
  const structural = readStructuralInputs(root, state, build);
  const data = indexDataSections(state, build, layout, structural, rom);
  const physical = new Map(), auxiliaries = new Map();
  for (const row of layout.owners) {
    for (const slice of row.slices) {
      if (slice.executable) physical.set(slice.romStart, {slice, assemblySymbol: row.assemblySymbol, rowIndex: row.index});
    }
  }
  for (const t of layout.phase8MatchingCTargets) {
    const config = configured.get(t.symbol), record = physical.get(t.romStart);
    requireEvidence(config && record && !record.config && record.slice.sectionName === t.sectionName &&
      (!config.ownerSymbol || config.ownerSymbol === record.assemblySymbol), 'Invalid physical identity: ' + t.symbol);
    record.config = config;
  }
  for (const a of layout.phase8AuxiliarySections) {
    const occurrences = a.compilerOccurrences;
    const tableBytes = occurrences?.reduce((sum, o) => sum + o.bytes + (o.paddingBefore?.bytes || 0), 0);
    auxiliaries.set(a.romStart, {symbol: a.symbol, bytes: a.bytes, occurrences: occurrences?.length || 1,
      mixed: tableBytes !== undefined && tableBytes + a.trailingPaddingBytes < a.bytes,
      discarded: a.sourceObjectPrefix?.trailingPaddingBytes || 0});
  }
  return {profiles, assembler, physical, configured, data, structural, auxiliaries, rom};
}

function checkProfile(inputs, target, toolchain, owners) {
  const first = owners[0], record = inputs.physical.get(first.romStart), config = record?.config;
  const {compilerProfile: id = 'kmc-o2'} = target;
  const p = inputs.profiles[id], compiler = toolchain.compiler;
  requireEvidence(config?.symbol === target.symbol && (config.compilationGroup || config.source === target.source) &&
    record.rowIndex === first.rowIndex && record.slice.vramStart === first.vramStart &&
    record.slice.romEndExclusive === first.romEndExclusive && (config.compilerProfile ?? 'kmc-o2') === id &&
    (config.reviewedPhysicalEntryOffset === undefined || config.reviewedPhysicalEntryOffset === true),
  'Unbound matching C target: ' + target.symbol);
  const ido = id === 'ido-5.3-o2-mips2';
  const {profileId = 'kmc-o2', pipeline = id === 'kmc-o2' ? 'kmc-cc1-as' : undefined} = compiler;
  requireEvidence(p && profileId === id && pipeline === p.pipeline &&
    compiler.manifestPath === p.manifestPath && compiler.manifestSha256 === p.manifestSha256 &&
    compiler.executableSha256 === p.sha256 && same(compiler.flags, p.compileFlags) &&
    (ido ? compiler.objcopySha256 === p.objcopySha256 && compiler.inputLineEndings === p.inputLineEndings &&
      toolchain.assembler === null : same(toolchain.assembler, inputs.assembler)),
  'Invalid target compiler identity: ' + target.symbol);
  return config;
}

function dataOwners(inputs, unit, kind, scope) {
  const section = '.' + kind;
  const spec = inputs.data.specs.get(unit.id), owners = unit[kind + 'Owners'] || [];
  const claims = spec?.[kind + 'Owners'] || [];
  requireEvidence(spec?.source === unit.source && claims.length === owners.length,
    'Invalid TU configuration: ' + unit.id + section);
  let offset = 0, first;
  return owners.map((owner, index) => {
    const row = inputs.data.sections.get(owner.rowIndex), record = row?.get(owner.sectionName);
    const claim = claims[index], whole = Number.isInteger(claim);
    requireEvidence(record && (whole ? claim === owner.rowIndex && row.size === 1 :
      claim.rowIndex === owner.rowIndex && claim.sliceIndex === record.sliceIndex) &&
      (owner.sliceIndex === undefined || owner.sliceIndex === record.sliceIndex) &&
      record.owner.translationUnitId === unit.id && record.owner.source === unit.source &&
      record.owner.linkedOwner === 'objects/c/tu/' + unit.id + '.o' &&
      record.owner.matchingCDataKind === kind && owner.tuOffset === offset && owner.bytes === record.bytes &&
      inputs.data.pending.delete(record),
    'Invalid TU data owner: ' + unit.id + section);
    const {slice, bytes, sha256} = record;
    first ??= slice;
    requireEvidence(slice.romStart - offset === first.romStart && slice.vramStart - offset === first.vramStart &&
      slice.placementKind === scope.placementKind && slice.overlayDescriptorId === scope.overlayDescriptorId &&
      slice.loadSlabId === scope.loadSlabId,
    'Inconsistent TU data placement: ' + unit.id + section);
    const result = {section, offset, start: slice.romStart, address: slice.vramStart, size: bytes,
      rowIndex: owner.rowIndex, sectionName: owner.sectionName, sliceIndex: record.sliceIndex,
      overlayDescriptorId: slice.overlayDescriptorId, loadSlabId: slice.loadSlabId, sha256};
    offset += bytes;
    return result;
  });
}

function translationUnits(targets, inputs) {
  const units = new Map(), sources = new Map();
  for (const t of targets) {
    const contract = t.translationUnit;
    if (!contract) continue;
    const {memberIndex, memberCount, tuOffset, isLocalFunction, trailingNativeTextTail, ...shared} = contract;
    let unit = units.get(shared.id);
    if (!unit) {
      requireEvidence(!sources.has(t.source), 'Multiple TUs for producer: ' + t.source);
      sources.set(t.source, shared.id);
      const scope = inputs.physical.get(t.owners[0].romStart).slice;
      unit = {shared, memberCount, members: [], dataOwners: dataOwners(inputs, shared, 'data', scope),
        rodataOwners: dataOwners(inputs, shared, 'rodata', scope)};
      units.set(shared.id, unit);
    }
    const first = unit.members[0];
    requireEvidence(shared.source === t.source && shared.compilerProfile === t.compilerProfile &&
      same(unit.shared, shared) && memberCount === unit.memberCount && Number.isInteger(memberIndex) &&
      memberIndex >= 0 && memberIndex < memberCount && typeof isLocalFunction === 'boolean' &&
      Boolean(trailingNativeTextTail) === (shared.tuTextSection === '.text') &&
      (!first || first.sourceSha256 === t.sourceSha256 && first.sourceClass === t.sourceClass &&
        same(first.dependencies, t.dependencies) && same(first.compilationInput, t.compilationInput)),
    'Inconsistent TU producer: ' + t.symbol);
    unit.members.push(t);
  }
  requireEvidence(inputs.data.pending.size === 0 && inputs.data.specs.size === units.size, 'Incomplete TU data census');
  for (const {shared, members, memberCount} of units.values()) {
    members.sort((a, b) => a.translationUnit.memberIndex - b.translationUnit.memberIndex);
    requireEvidence(members.length === memberCount, 'Missing TU member: ' + shared.id);
    let offset = 0, index = 0;
    for (const [i, t] of members.entries()) {
      const u = t.translationUnit, tail = t.tail;
      requireEvidence(u.memberIndex === i && u.tuOffset === offset && t.functions[0].symbol === t.symbol &&
        t.functions[0].binding === Number(!u.isLocalFunction), 'Invalid TU member: ' + t.symbol);
      let size = 0;
      for (const o of t.owners) {
        const spec = shared.owners[index++];
        requireEvidence(spec?.sectionName === o.sectionName && spec.bytes === o.bytes &&
          spec.tuOffset === offset + size && o.logicalOffset === size, 'Inconsistent TU owner: ' + t.symbol);
        size += o.bytes;
      }
      let cursor = 0;
      for (const f of t.functions) {
        requireEvidence(f.offset === cursor && f.bytes > 0, 'Invalid TU function: ' + f.symbol);
        cursor += f.bytes;
      }
      const padding = i === memberCount - 1 ? shared.trailingZeroBytes : 0;
      requireEvidence(cursor + padding === size && (padding ? tail?.offset === cursor && tail.bytes === padding &&
        tail.fillByte === 0 && tail.sha256 === digest(Buffer.alloc(padding)) : !tail), 'Invalid TU tail: ' + t.symbol);
      offset += size;
    }
    requireEvidence(index === shared.owners.length && offset === shared.bytes, 'Incomplete TU: ' + shared.id);
  }
  return units;
}

function readAcceptedEvidence(root, stateFile) {
  const reportPaths = [stateFile ? path.resolve(stateFile) : path.join(root, 'build/current/state.json')];
  const raw = [fs.readFileSync(reportPaths[0])];
  const state = JSON.parse(raw[0]);
  const version = state.schemaVersion;
  if (stateFile) requireEvidence(version === 7, 'Separate state file requires hash-bound schema 7 evidence');
  for (const [name, field] of [['verification', 'verificationReport'], ['fresh-compilation', 'freshCompilationReport']]) {
    if (version === 7) {
      requireEvidence(typeof state.output === 'string' && path.isAbsolute(state.output) &&
        typeof state[field] === 'string' && path.resolve(state[field]) === path.join(path.resolve(state.output), name + '.json'),
      'Acceptance report is outside its build: ' + field);
      reportPaths.push(state[field]);
      raw.push(confinedFile(state.output, name + '.json'));
    } else {
      reportPaths.push(path.join(root, 'build/current', name + '.json'));
      raw.push(fs.readFileSync(reportPaths.at(-1)));
    }
  }
  const [verification, fresh] = raw.slice(1).map(bytes => JSON.parse(bytes));
  requireEvidence([5, 6, 7].includes(version) && verification.schemaVersion === version && fresh.schemaVersion === version &&
    state.verifiedAt && isHash(state.fingerprint) && digest(raw[1]) === state.verificationSha256 &&
    digest(raw[2]) === state.freshCompilationSha256 && verification.status === 'pass' &&
    verification.verification?.status === 'pass' && fresh.status === 'pass',
  'Missing, changed or unsupported accepted Decomp evidence');
  const linked = indexed(verification.verification.targets), compiled = indexed(fresh.targets);
  requireEvidence(linked.size === compiled.size, 'Fresh/linked target census differs');
  let build, inputs;
  if (version >= 6) {
    requireEvidence(verification.verification.schemaVersion === version &&
      same(state.buildReport, verification.buildReport) && same(state.buildReport, fresh.buildReport) &&
      isHash(state.buildReport?.sha256) && state.buildReport.bytes > 0 &&
      typeof state.output === 'string' && path.isAbsolute(state.output) &&
      isHash(state.rom?.sha256) && state.rom.sha256 === verification.verification.outputs?.rom?.sha256 &&
      state.rom.bytes === verification.verification.outputs.rom.bytes,
    'Acceptance reports refer to different builds');
  }
  if (version === 7) {
    const bytes = confinedFile(state.output, 'build-report.json');
    requireEvidence(bytes.length === state.buildReport.bytes && digest(bytes) === state.buildReport.sha256,
      'Changed accepted build report');
    build = JSON.parse(bytes);
    requireEvidence(state.status === 'verified' && build.schemaVersion === 8 && build.status === 'constructed' &&
      verification.output === '.' && fresh.mode === 'single-isolated-build' && fresh.emptyOutputAtLaunch === true &&
      fresh.inputFingerprint === state.fingerprint && isHash(state.baselineFingerprint) &&
      fresh.baselineFingerprint === state.baselineFingerprint && isHash(fresh.outputSealSha256) &&
      fresh.compilerSha256 === build.compiler?.sha256 && same(fresh.linkerInputs, build.objects?.manifest) &&
      verification.verification.elfRomBinding?.status === 'pass' &&
      verification.verification.elfRomBinding.bytes === state.rom.bytes,
    'Missing isolated-build acceptance binding');
    reportPaths.push(path.join(state.output, 'build-report.json')); raw.push(bytes);
    inputs = readBuildInputs(root, state, fresh, build);
    requireEvidence(inputs.configured.size === compiled.size, 'Configured target census differs');
  }
  const targets = [];
  for (const target of compiled.values()) {
    const match = linked.get(target.symbol);
    requireEvidence(match?.source === target.source && ['PURE_C', 'HYBRID_C'].includes(target.sourceClass) &&
      isHash(target.sourceSha256), 'Missing accepted source binding: ' + target.symbol);
    sourcePath(target.source);
    const dependencies = version === 7 ? match.sourceObjectEvidence?.dependencies : target.dependencies;
    requireEvidence(Array.isArray(dependencies), 'Missing dependency census: ' + target.symbol);
    for (const dependency of dependencies) {
      sourcePath(dependency.path);
      requireEvidence(isHash(dependency.sha256), 'Missing dependency identity: ' + dependency.path);
    }
    let functions, owners, provenance, metadata;
    if (version === 5) {
      requireEvidence(match.linkEvidence?.fullOwnerExact === true, 'Missing exact linked owner: ' + target.symbol);
      functions = target.textContract?.compilerTextFunctions;
      owners = target.textContract?.owners;
    } else {
      requireEvidence(match.rawBytesExact === true && match.differingByteCount === 0 &&
        isHash(match.linkedTargetSha256) && match.linkedTargetSha256 === match.expectedTargetSha256,
      'Missing exact linked target: ' + target.symbol);
      exactOwners(match.owners, target.symbol);
      const descriptor = target.sourceObjectProof, binding = match.sourceObjectEvidence;
      requireEvidence(descriptor?.path === `generated/c/${target.symbol}.source-object-proof.json` &&
        Number.isSafeInteger(descriptor.bytes) && descriptor.bytes > 0 && isHash(descriptor.sha256) &&
        same(descriptor, binding?.proof), 'Missing or inconsistent source-object proof: ' + target.symbol);
      // v6 moves representation contracts out of the compact reports. Read only
      // their explicitly named, hash-bound proof files; never scan the build tree.
      const bytes = confinedFile(state.output, descriptor.path);
      requireEvidence(bytes.length === descriptor.bytes && digest(bytes) === descriptor.sha256,
        'Changed source-object proof: ' + target.symbol);
      const proof = JSON.parse(bytes), identity = proof.target;
      requireEvidence(proof.schemaVersion === 4 && proof.kind === 'ob64-source-to-object-load-evidence' &&
        identity?.symbol === target.symbol && identity.source === target.source && identity.sourceSha256 === target.sourceSha256 &&
        identity.sourceClass === target.sourceClass && identity.sourceClass === binding.sourceClass &&
        identity.sourcePolicyDigest === target.sourcePolicyDigest && identity.sourcePolicyDigest === binding.sourcePolicyDigest &&
        isHash(identity.sourcePolicyDigest) && identity.sectionName === match.sectionName &&
        same(identity.ownerSections, match.owners.map(owner => owner.sectionName)) &&
        same(identity.dependencies, dependencies) && same(identity.dependencies, binding.dependencies) &&
        same(identity.compilationInput, binding.compilationInput) &&
        same(target.compilationInput, {path: target.source, ...identity.compilationInput}) &&
        proof.linkEvidence?.fullOwnerExact === true && proof.assemblyContract?.compilerAssemblyRewritten === false &&
        target.compilerAssemblyRewritten === false && binding.compilerAssemblyRewritten === false,
      'Source-object proof binding differs: ' + target.symbol);
      requireEvidence(hashObject({textContract: proof.textContract, objectEvidence: proof.objectEvidence,
        linkEvidence: proof.linkEvidence}) === match.representationSha256 &&
        hashObject({textContract: proof.textContract, objectEvidence: proof.objectEvidence}) === target.freshRepresentationSha256,
      'Representation identity differs: ' + target.symbol);
      functions = proof.textContract?.compilerTextFunctions;
      owners = match.owners;
      const physicalIdentity = owner => ({sectionName: owner.sectionName, bytes: owner.bytes,
        linkedSha256: owner.linkedSha256, expectedSha256: owner.expectedSha256, rawBytesExact: owner.rawBytesExact});
      requireEvidence(same(proof.finalTarget?.compilerTextFunctions, match.compilerTextFunctions) &&
        same(functions?.map(f => f.symbol), match.compilerTextFunctions?.map(f => f.symbol)) &&
        same(proof.finalTarget?.textOwners, owners.map(physicalIdentity)),
      'Compiler function/owner census differs: ' + target.symbol);
      const compiler = proof.toolchain?.compiler;
      if (inputs) {
        const config = checkProfile(inputs, target, proof.toolchain, owners);
        const {translationUnit, mode, tail} = proof.textContract;
        requireEvidence((mode === 'translation-unit') === Boolean(translationUnit) &&
          config.translationUnit === translationUnit?.id && (!config.compilationGroup ||
            config.compilationGroup === proof.textContract.producer?.id), 'Invalid producer binding: ' + target.symbol);
        if (translationUnit) {
          const contract = proof.textContract.owners;
          requireEvidence(contract.length === owners.length && owners.every((o, i) => {
            const row = contract[i];
            return row.outputSection === o.sectionName && row.logicalOffset === o.logicalOffset &&
              row.romStart === o.romStart && row.vramStart === o.vramStart && row.bytes === o.bytes &&
              row.expectedLinkedSha256 === o.linkedSha256;
          }), 'Invalid TU physical contract: ' + target.symbol);
        }
        metadata = {compilerProfile: config.compilerProfile ?? 'kmc-o2',
          ownerSymbol: config.ownerSymbol ?? target.symbol, reviewedPhysicalEntryOffset: !!config.reviewedPhysicalEntryOffset,
          translationUnit, tail};
      } else {
        requireEvidence(isHash(compiler?.executableSha256) && compiler.executableSha256 === fresh.compilerSha256 &&
          isHash(compiler.manifestSha256) && nonempty(compiler.flags) && same(proof.toolchain.assembler, fresh.toolchain),
        'Missing compiler identity: ' + target.symbol);
      }
      const producer = proof.textContract.producer;
      provenance = {proof: descriptor, compiler, textMode: proof.textContract.mode,
        ...(producer ? {producer: {id: producer.id, mode: producer.mode, source: producer.source, members: producer.members}} : {})};
    }
    requireEvidence(nonempty(functions) && functions.every(f => typeof f.symbol === 'string') && nonempty(owners),
      'Missing compiler function/owner census: ' + target.symbol);
    targets.push({...target, ...metadata, dependencies, functions, owners, provenance,
      linkedTargetSha256: match.linkedTargetSha256});
  }
  const units = inputs ? translationUnits(targets, inputs) : new Map();
  const bySymbol = new Map(targets.map(t => [t.symbol, t]));
  for (const target of targets) {
    const producer = target.provenance?.producer;
    if (!producer) continue;
    requireEvidence(producer.source === target.source && nonempty(producer.members) &&
      producer.members.some(m => m.symbol === target.symbol) && producer.members.every(member => {
        const companion = bySymbol.get(member.symbol);
        return companion?.source === target.source && companion.sourceSha256 === target.sourceSha256 &&
          companion.sourceClass === target.sourceClass && same(companion.dependencies, target.dependencies) &&
          same(companion.provenance?.producer, producer);
      }), 'Incomplete or inconsistent complete producer: ' + target.source);
  }
  const buffers = new Map();
  function readSource(relative, expected) {
    sourcePath(relative);
    requireEvidence(isHash(expected), 'Missing source identity: ' + relative);
    if (!buffers.has(relative)) buffers.set(relative, confinedFile(root, relative));
    const bytes = buffers.get(relative);
    requireEvidence(digest(bytes) === expected, 'Checkout differs from accepted source: ' + relative);
    return bytes;
  }
  function assertStable() {
    for (let i = 0; i < raw.length; i++)
      requireEvidence(fs.readFileSync(reportPaths[i]).equals(raw[i]), 'Decomp verification changed during read');
  }
  assertStable();
  return {state, targets, units, readSource, assertStable, auxiliaries: inputs?.auxiliaries,
    structural: inputs?.structural, dataSections: inputs?.data.sections,
    readAssemblerObject: proof => {
      const descriptor = proof.artifacts?.assemblerObject, tu = proof.objectEvidence.translationUnit;
      requireEvidence(tu?.id === proof.textContract.translationUnit.id &&
        descriptor?.path === 'objects/c/tu/' + tu.id + '.assembler-object.o' &&
        descriptor.sha256 === tu.unsplitObjectSha256 && same(descriptor, proof.objectEvidence.artifacts.unsplitAssemblerObject),
      'Unbound TU assembler object: ' + tu?.id);
      return authenticated(state.output, descriptor.path, descriptor);
    },
    readProof: t => JSON.parse(authenticated(state.output, t.provenance.proof.path, t.provenance.proof)),
    readWord: start => inputs.rom.readUInt32BE(start)};
}
module.exports = {readAcceptedEvidence, sourcePath, digest, same};
