'use strict';
// Read-only audit of native export source selection against accepted Decomp
// evidence. No Decomp tools/builds, ROM writes or source imports are performed.
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const {readAcceptedEvidence} = require('./decomp-evidence.cjs');
const native = path.resolve(__dirname, '..');
const read = file => JSON.parse(fs.readFileSync(file, 'utf8'));
const digest = bytes => crypto.createHash('sha256').update(bytes).digest('hex').toUpperCase();
const game = file => read(path.join(native, 'game', file));
const hex = number => '0x' + number.toString(16).toUpperCase().padStart(8, '0');
function files(directory) {
  return fs.readdirSync(directory, {withFileTypes: true}).flatMap(entry =>
    entry.isDirectory() ? files(path.join(directory, entry.name)) : [path.join(directory, entry.name)]);
}
const relative = file => path.relative(native, file).replaceAll('\\', '/');

// Ignore example text, comments, quoted operands and raw C++ string literals.
// Keep newlines and offsets so each finding points to the original source.
function assemblySites(file) {
  const text = fs.readFileSync(file, 'utf8');
  const code = text.replace(/R"(\w*)\([\s\S]*?\)\1"|\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\[\s\S]|[^"\\])*"|'(?:\\[\s\S]|[^'\\])*'/g,
    token => token.replace(/[^\n]/g, ' '));
  const lines = text.split('\n');
  const calls = /\b(assembleOwner|asm|__asm__?)\b\s*(?:(?:volatile|__volatile__?|goto|inline)\s*)*\(/g;
  const sites = [];
  for (const match of code.matchAll(calls)) {
    const before = code.slice(0, match.index);
    if (match[1] === 'assembleOwner' && /Compiler\s*::\s*$/.test(before)) continue;
    const line = before.split('\n').length;
    sites.push({file: relative(file), line, kind: match[1], text: lines[line - 1].trim()});
  }
  return sites;
}

