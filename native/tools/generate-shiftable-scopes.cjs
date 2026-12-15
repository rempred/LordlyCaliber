'use strict';
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {digest} = require('./decomp-evidence.cjs');
const {inputs, native, processAll, fixed, revision, fingerprint, assemble} = require('./lib/shiftable-inputs.cjs');

// Mask non-code without changing byte positions. Accept only a named, top-level
// definition with balanced parameters and braces, present once in this file.
function functionBodies(bytes, functions) {
  const source = bytes.toString('latin1');
  const clean = source.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*|"(?:\\[\s\S]|[^"\\])*"|'(?:\\[\s\S]|[^'\\])*'|^[ \t]*#(?:\\\r?\n|[^\n\\]|\\.)*/gm,
    s => s.replace(/[^\n]/g, ' '));
  const found = new Map(), lines = [0];
  let depth = 0, start, name, startLine;
  const tokens = /[A-Za-z_]\w*|[(){};\n]/g;
  let prior = '', candidate = '', parens = 0;
  for (const {0: token, index} of clean.matchAll(tokens)) {
    if (token === '\n') { lines.push(index + 1); continue; }
    if (token === '{') {
      if (!depth++) {
        name = candidate;
        start = index;
        startLine = lines.length;
      }
    } else if (token === '}') {
      if (!--depth && functions.has(name)) {
        found.set(name, found.has(name) ? null : {start, endExclusive: index + 1, startLine, endLine: lines.length,
          sha256: digest(bytes.subarray(start, index + 1))});
      }
      candidate = '';
    } else if (!depth) {
      if (token === '(' && !parens++) candidate = prior;
      if (token === ')') parens--;
      if (token === ';') candidate = '';
    }
    prior = token;
  }
  return Object.fromEntries([...found].filter(([, span]) => span));
}

function bindings(data) {
  const {model, p8, build, artifact, load} = data;
  const fallback = new Map(Object.entries(model.linkSymbols).map(([name, value]) => [name, Number(value)]));
  function add(name, value) {
    if (name && !fallback.has(name)) {
      assert.ok(Number.isInteger(value), name);
      fallback.set(name, value);
    }
  }
  for (const t of model.targets) {
    add(t.symbol, t.vramStartNumber);
    for (const f of t.compilerTextFunctions) if (f.binding === 'GLOBAL') add(f.symbol, t.vramStartNumber + f.offsetNumber);
    for (const owner of t.textOwners.slice(1)) add(owner.symbol, owner.vramStartNumber);
    add(t.ownerSymbol, t.vramStartNumber);
    add(p8.physicalInterface(t)?.symbol, t.vramStartNumber);
  }
  for (const u of model.translationUnits) {
    for (const kind of ['rodata','data'])
      for (const s of u[kind + 'Symbols'] || []) if (!s.local) add(s.symbol, u[kind + 'VramStart'] + s.offset);
    for (const s of u.bssContract?.commonSymbols || []) add(s.symbol, s.vramNumber);
  }
  for (const row of model.model.rows)
    if (row.part?.name && row.slices.length) add(row.part.name, row.slices[0].vramStart + (row.part.symbolByteOffset || 0));
  const script = load('lib/phase7_conventional').renderLinkerScript(model.model);
  for (const m of script.matchAll(/^\s*([\w.$]+)\s*=\s*(0x[\da-f]+)\s*;/gmi)) add(m[1], Number(m[2]));
  const report = JSON.parse(artifact('phase8.elf-report.json', build.outputs.elfReport.sha256));
  for (const s of report.symbols) if (s.binding === 1 && s.sectionIndex) add(s.name, s.value);
  for (const {g} of data.producers) for (const [name, value] of Object.entries(g.bindings)) add(name, value);
  return Object.fromEntries(fallback);
}

