'use strict';
// Compile every qualified KMC producer into authenticated ROM replacement
// blocks. No original ROM, upstream build output or prebuilt game code is used.
const fs = require('node:fs'), os = require('node:os'), path = require('node:path'), assert = require('node:assert/strict');
const {digest} = require('./decomp-evidence.cjs');
const {createCompiler, recipeVersion, projectionPolicy} = require('./lib/compile-producer.cjs');

async function compileSources(native, tools, output, sources, bytes, kind, noCache) {
  const compiler = createCompiler(native, tools);
  for (const g of sources) compiler.verify(g);
  const work = path.join(path.dirname(output), 'accepted-' + kind + '-work');
  const useCache = !noCache;
  const cacheDir = path.join(native, '.local/accepted-cache');
  if (useCache) fs.mkdirSync(cacheDir, {recursive: true});
  const cachePath = path.join(cacheDir, kind + '-blocks.json');
  const pinDigest = digest(Buffer.from(JSON.stringify({pins: compiler.pins, recipeVersion, projectionPolicy,
    manifest: digest(bytes)})));
  let priorCache = {};
  if (useCache && fs.existsSync(cachePath)) {
    try {
      const parsed = JSON.parse(fs.readFileSync(cachePath, 'utf8'));
      if (parsed && parsed.pinDigest === pinDigest && parsed.entries) priorCache = parsed.entries;
    } catch (_) { priorCache = {}; }
  }
  const nextCache = {};

  const verifyCachedSource = (g, entry) => {
    if (!Array.isArray(entry) || entry.length !== g.parts.length) return null;
    const result = [];
    for (let i = 0; i < g.parts.length; ++i) {
      const part = g.parts[i], cached = entry[i];
      if (!cached || cached.start !== part.start || cached.address !== part.address || cached.code !== part.code || cached.size !== part.size || typeof cached.hex !== 'string')
        return null;
      const bytes = Buffer.from(cached.hex, 'hex');
      const pad = part.trailingZeroPadding || 0;
      const hashed = pad ? Buffer.concat([bytes, Buffer.alloc(pad)]) : bytes;
      if (bytes.length !== part.size || digest(hashed) !== part.sha256) return null;
      result.push({start: part.start, address: part.address, code: part.code, size: part.size, bytes});
    }
    return result;
  };

  const sourceResults = new Array(sources.length);
  const cpus = os.availableParallelism ? os.availableParallelism() : os.cpus().length;
  const workerCount = Math.max(1, Math.min(sources.length, Math.min(16, Math.max(4, cpus * 2))));
  let nextIndex = 0;

  async function worker(workerId) {
    const dir = path.join(work, 'worker-' + workerId);
    fs.mkdirSync(dir, {recursive: true});
    while (true) {
      const index = nextIndex++;
      if (index >= sources.length) break;
      const g = sources[index];
      const unitKey = digest(Buffer.from(JSON.stringify(g)));
      const verifiedCached = (useCache && priorCache[unitKey]) ? verifyCachedSource(g, priorCache[unitKey]) : null;
      if (verifiedCached) {
        nextCache[unitKey] = priorCache[unitKey];
        sourceResults[index] = verifiedCached;
        continue;
      }
      try {
        const produced = await compiler.compile(g, dir);
        sourceResults[index] = produced;
        if (useCache) {
          nextCache[unitKey] = produced.map(b => ({start: b.start, address: b.address, code: b.code, size: b.size, hex: b.bytes.toString('hex')}));
        }
      } catch (error) {
        nextIndex = sources.length;
        throw Error(g.source + ': ' + error.message + '\n' + (error.stderr || ''));
      }
    }
  }

  await Promise.all(Array.from({length: workerCount}, (_, id) => worker(id)));

  if (useCache) {
    fs.writeFileSync(cachePath + '.tmp', JSON.stringify({pinDigest, entries: nextCache}));
    fs.renameSync(cachePath + '.tmp', cachePath);
  }

  return sourceResults;
}

function writeBlocks(output, manifest, blocks) {
  const header = Buffer.alloc(44); header.write('LCCODE01'); header.writeUInt32BE(blocks.length, 8);
  Buffer.from(manifest.fingerprint, 'hex').copy(header, 12);
  const chunks = [header];
  for (const b of blocks) {
    const h = Buffer.alloc(16); h.writeUInt32BE(b.start); h.writeUInt32BE(b.address, 4); h.writeUInt32BE(b.bytes.length, 8); h.writeUInt32BE(b.code, 12);
    chunks.push(h, b.bytes);
  }
  fs.mkdirSync(path.dirname(output), {recursive: true});
  fs.writeFileSync(output + '.tmp', Buffer.concat(chunks));
  fs.renameSync(output + '.tmp', output);
}

async function build(native, tools, output, sourceFilter, {noCache = false} = {}) {
  const bytes = fs.readFileSync(path.join(native, 'game/accepted/rom-owners.json'));
  const manifest = JSON.parse(bytes);
  const sources = manifest.sources.filter(g => !sourceFilter || sourceFilter(g));
  const sourceResults = await compileSources(native, tools, output, sources, bytes, 'rom', noCache || !!sourceFilter);
  const blocks = [], seen = new Map();
  for (const produced of sourceResults) {
    for (const part of produced) {
      const key = part.start + ':' + part.size;
      if (seen.has(key)) {
        const old = seen.get(key);
        assert.equal(old.address, part.address); assert.equal(old.code, part.code); assert.ok(old.bytes.equals(part.bytes));
      } else {
        const block = {start: part.start, address: part.address, code: part.code, bytes: part.bytes};
        blocks.push(block); seen.set(key, block);
      }
    }
  }

  blocks.sort((a,b) => a.start - b.start || a.bytes.length - b.bytes.length);
  for (let i=0;i<blocks.length;++i) for (let j=i+1;j<blocks.length && blocks[j].start<blocks[i].start+blocks[i].bytes.length;++j) {
    const a=blocks[i],b=blocks[j],offset=b.start-a.start,length=Math.min(b.bytes.length,a.bytes.length-offset);
    assert.equal(a.address+offset,b.address); assert.ok(a.bytes.subarray(offset,offset+length).equals(b.bytes.subarray(0,length)), 'Conflicting accepted allocations');
  }
  writeBlocks(output, manifest, blocks);
  const functions = manifest.counts.kmcFunctions ?? manifest.counts.functions;
  console.log(`Compiled ${sources.length} complete sources / ${blocks.length} exact ROM blocks${sourceFilter ? ' (filtered check)' : ' / ' + functions + ' accepted C functions'}`);
}

if (require.main === module) {
  const args = process.argv.slice(2);
  const noCache = args.includes('--no-cache');
  if (noCache) args.splice(args.indexOf('--no-cache'), 1);
  const index = args.indexOf('--native');
  const native = index >= 0 ? args.splice(index, 2)[1] : args.length === 3 ? args.shift() : path.join(__dirname, '..');
  if (!native || args.length !== 2) throw Error('Use [--native <dir>] <tools> <output> [--no-cache]');
  build(path.resolve(native), path.resolve(args[0]), path.resolve(args[1]), undefined, {noCache}).catch(err => {
    console.error(err);
    process.exitCode = 1;
  });
}
module.exports = {build, compileSources, writeBlocks};
