'use strict';
const romSymbols = require('./support/attack-symbols.cjs');
const { parseLayout, loadScope, loadOverflow, waveAAttackSymbols } = require('./support/linked-layout.cjs');
// Executes compiled MIPS attack scaling and delivery paths directly from the
// exported ROM in isolated RAM. Power and defense providers are trapped
// with distinct sentinel return values so each matrix case proves exact
// offense formula, exact defense formula (PDef vs. MDef), and restoration of
// actor->action_kind.
const fs = require('node:fs'), assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');

const rom = fs.readFileSync(process.argv[2]);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();

const layout = parseLayout(process.argv[2] + '.layout.json');
const sym = a => layout ? layout.sym(a) : a;
const runtimeSyms = waveAAttackSymbols(rom, layout);
assert(runtimeSyms.lc_attack_calculate, 'missing lc_attack_calculate symbol');
assert(runtimeSyms.lc_attack_single_amount, 'missing lc_attack_single_amount symbol');

const m = new FloatMips();
m.ram = new Uint8Array(0x800000);
m.load(0x80070000, rom.subarray(0x400, 0x2f000));
loadScope(m, rom, layout, 'slab:cold-boot-loader-00040e80', 0x8016af80, 0x40e80, 0x66e10);
loadScope(m, rom, layout, 'ovl_10', 0x801ad5a0, 0x1f0a30, 0x213b10);
loadScope(m, rom, layout, 'slab:resource-loader-00213b10', 0x801d0840, 0x213b10, 0x22a280);
loadScope(m, rom, layout, 'slab:resource-loader-0022a280', 0x801e6fb0, 0x22a280, 0x23a3a0);
const cp = 0x5dc80;
const base = rom.readUInt32BE(cp + 24), start = rom.readUInt32BE(cp + 12), end = rom.readUInt32BE(cp + 48);
m.load(base, rom.subarray(start, start + end - base));
loadOverflow(m, rom, layout);

const stack = 0x807ff000;
const source = 0x807d0000, target = source + 0x100, packet = source + 0x400;
m.set('sp', stack);

function call(pc, args) {
  args.slice(0, 4).forEach((v, i) => m.set(['a0', 'a1', 'a2', 'a3'][i], v));
  args.slice(4).forEach((v, i) => m.w32(stack + 16 + i * 4, v));
  m.call(sym(pc), 0x80000100, 200000);
  assert.equal(m.get('sp'), stack);
  return m.get('v0') | 0;
}

// Trap the 3 offense power formulas and 2 defense power formulas with unique
// constants + call logs.
const trace = [];
m.trap(sym(0x801f2484), c => { trace.push('phys_atk'); c.set('v0', 100); });
m.trap(sym(0x801f2af8), c => { trace.push('mag_atk');  c.set('v0', 200); });
m.trap(sym(0x801f28e0), c => { trace.push('dex_atk');  c.set('v0', 300); });
m.trap(sym(0x801f26d4), c => { trace.push('pdef');     c.set('v0', 25);  });
m.trap(sym(0x801f2d10), c => { trace.push('mdef');     c.set('v0', 75);  });

// Neutralize elemental resistance, variation, luck, and event overrides so
// amount == offense - defense cleanly.
m.trap(sym(romSymbols.attack_get_effective_element), c => c.set('v0', 0));
m.trap(sym(0x8016d98c), c => c.set('v0', 0));
m.trap(sym(0x8016f83c), c => c.set('v0', 0));
m.trap(sym(0x8016f644), c => c.set('v0', 0));
m.trap(sym(0x801cd108), c => c.set('v0', 0));
m.trap(sym(0x8016fef4), c => c.set('v0', 0));
m.trap(sym(romSymbols.battle_compute_accuracy_power), c => c.set('v0', 88));
m.trap(sym(romSymbols.battle_roster_lookup_actor), c => c.set('v0', target));

function resetActors(actionId, kind) {
  trace.length = 0;
  for (let i = 0; i < 0x100; i++) { m.w8(source + i, 0); m.w8(target + i, 0); }
  m.w32(source + 0x7c, actionId);
  m.w8(source + 0x78, kind);
  m.w16(source + 0x20, 300);
  m.w16(target + 0x20, 300);
}

// 1. Slash (4): D0 = 0 (Melee), scaling = 2 (Magic INT vs. MDef)
assert.equal(call(romSymbols.attack_get_category, [4]), 0);
resetActors(4, 0);
const slashAmount = call(romSymbols.battle_resolve_single_attack_amount, [source, target, 0, 0, 0]);
assert.equal(slashAmount, 125, 'Slash with Magic scaling should compute 200 - 75 = 125');
assert.deepEqual(trace, ['mag_atk', 'mdef']);
assert.equal(m.r8(source + 0x78), 0, 'Slash action_kind must be restored to 0');

