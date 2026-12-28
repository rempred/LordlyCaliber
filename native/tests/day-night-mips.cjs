'use strict';
// Execute Wave A linked stage + world day/night routines with the maximum 16-rule set from AgentCliTests.
const assert = require('node:assert/strict');
const {Mips} = require('./support/mips-interpreter.cjs');
const {readRom, readLayout, symbolAddress, loadOverlay, loadClassAndOverflow} = require('./support/shiftable-rom.cjs');
const [romPath, layoutMode] = process.argv.slice(2);
const expanded = layoutMode === 'expanded';
const rom = readRom(romPath);
const layout = readLayout(romPath);
const cpu = new Mips();
cpu.ram = new Uint8Array(0x800000);
cpu.set('sp', 0x80060000);
loadOverlay(cpu, rom, 7, 0x801ad5a0, 0x101ce0, 0x145210);
cpu.load(0x8019a7a0, rom.subarray(0x79730, 0x87200));
loadClassAndOverflow(cpu, rom, layout);
const stageEntry = symbolAddress(layout, 'stage_update_day_night_class_forms', 0x801db718);
const worldEntry = symbolAddress(layout, 'func_0007e2e4', 0x8019f354);
let enemy = 0x80195560, squads = 0x801971f0;
if (expanded) {
  const capHdr = rom.indexOf('LC07CAPA', 0x2800000);
  assert.ok(capHdr >= 0, 'Missing LC07CAPA header for expanded day/night test');
  enemy = rom.readUInt32BE(capHdr + 24);
  squads = enemy + 0x3800;
}
const player = 0x80193bc0;
const last = expanded ? 255 : 99;
const a = player + 56, b = player + 99 * 56, c = enemy + last * 52;
const setClass = (row, primary, secondary) => {
  cpu.w8(row + 17, primary);
  cpu.w8(row + 18, secondary);
};
const classes = row => [cpu.r8(row + 17), cpu.r8(row + 18)];
let cases = 0;
for (const [mode, hour, day] of [[0, 12, false], [1, 0, true], [2, 5, false], [2, 6, true],
    [2, 17, true], [2, 18, false], [3, 0, true]]) {
  const from = day ? 96 : 95, to = day ? 95 : 96;
  setClass(a, from, from);
  setClass(b, 98, from);
  setClass(c, from, from);
  setClass(enemy + 52, from, from);
  if (expanded) {
    cpu.w8(enemy + 0x3400 + last, 1);
    cpu.w8(enemy + 0x3401, 2);
  }
  cpu.w16(0x80196a2c, hour);
  cpu.set('a0', mode);
  cpu.call(stageEntry);
  assert.deepEqual(classes(a), [to, to]);
  assert.deepEqual(classes(b), [98, to]);
  const enemyForm = mode === 3 ? from : to;
  assert.deepEqual(classes(c), [enemyForm, enemyForm]);
  assert.equal(classes(enemy + 52)[1], expanded ? from : enemyForm);
  cases++;
}
const pool = 0x80190f80;
for (const alive of [true, false]) {
  setClass(a, 42, 42);
  setClass(b, 98, 44);
  for (const row of [a,b]) {
    cpu.w8(row + 19, row === a ? 10 : 15);
    cpu.w16(row + 22, 134);
    cpu.w16(row + 24, alive ? 8 : 0);
    cpu.w8(row + 50, 70);
    cpu.w8(row + 51, 0xff);
  }
  cpu.w8(squads + 29 * 25 + 1, 255);
  cpu.w8(0x801969b8 + 9 * 11 + 1, 255);
  cpu.load(pool + 244, Buffer.alloc(120, 0xff));
  let ranks = 0, recounts = 0;
  cpu.trap(0x8016f11c, m => {
    assert.equal(m.get('a0'), player);
    assert.equal(m.get('a1'), 12);
    m.w16(player + 22, 101);
    m.w16(player + 24, 98);
  });
  cpu.trap(0x8016b0f4, m => {
    assert.equal(m.get('a0'), 0);
    assert.equal(m.get('a1'), 100 + ranks);
    m.set('v0', ranks++ % 4);
  });
  cpu.trap(0x8016b774, () => recounts++);
  cpu.call(worldEntry);
  assert.deepEqual(classes(a), [3,3]);
  assert.deepEqual(classes(b), [98,43]);
  assert.equal(cpu.r8(squads + 29 * 25 + 1), 3);
  assert.equal(cpu.r8(0x801969b8 + 9 * 11 + 1), 1);
  for (const row of [a,b]) {
    assert.equal(cpu.r16(row + 24), alive ? 134 : 0);
    assert.equal(cpu.r8(row + 50), 0);
    assert.equal(cpu.r8(row + 51), 2);
  }
  assert.equal(recounts, 1);
  assert.equal(ranks, 120);
  assert.equal(cpu.r16(pool + 2), 101);
  for (let i = 0; i < 120; ++i) {
    assert.equal(cpu.r16(pool + 4 + i * 2), [0,32,64,101][i % 4]);
    assert.equal(cpu.r8(pool + 244 + i), 0);
  }
  cases++;
}
console.log('PASS', layoutMode, cases, 'Wave A day/night stage and world cleanup cases');