function fixedReferences({build, artifact, target, resolveTargetScope, load}) {
  const {parseElf32BigEndian} = load('lib/phase7_conventional'), {readRelRecords} = load('check_shiftable');
  const refs = new Set(), seen = new Set();
  for (const r of build.targetReplacements) {
    if (resolveTargetScope(target.get(r.symbol)) !== fixed || seen.has(r.sourceObject)) continue;
    seen.add(r.sourceObject);
    const elf = parseElf32BigEndian(artifact(r.sourceObject, r.sourceObjectSha256));
    for (const s of elf.sections.filter(s => s.type === 9 || s.type === 4))
      for (const rel of readRelRecords(elf, s.name)) if (rel.symName && !rel.symSec) refs.add(rel.symName);
  }
  return [...refs].sort();
}

function complement(lo, hi, taken) {
  const gaps = [];
  for (const [a, b] of taken.sort((x, y) => x[0] - y[0])) {
    if (a >= hi || b <= lo) continue;
    if (a > lo) gaps.push([lo, a]);
    lo = b;
  }
  if (lo < hi) gaps.push([lo, hi]);
  return gaps;
}

function physical(data, fallback) {
  const {model, n64, build, artifact, producers} = data;
  const rom = artifact('phase8.us_rev0.z64', build.outputs.rom.sha256);
  const {scopeRetail, unclaimedByScope} = n64.analyzeScopeRetailLayout(model, build);
  const scenario = {'00171ea0':'a','001a2c20':'b','001b2670':'c'};
  const scopes = [];
  const targetForSource = new Map(model.targets.map(t => [t.source, t]));
  for (const [id, meta] of scopeRetail) {
    const units = producers.filter(p => p.scope === id);
    const overlayId = id.startsWith('ovl_') ? Number(id.slice(4)) : null;
    const descriptor = overlayId === null ? null : n64.readOverlayDescriptor(rom, overlayId);
    const bssStart = descriptor?.bssStart ?? meta.vramEnd;
    const bssEnd = descriptor?.bssEnd ?? meta.bssCeiling;
    const boundaries = {};
    for (const [sym, address] of Object.entries(fallback)) {
      const m = /^(?:cold|overlay)_([0-9a-f]+)_(dma_text_start|icache_text_start|icache_data_start|dcache_data_start|dcache_bss_start|bss_start|bss_end)$/.exec(sym);
      if (m && [id.slice(-6), scenario[id.slice(-8)]].includes(m[1])) boundaries[sym] = {kind: m[2], address};
    }
    const claimed = [], storage = [];
    for (const {g} of units) {
      // Compact ancillary entries, split tables, and retained literals are
      // compiler-owned even if the upstream interval analysis lists a gap.
      for (const p of g.parts) if (!p.code) claimed.push([p.start, p.start + p.size]);
    }
    // A static section's terminal padding may itself contain externally
    // addressed storage (D_801FDA1C). Subtract live objects, not padded spans.
    const contracts = model.translationUnits.filter(u => u.bssContract &&
      data.resolveTargetScope(targetForSource.get(u.source)) === id);
    for (const {bssContract: c} of contracts) {
      for (const s of c.staticSymbols || []) {
        const start = c.staticBaseNumber + s.offset;
        storage.push([start, start + s.bytes]);
      }
      for (const s of c.commonSymbols || []) storage.push([s.vramNumber, s.vramNumber + s.bytes]);
    }
    if (id === fixed) {
      const initialized = scopeRetail.get('slab:boot-initialized-data-0003ddc0');
      storage.push([initialized.vramStart, initialized.vramEnd]);
    }
    const unclaimed = (unclaimedByScope.get(id) || []).flatMap(chunk =>
      complement(chunk.romStart, chunk.romEnd, claimed).map(([romStart, end]) =>
        ({romStart, vramStart: chunk.vramStart + romStart - chunk.romStart, bytes: end - romStart})));
    const unownedBss = complement(bssStart, bssEnd, storage).map(([vramStart, end]) => ({vramStart, bytes: end - vramStart}));
    scopes.push({id, overlayId, shiftable: !!units.length && !meta.hasAsmCode, ...meta, bssStart, bssEnd,
      reservationEnd: descriptor?.vramEnd ?? bssEnd, descriptor, vramCeiling: overlayId === 15 ? 0x801ba710 : 0x80243db0,
      coResidentScopes: n64.coResidentScopesFor(id), boundaries, unclaimed, unownedBss});
  }
  return scopes;
}

