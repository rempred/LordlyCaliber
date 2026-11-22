'use strict';
// Run the exported list formatter, ALI renderer and takeover against the same
// records. Observe the digit coordinates submitted to the display list.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const { Mips } = require('../../tests/lib/mips-interpreter.cjs');
const rom = fs.readFileSync(process.argv[2]);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
const feature = require('../game/tools/displays.json').features[1];
const moduleSite = feature.sites.find(site => site.name === 'source-module');
const cpu = new Mips();
const stack = 0x803ffe00, menu = 0x80304000, rows = 0x80308000, graphics = 0x80310000;
const source = rom.readUInt32BE(0x5d354);
const cursor = 0x800e9ba0;
cpu.load(0x801db478, rom.subarray(0x12fbb8, 0x12fdfc));
cpu.load(0x80207380, rom.subarray(0x1584f0, 0x1587dc));
cpu.load(moduleSite.ram, rom.subarray(moduleSite.rom, moduleSite.rom + moduleSite.size));
cpu.w32(0x80187454, source);
cpu.w32(0x80213778, menu);
cpu.set('sp', stack);
cpu.trap(feature.nativeDraw, () => {});

const values = [[42, 30, 50, 50], [58], [33, 34], [], [20], [70], [98]];
const expected = [43, 58, 33, 50, 20, 70, 98];
let member = 1;
for (const [id, squad] of values.entries()) {
  const record = source + 25 * id;
  cpu.w8(record, 7 - id);
  for (const [slot, alignment] of squad.entries()) {
    cpu.w8(record + 2 + slot, member);
    cpu.w8(0x80193bdb + member * 56, alignment);
    member++;
  }
  cpu.w8(record + 6, 99); // same excluded member boundary as retail takeover
}
const sorted = [6, 5, 4, 3, 2, 1, 0];
for (const [index, id] of sorted.entries()) {
  const entry = menu + 96 + index * 12;
  cpu.w8(entry, id);
  cpu.w8(entry + 1, 0x80 | cpu.r8(source + id * 25));
}
function page(mode, start, expectedRows) {
  const state = menu + 1540 + mode * 10;
  cpu.w8(menu + 94, mode);
  cpu.w8(state + 3, start);
  cpu.w32(stack + 244, state);
  cpu.w8(stack + 239, expectedRows.length);
  cpu.set('a0', rows);
  cpu.set('a1', start);
  cpu.set('a2', expectedRows.length);
  cpu.call([0x80207380, 0, 0x8020746c, 0x8020753c][mode]);
  cpu.w32(cursor, graphics);
  let draws = 0;
  expectedRows.forEach((value, index) => {
    if (value === null) return;
    cpu.set('s7', index);
    cpu.w32(stack + 420, rows + index * 8);
    cpu.call(moduleSite.ram + 0x100);
    draws++;
  });
  assert.equal(cpu.r32(cursor), graphics + draws * 248);
  let command = graphics;
  expectedRows.forEach((value, index) => {
    if (value === null) return;
    const template = moduleSite.ram + 0x720 + index * 248;
    assert.equal(cpu.r32(command + 0xdc), cpu.r32(template + 0xdc), 'vertical row');
    assert.equal(cpu.r32(command + 0xc4), ((Math.floor(value / 10) * 192) << 16) + 256);
    assert.equal(cpu.r32(command + 0xe4), (((value % 10) * 192) << 16) + 256);
    command += 248;
  });
}
page(0, 0, [98, 70, 20, 50, 33, 58]);
page(0, 1, [70, 20, 50, 33, 58, 43]);
page(0, 5, [58, 43]);
// The alternate selection list inserts a separator without consuming a unit.
const list = 0x80309000;
cpu.w32(0x800e7a94, list);
for (const [index, tag] of [0x81, 0xfe, 0x87, 0x82].entries())
  cpu.w8(menu + 984 + 8 * index + 4, tag);
[6, 0, 5].forEach((id, index) => cpu.w32(list + 4 * index, id));
page(3, 0, [98, null, 43, 70]);
page(3, 2, [43, 70]);
// Non-player objects have no eligible player takeover value.
cpu.w8(menu + 1527, 7);
cpu.w8(menu + 96 + 7 * 12, 30);
cpu.w8(menu + 97 + 7 * 12, 0x81);
cpu.w8(menu + 94, 2);
cpu.w32(stack + 244, menu + 1560);
cpu.set('a0', rows); cpu.set('a1', 0); cpu.set('a2', 1); cpu.call(0x8020746c);
cpu.w32(cursor, graphics); cpu.set('s7', 0); cpu.w8(stack + 239, 1);
cpu.w32(stack + 420, rows); cpu.call(moduleSite.ram + 0x100);
assert.equal(cpu.r32(cursor), graphics);
// Strongholds share the renderer but their numbered rows identify towns.
cpu.w8(menu + 94, 1); cpu.w32(stack + 244, menu + 1550);
cpu.w8(rows + 5, 0x81); cpu.call(moduleSite.ram + 0x100);
assert.equal(cpu.r32(cursor), graphics);
for (const [id, mean] of expected.entries()) {
  cpu.w8(0x801951ce + 5 * 36, 71);
  for (let roll = 0; roll < 8; roll++) {
    cpu.trap(0x80092a60, m => {
      assert.equal(m.get('s0') & 65535, mean);
      m.set('v0', roll);
    });
    cpu.set('a0', id); cpu.set('a1', 5); cpu.call(0x801db478);
    assert.equal(cpu.get('v0'), Number(Math.abs(mean - 71) + roll >= 31));
  }
}
console.log('Submitted ALI digits, scrolling, selection separators and 56 Bourdeux takeover outcomes passed.');