// 2. Shoot (14): D0 = 1 (Ranged), scaling = 3 (Special DEX+VIT vs. PDef)
assert.equal(call(romSymbols.attack_get_category, [14]), 1);
resetActors(14, 1);
const shootAmount = call(romSymbols.battle_resolve_single_attack_amount, [source, target, 0, 0, 0]);
assert.equal(shootAmount, 275, 'Shoot with Special scaling should compute 300 - 25 = 275');
assert.deepEqual(trace, ['dex_atk', 'pdef']);
assert.equal(m.r8(source + 0x78), 1, 'Shoot action_kind must be restored to 1');

// 3. Cleave (5): switched from D0 = 0 to D0 = 1 (Ranged), scaling = 0 (Default -> Physical STR vs. PDef)
assert.equal(call(romSymbols.attack_get_category, [5]), 1);
resetActors(5, 1);
const cleaveAmount = call(romSymbols.battle_resolve_single_attack_amount, [source, target, 0, 0, 0]);
assert.equal(cleaveAmount, 75, 'Ranged Cleave with default scaling should compute 100 - 25 = 75');
assert.deepEqual(trace, ['phys_atk', 'pdef']);
assert.equal(m.r8(source + 0x78), 1, 'Cleave action_kind remains 1');

function runCombinedCalculate(actionId, kind) {
  resetActors(actionId, kind);
  for (let i = 0; i < 240; i++) m.w8(packet + i, 0);
  // AttackPacket layout (battle-state.h):
  // 0: header[9], 9: reserved[3], 12: count, 16: ids[20] (80 bytes -> 96),
  // 96: halfwords[20] (40 bytes -> 136), 136: primary[20] (20 -> 156),
  // 156: bytes[20] (20 -> 176), 176: values[20] (40 -> 216), 216: secondary[20]
  m.w8(packet + 1, 1); // header[1] = 1 (damage)
  m.w32(packet + 12, 1); // count = 1
  m.w32(packet + 16, 1); // ids[0] = 1 (< 20)
  m.w16(packet + 96, 0); // halfwords[0] = 0 -> accuracy average
  m.w8(packet + 156, 0); // bytes[0] = 0 -> single power[0]
  call(runtimeSyms.lc_attack_calculate, [packet, source, 0, 0]);
  return {
    amount: m.r16(packet + 176),
    hitNum: m.r16(packet + 96),
    restoredKind: m.r8(source + 0x78),
  };
}

// 4. Fireball (63): D0 = 3 (Spell), scaling = 1 (Physical STR vs. PDef)
assert.equal(call(romSymbols.attack_get_category, [63]), 3);
const fireball = runCombinedCalculate(63, 3);
assert.equal(fireball.amount, 75, 'Fireball with Physical STR scaling should compute 100 - 25 = 75');
assert.equal(fireball.hitNum, 88, 'Fireball hit numerator should preserve accuracy average');
assert.deepEqual(trace, ['phys_atk', 'pdef']);
assert.equal(fireball.restoredKind, 3, 'Fireball action_kind must be restored to 3');

// 5. Wind Shot (18): D0 = 4 (Special), scaling = 2 (Magic INT vs. MDef)
assert.equal(call(romSymbols.attack_get_category, [18]), 4);
const windShot = runCombinedCalculate(18, 4);
assert.equal(windShot.amount, 125, 'Wind Shot with Magic scaling should compute 200 - 75 = 125');
assert.equal(windShot.hitNum, 88, 'Wind Shot hit numerator should preserve accuracy average');
assert.deepEqual(trace, ['mag_atk', 'mdef']);
assert.equal(windShot.restoredKind, 4, 'Wind Shot action_kind must be restored to 4');

// 6. Duplicated Cleave (159) switched to D0 = 3 (Spell), scaling = 0 (Default -> Magic INT vs. MDef)
assert.equal(call(romSymbols.attack_get_category, [159]), 3);
const spellCleave = runCombinedCalculate(159, 3);
assert.equal(spellCleave.amount, 125, 'Spell Cleave with default Spell scaling should compute 200 - 75 = 125');
assert.deepEqual(trace, ['mag_atk', 'mdef']);
assert.equal(spellCleave.restoredKind, 3);

console.log(JSON.stringify({
  slashMagic: slashAmount,
  shootDex: shootAmount,
  rangedCleavePhys: cleaveAmount,
  fireballPhys: fireball.amount,
  windShotMagic: windShot.amount,
  spellCleaveMagic: spellCleave.amount,
  status: 'PASS',
}));
