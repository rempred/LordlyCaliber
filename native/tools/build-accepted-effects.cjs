'use strict';
// Build-time compilation only: no ROM, Decomp checkout, or downloaded objects.
const fs = require('node:fs'), os = require('node:os'), path = require('node:path'), assert = require('node:assert/strict');
const {execFile} = require('node:child_process');
const {promisify} = require('node:util');
const execFileAsync = promisify(execFile);
const {digest} = require('./decomp-evidence.cjs');

function sections(data) {
  assert.equal(data.subarray(0,7).toString('hex'), '7f454c46010201');
  assert.equal(data.readUInt16BE(18), 8);
  const at = data.readUInt32BE(32), count = data.readUInt16BE(48), stride = data.readUInt16BE(46);
  assert.equal(stride, 40); assert.ok(at + count * stride <= data.length);
  const nameHeader = at + data.readUInt16BE(50) * stride;
  const names = data.subarray(data.readUInt32BE(nameHeader+16), data.readUInt32BE(nameHeader+16)+data.readUInt32BE(nameHeader+20));
  const result = {};
  for (let i=0;i<count;i++) {
    const h=at+i*stride, n=data.readUInt32BE(h), end=names.indexOf(0,n);
    assert.ok(end>=n); const name=names.toString('ascii',n,end);
    const offset=data.readUInt32BE(h+16), size=data.readUInt32BE(h+20), type=data.readUInt32BE(h+4);
    if (type!==8) assert.ok(offset+size<=data.length);
    result[name]={header:h,address:data.readUInt32BE(h+12),size,
      bytes:type===8?Buffer.alloc(0):data.subarray(offset,offset+size)};
  }
  return result;
}

