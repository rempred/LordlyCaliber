'use strict';
// Build-time compilation only: no ROM, Decomp checkout, or downloaded objects.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {compileSources, writeBlocks} = require('./build-accepted-rom.cjs');
const {digest} = require('./decomp-evidence.cjs');

async function build(native, tools, output, {noCache = false} = {}) {
  const read = name => JSON.parse(fs.readFileSync(path.join(native, 'game/accepted', name + '.json')));
  const manifest = read('effect-owners'), rom = read('rom-owners');
  assert.equal(manifest.fingerprint, rom.fingerprint);
  const selected = new Set(manifest.owners.map(o => o.source));
  const groups = rom.sources.filter(g => selected.has(g.source));
  assert.equal(groups.length, selected.size);
  const results = await compileSources(native, tools, output, groups,
    Buffer.from(JSON.stringify([rom.fingerprint, groups])), 'effects', noCache);
  const sources = new Map(groups.map((g, i) => [g.source, {g, parts: results[i]}]));
  const blocks = [];
  for (const o of manifest.owners) {
    const {g, parts} = sources.get(o.source);
    assert.equal(g.sourceSha256, o.sourceSha256);
    const ranges = g.targetRanges[o.symbol];
    assert.equal(ranges.length, o.parts.length);
    let offset = 0;
    const code = o.parts.map((p, i) => {
      assert.equal(p.offset, offset);
      offset += p.size;
      const start = o.start + p.offset, address = o.address + p.offset;
      assert.deepEqual(ranges[i], {start, address, size: p.size});
      const part = parts.find(b => b.code && b.start === start && b.address === address);
      assert.equal(part?.size, p.size);
      assert.equal(digest(part.bytes), p.sha256);
      return part.bytes;
    });
    const bytes = Buffer.concat(code);
    assert.equal(bytes.length, o.size);
    blocks.push({start: o.start, address: o.address, code: 1, bytes});
    for (const t of o.tables) {
      const index = g.parts.findIndex(p => !p.code && p.start === Number(t.romStart) &&
        p.address === Number(t.vramStart) && (!g.tuId || p.symbol === o.symbol));
      const part = parts[index];
      assert.equal(part?.size, t.bytes);
      assert.equal(digest(part.bytes), t.expectedLinkedSha256);
      blocks.push(part);
    }
  }
  writeBlocks(output, manifest, blocks);
  console.log(`Compiled ${groups.length} producers / ${manifest.owners.length} selected regions / ${blocks.length} exact blocks`);
}

if (require.main === module) {
  const args = process.argv.slice(2);
  const noCache = args.includes('--no-cache');
  if (noCache) args.splice(args.indexOf('--no-cache'), 1);
  const index = args.indexOf('--native');
  const native = index >= 0 ? args.splice(index, 2)[1] : args.length === 3 ? args.shift() : path.join(__dirname, '..');
  if (!native || args.length !== 2) throw Error('Use [--native <dir>] <tools> <output> [--no-cache]');
  build(path.resolve(native), path.resolve(args[0]), path.resolve(args[1]), {noCache}).catch(err => {
    console.error(err);
    process.exitCode = 1;
  });
}
module.exports = {build};
