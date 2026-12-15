'use strict';
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {compilerFlags} = require('./lib/compile-producer.cjs');
const {inputs, processAll, assemble, run, native} = require('./lib/shiftable-inputs.cjs');

async function verify() {
  const data = inputs();
  const library = path.join(native, 'game/accepted/library');
  let common = 0;
  await processAll(data, async ({g, assembly}, dir) => {
    const expected = await assemble(dir, assembly);
    await run(dir, 'cpp', ['-P','-undef','-nostdinc','-D__mips=3','-D__mips__','-D_MIPSEB','-D__MIPSEB__',
      '-I',path.join(library, 'include'),'-I',library,path.join(native, g.source),'source.i']);
    await run(dir, 'cc1', [...compilerFlags(g.compilerProfile),'source.i','-o','source.s']);
    const actual = await assemble(dir, fs.readFileSync(path.join(dir, 'source.s')));
    // REL carries its addend in the instruction or data word. Compare that
    // word and its resolved symbol identity, independent of string table order.
    assert.deepEqual(actual.allocated, expected.allocated);
    assert.deepEqual(actual.symbols, expected.symbols);
    assert.deepEqual(actual.relocations, expected.relocations);
    assert.equal(actual.allocated['.bss']?.size || 0, g.bssContract?.staticBytes || 0);
    const statics = actual.symbols.filter(s => s.section === '.bss' && (s.info & 15) === 1);
    assert.equal(statics.length, g.bssContract?.staticSymbols.length || 0);
    for (const s of statics) {
      const contract = g.bssContract.staticSymbols.find(c => c.symbol === s.name);
      assert.equal(s.info, 1);
      assert.equal(s.value, contract.offset);
      assert.equal(s.size, contract.bytes);
    }
    const commons = actual.symbols.filter(s => s.section === 0xfff2);
    assert.equal(commons.length, g.bssContract?.commonSymbols.length || 0);
    for (const s of commons) {
      const contract = g.bssContract.commonSymbols.find(c => c.symbol === s.name);
      assert.equal(s.value, contract.align);
      assert.equal(s.size, contract.bytes);
      common++;
    }
  });
  assert.equal(common, 256);
  console.log('595/595 exact raw-object matches, including 256 COMMON contracts.');
}
verify().catch(error => { console.error(error.stack); process.exitCode = 1; });