async function build(native, tools, output) {
  const manifest = JSON.parse(fs.readFileSync(path.join(native, 'game/accepted/effect-owners.json')));
  const pins = JSON.parse(fs.readFileSync(path.join(native, 'rebuild/toolchain.json'))).tools;
  for (const [name, hash] of Object.entries(pins))
    assert.equal(digest(fs.readFileSync(path.join(tools, name))).toLowerCase(), hash);

  const work = path.join(path.dirname(output), 'accepted-effects-work');
  fs.mkdirSync(work, {recursive: true});
  const env = {...process.env};
  for (const key of ['C_INCLUDE_PATH','CPLUS_INCLUDE_PATH','OBJC_INCLUDE_PATH','DEPENDENCIES_OUTPUT','SUNPRO_DEPENDENCIES'])
    delete env[key];

  const run = (cwd, tool, args) => execFileAsync(path.join(tools, tool), args,
    {cwd, env, windowsHide: true, timeout: 60000, maxBuffer: 16 * 1024 * 1024});

  const fileHashes = new Map();
  const verifyFile = (file, expectedHash) => {
    let actual = fileHashes.get(file);
    if (actual === undefined) {
      actual = digest(fs.readFileSync(path.join(native, file)));
      fileHashes.set(file, actual);
    }
    assert.equal(actual, expectedHash, 'Changed accepted source: ' + file);
  };

  const sharedIncludes = path.join(native, 'game/accepted/library/include');
  for (const o of manifest.owners) {
    verifyFile(o.source, o.sourceSha256);
    for (const h of o.headers) {
      assert.match(h.name, /^[A-Za-z0-9_/-]+\.h$/);
      assert.equal(h.file, 'game/accepted/library/include/' + h.name);
      verifyFile(h.file, h.sha256);
    }
  }

  const cacheDir = path.join(native, '.local/accepted-cache');
  fs.mkdirSync(cacheDir, {recursive: true});
  const cachePath = path.join(cacheDir, 'effects-blocks.json');
  const pinDigest = digest(Buffer.from(JSON.stringify(pins)));
  let priorCache = {};
  if (fs.existsSync(cachePath)) {
    try {
      const parsed = JSON.parse(fs.readFileSync(cachePath, 'utf8'));
      if (parsed && parsed.pinDigest === pinDigest && parsed.entries) priorCache = parsed.entries;
    } catch (_) { priorCache = {}; }
  }
  const nextCache = {};

  const verifyCachedOwner = (o, entry) => {
    const expectedCount = 1 + (o.tables.length ? 1 : 0);
    if (!Array.isArray(entry) || entry.length !== expectedCount) return null;
    const textBlock = entry[0];
    if (!textBlock || textBlock.start !== o.start || textBlock.address !== o.address || textBlock.code !== 1 || typeof textBlock.hex !== 'string')
      return null;
    const textBytes = Buffer.from(textBlock.hex, 'hex');
    if (textBytes.length !== o.size) return null;
    let extent = 0;
    for (const part of o.parts) {
      if (part.offset !== extent) return null;
      extent += part.size;
      if (digest(textBytes.subarray(part.offset, extent)) !== part.sha256) return null;
    }
    if (extent !== o.size) return null;
    const result = [{start: o.start, address: o.address, code: 1, bytes: textBytes}];
    if (o.tables.length) {
      const table = o.tables[0], tableBlock = entry[1];
      if (!tableBlock || tableBlock.start !== Number(table.romStart) || tableBlock.address !== Number(table.vramStart) || tableBlock.code !== 0 || typeof tableBlock.hex !== 'string')
        return null;
      const tableBytes = Buffer.from(tableBlock.hex, 'hex');
      if (tableBytes.length !== table.bytes || digest(tableBytes) !== table.expectedLinkedSha256) return null;
      result.push({start: tableBlock.start, address: tableBlock.address, code: 0, bytes: tableBytes});
    }
    return result;
  };

  const ownerResults = new Array(manifest.owners.length);
  const cpus = os.availableParallelism ? os.availableParallelism() : os.cpus().length;
  const workerCount = Math.max(1, Math.min(manifest.owners.length, Math.min(16, Math.max(4, cpus * 2))));
  let nextIndex = 0;

  async function worker(workerId) {
    const dir = path.join(work, 'worker-' + workerId);
    fs.mkdirSync(dir, {recursive: true});
    while (true) {
      const index = nextIndex++;
      if (index >= manifest.owners.length) break;
      const o = manifest.owners[index];
      const unitKey = digest(Buffer.from(JSON.stringify(o)));
      const verifiedCached = priorCache[unitKey] ? verifyCachedOwner(o, priorCache[unitKey]) : null;
      if (verifiedCached) {
        nextCache[unitKey] = priorCache[unitKey];
        ownerResults[index] = verifiedCached;
        continue;
      }
      const sourceFile = path.join(native, o.source);
      try {
        await run(dir, 'cpp.exe', ['-P','-undef','-nostdinc','-D__mips=3','-D__mips__','-D_MIPSEB','-D__MIPSEB__',
          '-I-', '-I', sharedIncludes, sourceFile, 'source.i']);
        await run(dir, 'cc1.exe', ['-quiet','-O2','-meb','-mips3','-mgp32','-mfp32','-G','0','-fno-PIC',
          '-mno-abicalls','-fno-builtin','-funsigned-char','source.i','-o','source.s']);
        await run(dir, 'mips-kmc-elf-as.exe', ['-G','0','-mips3','-mabi=32','-force-n64align','-EB','-o','source.o','source.s']);
        const object = fs.readFileSync(path.join(dir, 'source.o')), raw = sections(object);
        object.writeUInt32BE(4, raw['.text'].header + 32); // placement alignment only; no instruction rewriting
        if (o.tables.length && raw['.rodata']) {
          assert.equal(object.readUInt32BE(raw['.rodata'].header + 4), 1);
          object.writeUInt32BE(2, raw['.rodata'].header + 8);
          object.writeUInt32BE(4, raw['.rodata'].header + 32);
        }
        fs.writeFileSync(path.join(dir, 'source-link.o'), object);
        assert.ok(o.tables.length <= 1);
        const table = o.tables[0];
        const rodata = table ? `.rodata ${table.vramStart} : { *(.rodata) }` : '';
        const script = Object.entries(o.bindings).map(([name, value]) => `${name} = 0x${value.toString(16)};`).join('\n') +
          `\nSECTIONS { .text 0x${o.address.toString(16)} : { *(.text) } ${rodata} }\n`;
        fs.writeFileSync(path.join(dir, 'source.ld'), script);
        await run(dir, 'mips-kmc-elf-ld.exe', ['-EB','-m','elf32bmip','-T','source.ld','-o','source.elf','source-link.o']);
        const linked = sections(fs.readFileSync(path.join(dir, 'source.elf'))), text = linked['.text'];
        assert.equal(text.address, o.address); assert.ok(text.size >= o.size);
        assert.ok(text.bytes.subarray(o.size).every(n => n === 0), 'Unexpected text tail');
        let extent = 0;
        for (const part of o.parts) {
          assert.equal(part.offset, extent); extent += part.size;
          assert.equal(digest(text.bytes.subarray(part.offset, extent)), part.sha256, 'Compiled C differs: ' + o.symbol);
        }
        assert.equal(extent, o.size);
        const produced = [{start: o.start, address: o.address, code: 1, bytes: Buffer.from(text.bytes.subarray(0, o.size))}];
        if (table) {
          const data = linked[table.compilerSection]; assert.equal(data.address, Number(table.vramStart));
          assert.ok(data.size >= table.bytes); assert.ok(data.bytes.subarray(table.bytes).every(n => n === 0));
          assert.equal(digest(data.bytes.subarray(0, table.bytes)), table.expectedLinkedSha256);
          produced.push({start: Number(table.romStart), address: data.address, code: 0, bytes: Buffer.from(data.bytes.subarray(0, table.bytes))});
        }
        for (const name of ['.data','.bss','.rdata','.lit4','.lit8',...(table?[]:['.rodata'])])
          assert.ok(!linked[name]?.size, 'Unqualified allocated section: ' + name);
        ownerResults[index] = produced;
        nextCache[unitKey] = produced.map(b => ({start: b.start, address: b.address, code: b.code, hex: b.bytes.toString('hex')}));
      } catch (error) {
        throw Error(o.symbol + ': ' + error.message + '\n' + (error.stderr || ''));
      }
    }
  }

  await Promise.all(Array.from({length: workerCount}, (_, id) => worker(id)));
  const blocks = ownerResults.flat();

  fs.writeFileSync(cachePath + '.tmp', JSON.stringify({pinDigest, entries: nextCache}));
  fs.renameSync(cachePath + '.tmp', cachePath);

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
  console.log(`Compiled ${manifest.owners.length} accepted C owners / ${blocks.length} exact code and table blocks`);
}

if (require.main === module) {
  build(path.resolve(process.argv[2]), path.resolve(process.argv[3]), path.resolve(process.argv[4])).catch(err => {
    console.error(err);
    process.exitCode = 1;
  });
}
module.exports = {build, sections};