function highAttackTable() {
  const root = path.join(native, 'game/tools');
  for (const file of ['high-attack-module.s', 'high-attack-references.json', 'high-attack-module.json',
                      'high-attack.json', 'high-attack-references.c', 'high-attack-module.c']) {
    const full = path.join(root, file);
    if (!fs.existsSync(full)) continue;
    let rows;
    if (file.endsWith('.json')) {
      const data = read(full);
      const pairs = Array.isArray(data) ? data : data.references;
      if (!pairs) continue;
      rows = pairs.map(p => ({address: Number(p.address ?? p[0]), expected: Number(p.expected ?? p[1])}));
    } else {
      const text = fs.readFileSync(full, 'utf8');
      const asm = file.endsWith('.s');
      const table = asm ? text.split(/\.org\s+0x940\b/i)[1] : text.replace(/\/\/[^\n]*|\/\*[\s\S]*?\*\//g, '');
      if (!table) continue;
      const pair = asm ? /\.word\s+(0x[\da-f]+)\s*,\s*(0x[\da-f]+)/gi :
        /\{\s*(0x[\da-f]+|\d+)[ul]*\s*,\s*(0x[\da-f]+|\d+)[ul]*\s*\}/gi;
      rows = Array.from(table.matchAll(pair), m => ({address: Number(m[1]), expected: Number(m[2])}));
      if (!asm && !rows.length) continue;
    }
    if (rows.length !== 546 || rows.some(row => !Number.isInteger(row.address) || !Number.isInteger(row.expected)))
      throw Error('High Attack runtime reference census needs review in ' + file + ' (' + rows.length + ' of 546)');
    return rows;
  }
  return [];
}

function main(args) {
  let decomp, stateFile, json = false, requireClean = false, requireWholeOwners = false;
  for (let i = 0; i < args.length; i++) {
    if (args[i] === '--decomp' && args[i + 1]) decomp = path.resolve(args[++i]);
    else if (args[i] === '--state' && args[i + 1]) stateFile = path.resolve(args[++i]);
    else if (args[i] === '--json') json = true;
    else if (args[i] === '--require-clean') requireClean = true;
    else if (args[i] === '--require-whole-owners') requireWholeOwners = true;
    else throw Error('Use --decomp <checkout> [--state <verified state.json>] [--json] [--require-clean | --require-whole-owners]');
  }
  if (!decomp) throw Error('--decomp is required; absence of evidence is not a clean audit');
  const evidence = readAcceptedEvidence(decomp, stateFile), {state} = evidence;
  const accepted = evidence.targets;
  const authenticated = new Set();
  for (const target of accepted) {
    for (const dependency of [{path: target.source, sha256: target.sourceSha256}, ...(target.dependencies || [])]) {
      evidence.readSource(dependency.path, dependency.sha256);
      authenticated.add(dependency.path);
    }
  }
  const checks = [];
  const compiledOwners = new Map(game('accepted/owners.json').owners.map(owner => [owner.start, owner]));
  function compiledSource(start) {
    const owner = compiledOwners.get(start);
    if (!owner || digest(fs.readFileSync(path.join(native, 'game', owner.source))) !== owner.sourceSha256.toUpperCase())
      throw Error('Missing or changed compiled C owner: ' + hex(start));
    const target = accepted.find(t => t.symbol === owner.symbol);
    if (!target || target.sourceClass !== owner.sourceClass || target.sourceSha256.toLowerCase() !== owner.sourceSha256)
      throw Error('Compiled owner disagrees with accepted evidence: ' + hex(start));
    return 'game/' + owner.source;
  }
  function check(name, start, size, selection, consumer, source) {
    if (!Number.isSafeInteger(start) || !Number.isSafeInteger(size) || start < 0 || size <= 0)
      throw Error('Invalid owner range: ' + name);
    const alternatives = accepted.filter(target => target.owners.some(owner =>
      owner.romStart < start + size && owner.romEndExclusive > start)).map(target => ({
        symbol: target.symbol, sourceClass: target.sourceClass, source: target.source,
        owners: target.owners.map(owner => ({start: owner.romStart, bytes: owner.bytes}))
      }));
    checks.push({name, start, size, selection, consumer, source, alternatives,
      gap: selection === 'assembly-owner' && alternatives.length > 0});
  }
  for (const owner of game('promotion/owners.json').owners) {
    const selection = owner.acceptedC ? 'compiled-c-with-bounded-hooks' : owner.cSource ?
      owner.cSourceClass === 'HYBRID_C' ? 'adapted-hybrid-c' : 'adapted-c' : owner.cFragment ? 'c-fragment-with-retained-owner' :
      'assembly-owner';
    check(owner.name, owner.start, owner.size, selection, 'rebuild/promotion_runtime.cpp; rebuild/rebuild_promotion.cpp',
      owner.acceptedC ? compiledSource(owner.start) : owner.cSource ? 'game/promotion/' + owner.cSource :
      'game/promotion/owners.json (generated instruction source)');
  }
  for (const owner of game('encounters/custom-owners/catalog.json').owners)
    check(owner.name, owner.start, owner.size, 'compiled-c-with-bounded-hooks',
      'rebuild/custom_encounters.cpp', compiledSource(owner.start));
  for (const name of ['dispatcher', 'rewards']) {
    const owner = game('encounters/' + name + '.json');
    check(name, owner.start, owner.size, owner.acceptedC ? 'compiled-c-with-bounded-hooks' : 'assembly-owner',
      name === 'dispatcher' ? 'rebuild/scenario_rates.cpp; rebuild/rebuild_pipeline.cpp; rebuild/custom_encounters.cpp' :
        'rebuild/creature_rewards.cpp; rebuild/custom_encounters.cpp', owner.acceptedC ? compiledSource(owner.start) : 'game/encounters/' + name + '.s');
  }
  const effectsHeader = fs.readFileSync(path.join(native, 'engine/consumable_effects.h'), 'utf8');
  const effectsOffset = effectsHeader.match(/romOffset\s*=\s*(0x[0-9a-f]+)/i);
  const effectsSize = effectsHeader.match(/codeSize\s*=\s*(\d+)/);
  if (!effectsOffset || !effectsSize) throw Error('Consumable owner declaration needs audit support');
  const consumableC = game('consumables/effects-c.json');
  if (digest(fs.readFileSync(path.join(native,'game',consumableC.source))) !== consumableC.sourceSha256.toUpperCase())
    throw Error('Changed consumable C adaptation');
  const consumableOriginal=accepted.find(t=>t.symbol==='func_00041098');
  if (!consumableOriginal || consumableOriginal.sourceSha256 !== consumableC.original.sourceSha256)
    throw Error('Consumable C provenance differs from accepted source');
  check('consumable effects', Number(effectsOffset[1]), Number(effectsSize[1]), 'adapted-c',
    'rebuild/rebuild_pipeline.cpp', 'game/consumables/effects.c');
  const dataRules = new Set(['tactics', 'elements', 'weapons', 'soldierPopulation']);
  const acceptedRules = new Set(['recovery', 'fatigue', 'soldierMinimum', 'alignmentCap', 'restHealing',
    'deployment', 'deploymentMenu', 'deploymentMessage', 'resistance']);
  const ruleOwnerStart = {deployment: 0x10d1e8, deploymentMenu: 0x10d2b0, deploymentMessage: 0x120080, resistance: 0x23697c};
  for (const [name, owner] of Object.entries(game('tools/game-rules.json'))) {
    if (name === 'clock') {
      check(name, owner.offset, owner.size, 'adapted-c', 'rebuild/rebuild_pipeline.cpp', 'game/tools/clock.c');
      continue;
    }
    if (name === 'trainingXp') {
      check(name, 0x2190ac, 964, 'adapted-c', 'rebuild/rebuild_pipeline.cpp', 'game/tools/experience.c');
      continue;
    }
    if (name === 'goth') {
      const c = game('tools/goth-owner.json').plain;
      check(name, c.start, c.size + 16, 'adapted-c', 'rebuild/goth_runtime.cpp', 'game/' + c.source);
      continue;
    }
    check(name, owner.offset, owner.size, dataRules.has(name) ? 'data' :
      acceptedRules.has(name) ? 'compiled-c-with-bounded-hooks' :
      name === 'reserve' ? 'new-editor-module' : 'assembly-owner', 'engine/game_rules.cpp; rebuild/rebuild_pipeline.cpp',
      acceptedRules.has(name) ? compiledSource(ruleOwnerStart[name] ?? owner.offset) : 'game/tools/game-rules.json');
  }
  for (const [name, owner] of Object.entries(game('tools/status-effects.json')))
    check(name, owner.offset, owner.size, name === 'statusPoison' ? 'data' :
      ['statusAttributes', 'statusSleep', 'statusParalysis', 'statusWake', 'statusPowerUp', 'statusPowerDown'].includes(name)
        ? 'compiled-c-with-bounded-hooks' : 'assembly-owner',
      'engine/status_rules.cpp; rebuild/rebuild_pipeline.cpp; rebuild/weapon_status.cpp',
      ['statusAttributes', 'statusSleep', 'statusParalysis', 'statusWake', 'statusPowerUp', 'statusPowerDown'].includes(name)
        ? compiledSource(owner.offset) : 'game/tools/status-effects.json');
  for (const owner of game('shops/owners.json').owners)
    check('shop ' + hex(owner.start), owner.start, owner.size,
      'adapted-c', 'rebuild/shop_runtime.cpp',
      owner.start === 0x19be40 ? 'game/shops/stock.c' :
        'game/' + game('shops/consumers.json').owners.find(c => c.start === owner.start).source);

  // Body/equipment policies and marker scanning now replace complete accepted
  // owners. The C constructor handles both original and wide marker records.
  const body = game('art/body-policy-c.json');
  for (const owner of body.owners)
    check('body/equipment ' + owner.id + ' ' + owner.variant, owner.start,
      owner.original.size, 'adapted-c', 'rebuild/body_visual_policy.cpp; rebuild/body_markers.cpp',
      'game/' + owner.source);
  const poseHeader = fs.readFileSync(path.join(native, 'engine/pose_runtime.h'), 'utf8');
  const poseValue = key => Number(poseHeader.match(new RegExp('\\b' + key + ' = (0x[0-9a-f]+|[0-9]+)', 'i'))?.[1]);
  check('16-bit battle pose reader', poseValue('battleTransferOffset'), poseValue('battleTransferSize'),
    'extension-hook', 'rebuild/pose_runtime.cpp', 'game/art/battle-pose-transfer.s');
  check('16-bit battle pose dispatch', poseValue('battleDispatchOffset'), 4,
    'extension-hook', 'rebuild/pose_runtime.cpp', 'engine/pose_runtime.h');

  for (const [header, name, startKey, sizeKey, consumer, selection, sourceOverride] of [
    ['persuasion', 'persuasion table lookup', 'ownerOffset', 'ownerSize', 'rebuild/persuasion.cpp', 'adapted-c', 'game/encounters/persuasion-lookup.c'],
    ['leader_affinity', 'combat leader affinity lookup', 'offset', 'size', 'rebuild/leader_affinity.cpp; rebuild/class_runtime.cpp', 'compiled-c-with-bounded-hooks', null]
  ]) {
    const text = fs.readFileSync(path.join(native, 'engine', header + '.h'), 'utf8');
    const start = text.match(new RegExp('\\b' + startKey + '\\s*=\\s*(0x[0-9a-f]+|[0-9]+)', 'i'));
    const size = text.match(new RegExp('\\b' + sizeKey + '\\s*=\\s*(0x[0-9a-f]+|[0-9]+)', 'i'));
    if (!start || !size) throw Error(name + ' allocation needs audit support');
    check(name, Number(start[1]), Number(size[1]), selection,
      consumer, sourceOverride ?? compiledSource(Number(start[1])));
  }
  // Battle XP (func_002190AC) is compiled from accepted-derived C (experience.c).
  check('battle XP owner', 0x2190ac, 964, 'adapted-c', 'rebuild/rebuild_pipeline.cpp', 'game/tools/experience.c');
  // Small extension entry/return hooks are not C-only either. Keep them
  // separate from the larger behavior adapters, but join every site to C.
  for (const [file, consumer, selection] of [
    ['tools/chaos.json', 'rebuild/chaos_counter.cpp', 'extension-hook'],
    ['tools/high-attack.json', 'rebuild/high_attack.cpp', 'extension-hook'],
    ['art/animation-overrides.json', 'rebuild/animation_overrides.cpp', 'extension-hook']
  ]) for (const site of game(file).sites) {
    if (file === 'tools/chaos.json' && (site.rom ?? site.offset) === 0x23f7c) {
      const c = game('tools/chaos-call.json').active;
      check('Chaos counter task submission', c.start, c.size, 'adapted-c', consumer, 'game/' + c.source);
      continue;
    }
    check(file + ': ' + (site.name || site.label), site.rom ?? site.offset, site.size,
      selection, consumer, 'game/' + file);
  }
  for (const feature of game('tools/displays.json').features)
    for (const site of feature.sites)
      check(feature.name + ': ' + site.name, site.rom, site.size, 'extension-hook',
        'rebuild/display_tools.cpp', 'game/tools/' + site.source);
  for (const owner of game('classes/save-owners.json').pakOwners)
    check(owner.symbol, owner.start, owner.size, 'adapted-c',
      'rebuild/save_runtime.cpp', 'game/classes/' + owner.source);
  for (const owner of game('scenarios/capacity-save-owners.json').owners) {
    if (digest(fs.readFileSync(path.join(native, owner.adaptedSource))) !== owner.adaptedSha256.toUpperCase())
      throw Error('Changed capacity suspend C adaptation: ' + owner.symbol);
    const original = accepted.find(t => t.symbol === owner.symbol);
    if (!original || original.sourceSha256 !== owner.originalSha256)
      throw Error('Capacity suspend C provenance differs from accepted source: ' + owner.symbol);
    check('capacity suspend ' + owner.symbol, owner.start, owner.size, 'adapted-c',
      'rebuild/capacity_runtime.cpp', owner.adaptedSource);
  }
  const embeddedAssembly = [], embeddedByFile = {};
  for (const file of ['capacity-predicates.json', 'capacity-extra.json']) {
    const source = 'game/scenarios/' + file;
    embeddedByFile[file] = 0;
    if (!fs.existsSync(path.join(native, source))) continue;
    for (const site of read(path.join(native, source)).patches) {
      if (!site.source || site.cSource || site.language === 'c') continue;
      embeddedByFile[file]++;
      embeddedAssembly.push({file: source, name: site.name, start: site.hook ?? site.site});
      check(site.name, site.hook ?? site.site, site.expected.length * 4, 'extension-hook',
        'rebuild/capacity_runtime.cpp', source);
    }
  }

  // Explicit census: new assembly files cannot silently inherit an exemption.
  // These are authored hooks/register adapters, display-list data or new editor
  // modules, rather than selectable copies of complete original functions.
  const fragments = new Set(`art/animation-copy.s art/animation-override-bootstrap.s art/animation-override-carriers.s
art/animation-override-entry.s art/animation-override-hook.s art/animation-override-lookup.s
art/animation-override-mode-return.s art/animation-override-return.s classes/description-index.s
encounters/custom-sites.s encounters/dispatcher-hook-0.s encounters/dispatcher-hook-1.s
encounters/dispatcher-hook-2.s encounters/rewards-hook-0.s promotion/class-render-entry.s promotion/class-render-style.s
promotion/equipment-first-class.s scenarios/capacity-battle-fields.s scenarios/capacity-battle-hp.s
scenarios/capacity-battle-type.s tools/alignment-bootstrap.s
tools/alignment-module.s tools/alignment-templates.s tools/chaos-bootstrap.s tools/chaos-continuation.s
tools/chaos-module.s tools/chaos-title-list.s tools/display-hook.s tools/high-attack-bootstrap.s tools/high-attack-continuation.s
tools/high-attack-hooks.s tools/high-attack-module.s tools/luck-bootstrap.s tools/luck-module.s
tools/luck-templates.s tools/reserve-xp.s`.split(/\s+/));
  const whole = new Set(checks.map(row => row.source).filter(value => value.endsWith('.s')).map(value => value.slice(5)));
  const gameFiles = files(path.join(native, 'game'));
  const assembly = gameFiles.filter(file => /\.s$/i.test(file)).map(file => {
    const relative = path.relative(path.join(native, 'game'), file).replaceAll('\\', '/');
    return {file: 'game/' + relative, sha256: digest(fs.readFileSync(file)),
      classification: whole.has(relative) ? 'owner-checked-above' :
        fragments.has(relative) ? 'patch-adapter-or-new-module' : 'unclassified'};
  });
  const sites = [...gameFiles.filter(file => file.endsWith('.c')),
    ...files(path.join(native, 'rebuild')).filter(file => file.endsWith('.cpp'))].flatMap(assemblySites);
  const callSites = sites.filter(site => site.kind === 'assembleOwner');
  const cliCalls = callSites.filter(site => site.file === 'rebuild/user_patches.cpp');
  const editorCalls = callSites.filter(site => site.file !== 'rebuild/user_patches.cpp');
  // Only exact copies of the authenticated Decomp sources are upstream.
  const imported = new Map(accepted.map(t => ['game/accepted/library/' + t.source, t.sourceSha256.toUpperCase()]));
  const inlineAssembly = sites.filter(site => site.kind !== 'assembleOwner').map(site => ({
    ...site, upstream: imported.has(site.file) &&
      imported.get(site.file) === digest(fs.readFileSync(path.join(native, site.file)))
  }));
  const upstreamInline = inlineAssembly.filter(site => site.upstream).length;
  const ledger = {
    assemblyFiles: assembly.length, embeddedRecords: embeddedAssembly.length, embeddedByFile,
    inlineSites: inlineAssembly.length, upstreamInline, editorInline: inlineAssembly.length - upstreamInline,
    editorCalls: editorCalls.length, cliCalls: cliCalls.length
  };
  ledger.editorTotal = ledger.assemblyFiles + ledger.embeddedRecords + ledger.editorInline + ledger.editorCalls;
  evidence.assertStable();
  const gaps = checks.filter(row => row.gap);
  const partialWithC = checks.filter(row => row.selection === 'instruction-patch' && row.alternatives.length);
  const hooksWithC = checks.filter(row => row.selection === 'extension-hook' && row.alternatives.length);
  const unknown = assembly.filter(row => row.classification === 'unclassified');
  const highAttackReferences = highAttackTable();
  const capacityHooks = checks.filter(row => row.selection === 'extension-hook' &&
    row.consumer === 'rebuild/capacity_runtime.cpp');
  const coveredCapacityHooks = capacityHooks.filter(row => row.alternatives.length);
  const deferredGroups = [
    {name: 'Expanded capacity', reason: `${coveredCapacityHooks.length} of ${capacityHooks.length} entry/return hooks overlap accepted C. Compiler-derived settlement data relocations are preserved separately.`},
    {name: 'High Attack and animation overrides', reason: 'Animation overrides share constructor 0021CBC4 and its fixed register/continuation contract.'}
  ];
  const result = {generator: 'native/tools/audit-source-selection.cjs',
    status: gaps.length || unknown.length ? 'gaps-found' : partialWithC.length || hooksWithC.length || ledger.editorTotal ? 'partial-c-migrations-remain' : 'no-catalogued-gaps',
    fingerprint: state.fingerprint, verifiedAt: state.verifiedAt,
    evidence: {pureOwners: accepted.filter(t => t.sourceClass === 'PURE_C').length,
      hybridOwners: accepted.filter(t => t.sourceClass === 'HYBRID_C').length, authenticatedFiles: authenticated.size},
    scope: 'Static source selection and assembly inventory. The Editor total counts files, JSON records, inline sites and assembly calls. Imported Decomp sites and user CLI calls are listed separately.',
    gaps, partialWithC, hooksWithC, checks, assembly, embeddedAssembly, inlineAssembly, callSites,
    editorCalls, cliCalls, ledger, deferredGroups, highAttackReferences, unclassifiedAssembly: unknown};
  if (json) console.log(JSON.stringify(result, null, 2));
  else {
    console.log(`Accepted evidence: ${state.fingerprint.slice(0, 8)}; ${result.evidence.pureOwners} PURE_C / ${result.evidence.hybridOwners} HYBRID_C owners.`);
    console.log(`Whole-owner assembly gaps: ${gaps.length}; assembly files: ${assembly.length}; unclassified: ${unknown.length}.`);
    console.log(`Partial instruction adapters inside accepted C: ${partialWithC.length}. These are not reported as converted.`);
    console.log(`Extension hook sites inside accepted C: ${hooksWithC.length}. These retain assembly ABI bridges.`);
    for (const row of gaps) console.log(`${hex(row.start)} ${row.name}: ${row.alternatives.map(t => t.sourceClass + ' ' + t.symbol).join(', ')} - ${row.consumer}`);
    for (const row of partialWithC) console.log(`Partial ${hex(row.start)} ${row.name}: ${row.alternatives.map(t => t.symbol).join(', ')} - ${row.consumer}`);
    for (const row of unknown) console.error('Unclassified assembly file: ' + row.file);
    console.log('Assembly ledger');
    console.log(`  Game .s files: ${ledger.assemblyFiles} (${unknown.length} unclassified)`);
    const records = Object.entries(embeddedByFile).map(([file, n]) => `${file} ${n}`).join(', ');
    console.log(`  Embedded capacity assembly records: ${ledger.embeddedRecords} (${records})`);
    console.log(`  Inline asm sites: ${ledger.inlineSites} (${ledger.editorInline} Editor, ${upstreamInline} verified Decomp)`);
    console.log(`  assembleOwner calls: ${callSites.length} (${ledger.editorCalls} Editor, ${ledger.cliCalls} user CLI patch.put)`);
    console.log(`  Editor total: ${ledger.editorTotal} | All game sources including upstream: ${ledger.editorTotal + upstreamInline}`);
    console.log('High Attack runtime references: ' + (highAttackReferences.length || 'no table present'));
    console.log(result.scope);
  }
  if (unknown.length || ((requireClean || requireWholeOwners) && gaps.length) ||
      (requireClean && (partialWithC.length || hooksWithC.length || ledger.editorTotal))) process.exitCode = 2;
}
try { main(process.argv.slice(2)); }
catch (error) { console.error(error.message); process.exitCode = 1; }
