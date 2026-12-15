'use strict';
const fs = require('node:fs'), path = require('node:path'), os = require('node:os');
const assert = require('node:assert/strict');
const {execFileSync, execFile} = require('node:child_process');
const execute = require('node:util').promisify(execFile);
const {readAcceptedEvidence, digest} = require('../decomp-evidence.cjs');
const {sections, symbolRecords, createCompiler, assemblerFlags} = require('./compile-producer.cjs');
const native = path.resolve(__dirname, '../..');
const tools = path.join(native, '.local/n64-toolchain');
const revision = '4a7b150ac4fea2dc79174f8ffa47779d0cdb35b7';
const fingerprint = 'C2FCF979927F2754CA78F4912B31BA1580194827E8E18CF65E289E9E434A201D';
const fixed = 'slab:early-boot-linear';

function inputs() {
  const [flag, dir] = process.argv.slice(2);
  assert.ok(flag === '--decomp' && dir, 'Specify --decomp <read-only checkout>');
  const root = fs.realpathSync(dir);
  assert.equal(execFileSync('git', ['rev-parse', 'HEAD'], {cwd: root, encoding: 'utf8'}).trim(), revision);
  const evidence = readAcceptedEvidence(root), {state} = evidence;
  assert.equal(state.fingerprint, fingerprint);
  const artifact = (file, hash) => {
    const bytes = fs.readFileSync(path.join(state.output, file));
    assert.equal(digest(bytes), hash, 'Changed evidence: ' + file);
    return bytes;
  };
  const build = JSON.parse(artifact('build-report.json', state.buildReport.sha256));
  const load = name => require(path.join(root, 'tools', name));
  const p8 = load('lib/phase8_matching_c'), n64 = load('lib/n64_rom');
  // The active target model decodes compact linkage, including TU member contracts.
  const model = p8.loadPhase8Model(), {resolveTargetScope} = load('check_shiftable');
  const target = new Map(model.targets.map(t => [t.symbol, t]));
  const replacements = new Map(build.targetReplacements.map(r => [r.symbol, r]));
  const {sources} = require('../generate-accepted-owners.cjs').generate(root, native, null, evidence);
  const compiler = createCompiler(native, tools);
  const producers = [];
  for (const g of sources) {
    const targets = g.targets.map(name => target.get(name));
    const scope = resolveTargetScope(targets[0]);
    if (scope === fixed) continue;
    compiler.verify(g);
    assert.equal(g.compilerProfile, 'kmc-o2');
    const r = replacements.get(g.name);
    for (const t of targets) {
      const rep = replacements.get(t.symbol);
      assert.equal(resolveTargetScope(t), scope);
      assert.equal(rep.compilerAssembly, r.compilerAssembly);
      assert.equal(rep.compilerAssemblySha256, r.compilerAssemblySha256);
      assert.equal(rep.sourceSha256, g.sourceSha256);
    }
    producers.push({scope, targets, g, assembly: artifact(r.compilerAssembly, r.compilerAssemblySha256)});
  }
  assert.equal(producers.length, 595);
  assert.equal(new Set(producers.map(p => p.g.sourcePath)).size, 595);
  return {producers, compiler, model, p8, n64, build, artifact, target, resolveTargetScope, evidence, load};
}

function objectFacts(bytes) {
  const raw = sections(bytes), symbols = symbolRecords(raw);
  const names = Object.fromEntries(Object.entries(raw).map(([name, s]) => [s.index, name]));
  const section = i => names[i] || i;
  const allocated = {}, relocations = [];
  for (const [name, s] of Object.entries(raw)) {
    if (['.text','.data','.rodata','.bss'].includes(name)) {
      allocated[name] = {size: s.size, align: s.align, type: s.type, flags: s.flags, sha256: digest(s.bytes)};
    } else if (s.type === 9) {
      assert.equal(s.entrySize, 8);
      const data = raw[section(s.info)];
      for (let i = 0; i < s.size; i += 8) {
        const offset = s.bytes.readUInt32BE(i), info = s.bytes.readUInt32BE(i + 4);
        const sym = symbols[info >>> 8];
        relocations.push({section: section(s.info), offset, type: info & 255, symbol: sym.name,
          target: section(sym.index), value: sym.value, word: data.bytes.readUInt32BE(offset)});
      }
    } else assert.ok(!(s.flags & 2) && s.type !== 4, 'Unexpected section: ' + name);
  }
  const records = symbols.filter(s => s.name && (s.info & 15) !== 4).map(s =>
    ({name: s.name, info: s.info, visibility: s.visibility, section: section(s.index), value: s.value, size: s.size}));
  return {allocated, symbols: records, relocations};
}

const env = {...process.env};
for (const key of ['C_INCLUDE_PATH','CPLUS_INCLUDE_PATH','OBJC_INCLUDE_PATH','DEPENDENCIES_OUTPUT','SUNPRO_DEPENDENCIES'])
  delete env[key];
async function run(dir, tool, args) {
  await execute(path.join(tools, tool + '.exe'), args, {cwd: dir, env, windowsHide: true, timeout: 60000});
}
async function assemble(dir, assembly) {
  fs.writeFileSync(path.join(dir, 'raw.s'), assembly);
  await run(dir, 'mips-kmc-elf-as', [...assemblerFlags, '-o','raw.o','raw.s']);
  await run(dir, 'mips-kmc-elf-objcopy', ['--remove-section=.reginfo','--remove-section=.pdr',
    '--remove-section=.comment','--remove-section=.note','raw.o','clean.o']);
  return objectFacts(fs.readFileSync(path.join(dir, 'clean.o')));
}

async function processAll(data, action) {
  const temp = fs.mkdtempSync(path.join(os.tmpdir(), 'lc-raw-'));
  let next = 0, done = 0;
  const errors = [];
  async function worker(id) {
    const dir = path.join(temp, String(id));
    fs.mkdirSync(dir);
    while (next < data.producers.length) {
      const p = data.producers[next++];
      try {
        await action(p, dir);
        if (++done % 100 === 0) console.log(done + ' producers verified');
      } catch (e) {
        errors.push(p.g.sourcePath + ': ' + e.stack.slice(0, 1800));
        if (errors.length >= 6) break;
      }
      if (errors.length >= 6) break;
    }
  }
  try {
    await Promise.all(Array.from({length: Math.min(12, os.availableParallelism())}, (_, i) => worker(i)));
    if (errors.length) throw Error(errors.join('\n'));
    data.evidence.assertStable();
  } finally {
    fs.rmSync(temp, {recursive: true, force: true, maxRetries: 4});
  }
}
module.exports = {inputs, processAll, assemble, objectFacts, run, native, fixed, revision, fingerprint};
