'use strict';
// Requalify maintained C without replacing shared owners with retail copies.
const assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path');
const {member, authenticated} = require('./lib/accepted-member.cjs');
const {digest} = require('./decomp-evidence.cjs');
const root = path.resolve(__dirname, '..');
const accepted = require('../game/accepted/rom-owners.json');
const capacity = require('../game/scenarios/capacity/owners.json').owners;
const file = path.join(root, 'game/movement/owners.json');
const catalog = JSON.parse(fs.readFileSync(file));
const headers = new Map(accepted.sources.flatMap(g => g.headers.map(h => [h.path, h])));
const seen = new Set();
for (const o of catalog.owners) {
  const start = o.parts[0].start;
  const {g} = member(accepted, start);
  authenticated(root, g.source, g.sourceSha256);
  o.originalSource = g.source;
  o.originalSha256 = g.sourceSha256;
  for (const part of o.parts) {
    assert(!seen.has(part.start));
    seen.add(part.start);
    const retail = member(accepted, part.start).text[0];
    assert.equal(retail.sha256.toLowerCase(), part.sha256);
    assert.equal(retail.address, part.address);
    assert.equal(retail.size, part.size);
  }
  const shared = capacity.find(c => c.start === start);
  if (shared) {
    assert(o.shared, 'Capacity and movement must use the same C source for ' + o.name);
    o.source = shared.adaptedSource;
    o.bindings = shared.symbols;
    o.headers = shared.headers;
  }
  const text = fs.readFileSync(path.join(root, o.source));
  if (text.includes('game/map_unit.h')) {
    for (const name of ['include/common/types.h', 'include/game/map_unit.h'])
      if (!o.headers.some(h => h.path === name)) o.headers.push(headers.get(name));
  }
  o.headers = o.headers.map(h => {
    const current = headers.get(h.path);
    assert.equal(current?.file, h.file, 'Missing movement header: ' + h.path);
    authenticated(root, current.file, current.sha256);
    return current;
  });
  o.sha256 = digest(text).toLowerCase();
  if (shared) assert.equal(o.sha256, shared.adaptedSha256);
}
for (const address of [0x124520, 0x12469c, 0x124b98, 0x1960a8]) assert(seen.has(address));
assert(!seen.has(0x101ddc), 'Only the bounded movement setup block belongs here');
fs.writeFileSync(file, JSON.stringify(catalog, null, 2) + '\n');
console.log('Qualified %d movement entries.', seen.size);