function slot(parts) {
  if (!parts.length) return null;
  const {start: romStart, address: vramStart} = parts[0];
  let bytes = 0;
  for (const p of parts) {
    if (p.start !== romStart + bytes || p.address !== vramStart + bytes) return null;
    bytes += p.size;
  }
  return {romStart, vramStart, bytes};
}

async function producer(data, p, dir) {
  const {scope, g, assembly, targets} = p, recipe = {};
  const raw = await assemble(dir, assembly);
  await data.compiler.compile(g, dir, recipe);
  const source = data.evidence.readSource(g.sourcePath, g.sourceSha256);
  const aliases = {}, retainedLiteralBinding = [];
  for (const t of targets) {
    const names = [t.ownerSymbol, data.p8.physicalInterface(t)?.symbol];
    for (const name of names) if (name && name !== t.symbol) aliases[name] = {symbol: t.symbol, offset: 0};
    for (const o of t.textOwners.slice(1)) {
      if (!o.symbol || o.symbol === t.symbol) continue;
      const pos = o.vramStartNumber - g.address;
      const fn = raw.symbols.find(s => s.section === '.text' && (s.info & 15) === 2 &&
        s.value <= pos && pos < s.value + s.size);
      if (fn && fn.name !== o.symbol) aliases[o.symbol] = {symbol: fn.name, offset: pos - fn.value};
    }
    if (t.retainedLiteralBinding) retainedLiteralBinding.push({symbol: t.symbol, ...t.retainedLiteralBinding.contract});
  }
  const slots = {};
  for (const section of ['.text','.rodata','.data']) {
    slots[section] = slot(g.parts.filter(p => p.section === section));
    if (slots[section]) slots[section].align = raw.allocated[section]?.align || 1;
  }
  const functions = new Set(raw.symbols.filter(s => (s.info & 15) === 2).map(s => s.name));
  const defs = raw.symbols.filter(s => s.section && (s.info >> 4) === 1);
  const undefinedRefs = [...new Set(raw.relocations.filter(r => r.target === 0).map(r => r.symbol))].sort();
  const sectionRefs = raw.relocations.filter(r => !r.symbol).map(({section, offset, type, target, word}) =>
    [section, offset, type, target, word]);
  const c = g.bssContract;
  const bssContract = {staticBaseNumber: c?.staticBaseNumber ?? null, staticBytes: c?.staticBytes || 0,
    staticSymbols: c?.staticSymbols || [], commonSymbols: (c?.commonSymbols || []).map(s =>
      ({symbol: s.symbol, vram: s.vramNumber, bytes: s.bytes, align: s.align}))};
  return {scope, source: g.sourcePath, sourceSha256: g.sourceSha256, compilerProfile: g.compilerProfile,
    headers: g.headers.map(({path, sha256}) => ({path, sha256})), hasWritableRodata: raw.allocated['.rodata']?.flags === 1,
    slots, bssContract, definedGlobals: defs.map(s => s.name), undefinedRefs, sectionRefs, aliases,
    symbols: raw.symbols.filter(s => s.section && [1,2].includes(s.info & 15) && s.size)
      .map(s => ({name: s.name, section: s.section === 0xfff2 ? 'COMMON' : s.section,
        offset: s.value, size: s.size, binding: s.info >> 4, type: s.info & 15})),
    bindings: g.bindings, retainedLiteralBinding, functionBodies: functionBodies(source, functions),
    hasAuxiliaries: g.parts.some(p => ['switch','auxiliary'].includes(p.kind)) || !!g.projections.length,
    projectedCaller: {...recipe, sections: g.sections, parts: g.parts.map(({section, start, offset, address, size}) =>
      ({section, start, offset, address, size}))}};
}

