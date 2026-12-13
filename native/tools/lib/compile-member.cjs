'use strict';
const fs = require('node:fs'), path = require('node:path'), os = require('node:os');
const assert = require('node:assert/strict');
const {execFileSync} = require('node:child_process');
const {sections, compilerFlags, assemblerFlags} = require('./compile-producer.cjs');
const native = path.resolve(__dirname, '../..');
const tools = process.env.LORDLY_N64_TOOLCHAIN || path.join(native, '.local/n64-toolchain');
function build(source, address, size, symbols, section = '.text', tables = []) {
  const cwd = fs.mkdtempSync(path.join(os.tmpdir(), 'lc-wave33-member-'));
  const run = (tool, args) => execFileSync(path.join(tools, tool + '.exe'), args, {cwd, windowsHide:true});
  const write = (file, value) => fs.writeFileSync(path.join(cwd, file), value);
  try {
    write('artwork.h', '#define LC_TEXTURE {0}\n');
    write('source.c', source);
    run('cpp', ['-P','-undef','-nostdinc','-D__mips=3','-D__mips__','-D_MIPSEB','-D__MIPSEB__',
                '-I',path.join(native,'game/accepted/library/include'),'-I',path.join(native,'game/encounters'),'-I','.','source.c','source.i']);
    run('cc1', [...compilerFlags(),'source.i','-o','source.s']);
    run('mips-kmc-elf-as', [...assemblerFlags,'-o','source.o','source.s']);
    const object = fs.readFileSync(path.join(cwd,'source.o'));
    object.writeUInt32BE(4, sections(object)['.text'].header + 32);
    if (tables.length) object.writeUInt32BE(4, sections(object)['.rodata'].header + 32);
    const constants = tables.length ? ' .rodata 0x'+tables[0].address.toString(16)+' : { *(.rodata) }' : '';
    write('source.o', object);
    write('source.ld', Object.entries(symbols).map(([k,v]) => k+' = 0x'+v.toString(16)+';\n').join('') +
          'SECTIONS { '+section+' 0x'+address.toString(16)+' : { *('+section+') }'+constants+' }\n');
    run('mips-kmc-elf-ld', ['-EB','-m','elf32bmip','-T','source.ld','-o','source.elf','source.o']);
    const result = sections(fs.readFileSync(path.join(cwd, 'source.elf')));
    for (const table of tables) {
      const offset = table.address - tables[0].address;
      assert.equal(require('node:crypto').createHash('sha256')
        .update(result['.rodata'].bytes.subarray(offset, offset + table.size)).digest('hex'),
        table.sha256.toLowerCase(), 'C changed shared switch targets');
    }
    const linked = result[section];
    assert.equal(linked.address, address);
    assert(!linked.bytes.subarray(size).some(Boolean), 'C exceeds allocation at ' + address.toString(16));
    const bytes = Buffer.alloc(size);
    linked.bytes.copy(bytes);
    return bytes;
  } finally {
    fs.rmSync(cwd, {recursive:true, force:true});
  }
}

function bindings(g, symbol) {
  const symbols = {...g.bindings};
  for (const [key, values] of Object.entries(g.targetRanges)) if (key !== symbol) symbols[key] = values[0].address;
  for (const [key, values] of Object.entries(g.dataSymbols || {}))
    for (const v of values) symbols[v.symbol] = g.sections[key] + v.offset;
  for (const v of g.bssContract?.staticSymbols || []) symbols[v.symbol] = g.bssContract.staticBaseNumber + v.offset;
  for (const v of g.bssContract?.commonSymbols || []) symbols[v.symbol] = v.vramNumber;
  return symbols;
}
module.exports = {build,bindings};
