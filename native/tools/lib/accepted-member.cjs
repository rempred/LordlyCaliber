'use strict';
// Consumers select physical entries. Only the producer compiler owns TU layout.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {digest} = require('../decomp-evidence.cjs');

const indices = new WeakMap();
function member(catalog, start) {
  for (const g of catalog.sources) {
    for (const [symbol, ranges] of Object.entries(g.targetRanges)) {
      if (ranges[0].start !== start) continue;
      const text = ranges.map(r => {
        const p = g.parts.find(p => p.code && p.start === r.start);
        assert.ok(p && p.address === r.address && p.size === r.size);
        return p;
      });
      const tables = g.parts.filter(p => !p.code && (p.symbol === symbol || (!g.tuId && !p.symbol)));
      const info = g.members?.find(m => m.symbol === symbol);
      return {catalog, g, symbol, ownerSymbol: info?.ownerSymbol || symbol, text, tables, info};
    }
  }
  throw Error('Missing accepted member at ROM 0x' + start.toString(16));
}

function authenticated(native, file, sha256) {
  const bytes = fs.readFileSync(path.join(native, file));
  assert.equal(digest(bytes), sha256.toUpperCase(), 'Changed input: ' + file);
  return bytes;
}

// An extracted member must refer to its TU's storage at the original address.
// Keep the declared type (including array bounds) and drop each initializer.
function externalStorage(text, g) {
  for (const rows of Object.values(g.dataSymbols || {})) {
    for (const row of rows) {
      const scope = row.local ? 'static ' : '';
      const declarator = '((?!extern |static )[\\w *]+?\\b' + row.symbol + '\\b[^;{}=\\n]*?)';
      const definition = new RegExp('^' + scope + declarator + '\\s*=\\s*[^;]*;', 'm');
      assert.ok(definition.test(text), 'Missing TU storage definition: ' + row.symbol);
      text = text.replace(definition, 'extern $1;');
      if (row.local)
        text = text.replace(new RegExp('^static ' + declarator + ';', 'm'), 'extern $1;');
    }
  }
  return text;
}

// A maintained standalone adaptation keeps its own ABI and includes. A merged
// retail producer can have additional functions, tables and private globals.
function adaptation(native, m, prior) {
  const {g, text, tables, symbol} = m;
  authenticated(native, g.source, g.sourceSha256);
  if (!g.tuId) return g;
  const address = text[0].address, sections = {'.text': address};
  const parts = text.map(p => ({...p, offset: p.address - address}));
  for (const p of tables) {
    sections['.rodata'] ??= p.address;
    parts.push({...p, section: '.rodata', offset: p.address - sections['.rodata']});
  }
  if (!indices.has(m.catalog)) {
    const inputs = new Map(), aliases = new Map();
    for (const row of m.catalog.sources) {
      for (const h of row.headers) inputs.set(h.file, h);
      for (const {symbol, ownerSymbol} of row.members || [])
        if (symbol !== ownerSymbol) aliases.set(ownerSymbol, {symbol, address: row.targetRanges[symbol][0].address});
    }
    indices.set(m.catalog, {inputs, aliases});
  }
  const {inputs, aliases} = indices.get(m.catalog);
  const headers = new Map();
  function include(file) {
    if (headers.has(file)) return;
    const spec = inputs.get(file);
    assert.ok(spec, 'Missing adaptation header: ' + file);
    const body = authenticated(native, file, spec.sha256).toString();
    headers.set(file, spec);
    for (const [, name] of body.matchAll(/^\s*#include "([^"]+)"/gm)) {
      const root = 'game/accepted/library/include/' + name;
      include(inputs.has(root) ? root : path.posix.join(path.posix.dirname(file), name));
    }
  }
  for (const h of prior.headers) include(h.file || 'game/' + h.source);
  const bindings = {...(prior.symbols || prior.bindings)};
  // Keep renamed calls under their prototypes. Implicit KMC declarations
  // promote float arguments to double and can change register allocation.
  function typedSource(text) {
    for (const [name, value] of Object.entries(bindings)) {
      const alias = aliases.get(name);
      if (!alias || alias.address !== value || !text.includes(name)) continue;
      text = text.replace(new RegExp('\\b' + name + '\\b', 'g'), alias.symbol);
      bindings[alias.symbol] = value;
    }
    return text;
  }
  return {name: symbol, address, typedSource, source: g.source, sourcePath: g.sourcePath, sourceSha256: g.sourceSha256,
    parts, sections, bindings, headers: [...headers.values()]};
}

function retailOwner(m) {
  const {g, symbol, ownerSymbol, info, text, tables} = m;
  assert.ok(g.tuId && info && text.length === 1);
  const {start, address, size, offset, sha256} = text[0];
  return {start, address, size, symbol, ownerSymbol, source: g.source.slice(5),
    sourceSha256: g.sourceSha256.toLowerCase(), sha256: sha256.toLowerCase(), text,
    tables: tables.map(p => ({...p, sha256: p.sha256.toLowerCase()})),
    producer: {source: g.source, tuId: g.tuId, compilerProfile: g.compilerProfile, address: g.address,
      memberOffset: offset, textSection: g.textSection, proofSha256: info.proofSha256},
    headers: g.headers.map(h => ({name: h.path.replace(/^include\//, ''), source: h.file.slice(5),
      sha256: h.sha256.toLowerCase()})), symbols: g.bindings};
}
module.exports = {member, authenticated, adaptation, retailOwner, externalStorage};