async function generate() {
  const data = inputs(), fallbackVram = bindings(data), scopes = physical(data, fallbackVram);
  const fixedCallerRefs = fixedReferences(data), overlayGroups = data.n64.loadOverlayGroups();
  await processAll(data, async (p, dir) => { p.record = await producer(data, p, dir); });
  const producers = data.producers.map(p => p.record).sort((a, b) => a.slots['.text'].romStart - b.slots['.text'].romStart);
  // Bind intra-scope references targeting the interior of a defined global .data/.rodata object
  // (for example, D_8019C2C8 at D_8019C2C4 + 4 in ovl_17) so they shift with their owner.
  for (const sc of scopes) {
    if (!sc.shiftable) continue;
    const scProds = producers.filter(p => p.scope === sc.id);
    const defs = new Set(scProds.flatMap(p => [...p.definedGlobals, ...Object.keys(p.aliases)]));
    const dataSyms = [];
    for (const p of scProds) {
      for (const s of p.symbols) {
        if (s.binding !== 1 || !s.size || !['.data', '.rodata'].includes(s.section)) continue;
        const base = p.slots[s.section]?.vramStart;
        if (Number.isInteger(base)) dataSyms.push({p, name: s.name, start: base + s.offset, end: base + s.offset + s.size});
      }
    }
    for (const p of scProds) {
      for (const ref of p.undefinedRefs) {
        if (defs.has(ref) || sc.boundaries[ref]) continue;
        const v = fallbackVram[ref];
        if (!Number.isInteger(v)) continue;
        const hit = dataSyms.find(d => v > d.start && v < d.end);
        if (hit && !(ref in hit.p.aliases)) {
          hit.p.aliases[ref] = {symbol: hit.name, offset: v - hit.start};
          defs.add(ref);
        }
      }
    }
  }
  const reverseCallers = Object.create(null);
  for (const p of producers) for (const ref of p.undefinedRefs) (reverseCallers[ref] ??= []).push(p.source);
  const sum = (list, f) => list.reduce((n, p) => n + f(p), 0);
  const counts = {placements: scopes.length, producerScopes: new Set(data.model.targets.map(data.resolveTargetScope)).size,
    shiftable: scopes.filter(s => s.shiftable).length, groups: overlayGroups.length, producers: producers.length,
    common: sum(producers, p => p.bssContract.commonSymbols.length),
    literals: sum(producers, p => p.retainedLiteralBinding.length), writableRodata: producers.filter(p => p.hasWritableRodata).length,
    functionBodies: sum(producers, p => Object.keys(p.functionBodies).length), fallback: Object.keys(fallbackVram).length,
    reverseCallers: Object.keys(reverseCallers).length, fixedCallerRefs: fixedCallerRefs.length,
    boundaries: sum(scopes, s => Object.keys(s.boundaries).length), unclaimed: sum(scopes, s => s.unclaimed.length),
    unownedBss: sum(scopes, s => s.unownedBss.length)};
  assert.deepEqual(Object.values(counts).slice(0, 7), [50,49,48,11,595,256,13]);
  const result = {schemaVersion: 1, revision, fingerprint, romSha256: data.evidence.state.rom.sha256,
    counts, scopes, overlayGroups, producers, fallbackVram, reverseCallers, fixedCallerRefs};
  const bytes = Buffer.from(JSON.stringify(result) + '\n');
  fs.writeFileSync(path.join(native, 'game/accepted/shiftable-scopes.json'), bytes);
  console.log({...counts, bytes: bytes.length, sha256: digest(bytes)});
}
generate().catch(error => { console.error(error.stack); process.exitCode = 1; });
