'use strict';
// Run with node native/tests/tu-producer-compiler.cjs. No ROM or toolchain needed.
const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs'), os = require('node:os'), path = require('node:path');
const {digest} = require('../tools/decomp-evidence.cjs');
const {validateMembers, projectBss, validateAllocated, sourceVerifier, extractBlocks} =
  require('../tools/lib/compile-producer.cjs');

test('a split first member cannot stand in for a missing second member', () => {
  const parts = [0, 4, 8].map(offset => ({code: 1, symbol: offset < 8 ? 'first' : 'second',
    start: 32 + offset, address: 0x80001000 + offset, size: 4, offset}));
  const group = {tuId: 'tu_pair', textSection: '.ob64.tu.tu_pair', textBytes: 12, trailingZeroBytes: 0,
    romBase: 32, address: 0x80001000, memberCount: 2, targets: ['first', 'second'], parts,
    members: [{memberIndex: 0, tuOffset: 0, symbol: 'first'}, {memberIndex: 1, tuOffset: 8, symbol: 'second'}],
    targetRanges: {first: parts.slice(0, 2), second: parts.slice(2)}};
  validateMembers(group);
  group.members.pop();
  assert.throws(() => validateMembers(group), /Missing TU member/);
});

test('COMMON must be aligned at its own address and fully accounted for', () => {
  const spec = {symbol: 'global', vram: '0x80200008', vramNumber: 0x80200008, align: 8, bytes: 20};
  function project(commonSymbols) {
    const record = Buffer.alloc(16);
    record.writeUInt16BE(0xfff2, 14);
    const symbol = {name: 'global', value: 8, info: 0x11, size: 20, index: 0xfff2, visibility: 0, record};
    projectBss(record, {}, [symbol], {commonSymbols});
    return record;
  }
  const valid = project([spec]);
  assert.equal(valid.readUInt16BE(14), 0xfff1);
  assert.equal(valid.readUInt32BE(4), spec.vramNumber);
  assert.throws(() => project([{...spec, vram: '0x80200004', vramNumber: 0x80200004}]), /COMMON placement/);
  assert.throws(() => project([]), /COMMON census/);
});

test('a nonempty unexpected allocated ELF section is rejected', () => {
  const raw = {'.text': {size: 8, flags: 6}, '.extra': {size: 4, flags: 0}};
  const allowed = new Set(['.text']);
  validateAllocated(raw, allowed);
  raw['.extra'].flags = 2;
  assert.throws(() => validateAllocated(raw, allowed), /Unexpected allocated section: \.extra/);
});

test('a changed header SHA-256 fails even when the header was previously checked', t => {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'lc-tu-header-'));
  t.after(() => fs.rmSync(root, {recursive: true}));
  function write(relative, text) {
    const file = 'game/accepted/library/' + relative;
    fs.mkdirSync(path.dirname(path.join(root, file)), {recursive: true});
    fs.writeFileSync(path.join(root, file), text);
    return {path: relative, file, sha256: digest(Buffer.from(text))};
  }
  const source = write('src/pair.c', '#include "pair.h"\n');
  const header = write('include/pair.h', '#define VALUE 5\n');
  const group = {source: source.file, sourcePath: source.path, sourceSha256: source.sha256, headers: [header]};
  const verify = sourceVerifier(root);
  verify(group);
  header.sha256 = digest(Buffer.from('#define VALUE 6\n'));
  assert.throws(() => verify(group), /Changed accepted source: .*pair\.h/);
});

test('an exact payload hash does not permit discarding a nonzero tail', () => {
  function extract(last) {
    const bytes = Buffer.from([10, 20, 0, last]);
    const part = {section: '.rodata', start: 16, address: 32, size: 2, offset: 0, code: 0,
      trailingZeroPadding: 2, sha256: digest(bytes)};
    return extractBlocks({'.rodata': {size: bytes.length, bytes, flags: 2}}, {sections: {'.rodata': 32}, parts: [part]});
  }
  assert.deepEqual(extract(0)[0].bytes, Buffer.from([10, 20]));
  assert.throws(() => extract(1), /Nonzero or invalid tail/);
});
