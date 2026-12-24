'use strict';
// Behavioral MIPS verification of all 4 MiB migrated built-in tools:
// Reserve XP, Show Luck, Show Alignment, Chaos Frame, and Animation Overrides.
// Executes the actual compiled 4 MiB shiftable code directly in a 4 MiB RAM map.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const { FloatMips: Mips } = require('./float-mips.cjs');

const romPath = process.argv[2];
const layoutPath = process.argv[3];
const mode = process.argv[4] || 'all';
const reserveAmount = Number(process.argv[5] || 25);

const rom = fs.readFileSync(romPath);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
const layout = JSON.parse(fs.readFileSync(layoutPath, 'utf8'));

const symList = (layout.symbols || []).map(r => Array.isArray(r) ? ({
  scope: r[0], unit: r[1], name: r[2], binding: r[3], section: r[4],
  vram: r[7], romOffset: r[8], size: r[9],
}) : r);

const scopeList = (layout.scopes || []).map(row => {
  if (!Array.isArray(row)) return row;
  const b = Buffer.from(row[3], 'hex');
  return {
    id: row[0],
    mode: row[1],
    start: b.readUInt32BE(0),
    romStart: b.readUInt32BE(8),
    romEnd: b.readUInt32BE(12),
  };
});

function findSym(scope, name) {
  const s = symList.find(e => (e.scope === scope || e.scope === 'overflow:arena') && e.name === name);
  return s ? (s.vram >>> 0) : 0;
}

function loadOverflowAndScope(m, scopeId) {
  // Load 4 MiB overflow arena first (always < 0x80400000).
  const ov = layout.overflow;
  if (ov && ov.romStart && ov.romEnd > ov.romStart) {
    assert(ov.ramBase >= 0x80240000 && ov.ramBase < 0x80400000,
           `Overflow must live in 4 MiB RAM, got 0x${ov.ramBase.toString(16)}`);
    assert(ov.ramBase + (ov.romEnd - ov.romStart) + (ov.bssBytes || 0) <= 0x80400000,
           'Overflow + BSS exceeds 4 MiB ceiling');
    m.load(ov.ramBase, rom.subarray(ov.romStart, ov.romEnd));
  }
  const sc = scopeList.find(s => s.id === scopeId);
  if (sc && sc.romEnd > sc.romStart) {
    m.load(sc.start, rom.subarray(sc.romStart, sc.romEnd));
  }
}

function checkNoLegacyCaves() {
  for (const [off, len, fill, name] of [
    [0x27a0000, 0x1000, 0xff, 'OBHS High Attack'],
    [0x27b0000, 0x800, 0xff, 'OBSO Animation Overrides'],
    [0x27c1000, 0x1000, 0xff, 'Legacy Chaos Frame'],
    [0x27c2000, 0x1000, 0xff, 'Legacy Show Luck'],
    [0x27c3000, 0x1000, 0xff, 'Legacy Show Alignment'],
    [0x27c6000, 0x1000, 0xff, 'Legacy Reserve XP'],
  ]) {
    const slice = rom.subarray(off, off + len);
    for (let i = 0; i < slice.length; ++i) {
      assert.equal(slice[i], fill, `${name} legacy 8 MiB cave at 0x${(off + i).toString(16)} was written`);
    }
  }
}

function verifyReserveXp() {
  const fn = findSym('ovl_07', 'lc_distribute_reserve_xp');
  assert(fn > 0 && fn < 0x80400000, `Missing 4 MiB lc_distribute_reserve_xp (0x${fn.toString(16)})`);
  const squadBase = rom.readUInt32BE(0x5d354);
  const playerBase = 0x80193bc0;
  let cases = 0;
  for (const assignedTail of [false, true]) {
    for (const startingXp of [0, 74, 75, 90, 99]) {
      const m = new Mips();
      loadOverflowAndScope(m, 'ovl_07');
      for (let id = 1; id < 100; ++id) {
        const p = playerBase + id * 56;
        m.load(p, new Uint8Array(56).fill(0x31));
        m.w8(p + 17, 5); m.w8(p + 18, 5); m.w8(p + 19, 20);
        m.w16(p + 24, 50); m.w8(p + 51, 0); m.w8(p + 53, startingXp);
      }
      // Excluded cases: leader (4), petrified (5), 0 HP (6), Soldier class 1 (7), lv99 (8), class 0 (9).
      m.w8(playerBase + 4 * 56 + 51, 2);
      m.w8(playerBase + 5 * 56 + 51, 4);
      m.w16(playerBase + 6 * 56 + 24, 0);
      m.w8(playerBase + 7 * 56 + 17, 1);
      m.w8(playerBase + 8 * 56 + 19, 99);
      m.w8(playerBase + 9 * 56 + 17, 0);
      m.w8(playerBase + 10 * 56 + 19, 98);
      // Squad 0 active with member 3 (and invalid member 150).
      m.w8(squadBase + 1, 1);
      m.w8(squadBase + 2, 3);
      m.w8(squadBase + 3, 150);
      if (assignedTail) {
        m.w8(squadBase + 29 * 25 + 1, 1);
        m.w8(squadBase + 29 * 25 + 6, 99);
      }
      const before = m.ram.slice(m.phys(playerBase), m.phys(playerBase) + 100 * 56);
      const growth = [];
      const levelUpSym = findSym('slab:cold-boot-loader-00040e80', 'character_apply_level_up') || 0x8016eba4;
      m.trap(levelUpSym, c => {
        const p = c.get('a0');
        growth.push((p - playerBase) / 56);
        c.w8(p + 19, c.r8(p + 19) + 1);
      });
      m.set('sp', 0x803d0000);
      m.set('a0', reserveAmount);
      m.call(fn);
      assert.equal(m.get('sp'), 0x803d0000);
      const excluded = new Set([0, 3, 4, 5, 6, 7, 8, 9, ...(assignedTail ? [99] : [])]);
      const expected = before.slice();
      const expectedGrowth = [];
      for (let id = 1; id < 100; ++id) {
        if (excluded.has(id)) continue;
        if (startingXp + reserveAmount >= 100) {
          expected[id * 56 + 19]++;
          expected[id * 56 + 53] = 0;
          expectedGrowth.push(id);
        } else {
          expected[id * 56 + 53] = startingXp + reserveAmount;
        }
      }
      assert.deepEqual(m.ram.slice(m.phys(playerBase), m.phys(playerBase) + 5600), expected);
      assert.deepEqual(growth, expectedGrowth);
      cases++;
    }
  }
  return cases;
}

function verifyShowLuck() {
  const fn = findSym('slab:loader-dma-00087200', 'lc_luck_draw');
  assert(fn > 0 && fn < 0x80400000, `Missing 4 MiB lc_luck_draw (0x${fn.toString(16)})`);
  const dl = 0x80270000;
  const member = 0x80350000;
  let cases = 0;
  for (const val of [0, 1, 7, 10, 56, 99, 100, 255]) {
    const m = new Mips();
    loadOverflowAndScope(m, 'slab:loader-dma-00087200');
    m.set('sp', 0x803d0000);
    m.w8(member + 0x28, val);
    m.w32(0x800e9ba0, dl);
    m.set('a0', member);
    m.call(fn);
    assert.equal(m.get('sp'), 0x803d0000);
    assert.equal(m.r32(0x800e9ba0), dl + 31 * 8);
    const pal = m.r32(dl + 1 * 8 + 4);
    const tex = m.r32(dl + 7 * 8 + 4);
    assert(pal >= 0x80000000 && pal < 0x80400000 && (pal & 7) === 0, `Bad 4 MiB pal ptr 0x${pal.toString(16)}`);
    assert(tex >= 0x80000000 && tex < 0x80400000 && (tex & 7) === 0, `Bad 4 MiB tex ptr 0x${tex.toString(16)}`);
    const digits = String(Math.min(val, 100)).padEnd(3, ' ');
    for (let i = 0; i < 3; ++i) {
      const expectedUv = digits[i] === ' ' ? 0x03000000 : (((Number(digits[i]) * 192) << 16) | 256) >>> 0;
      assert.equal(m.r32(dl + (20 + 4 * i) * 8 + 4), expectedUv, `LCK ${val} digit ${i}`);
    }
    cases++;
  }
  return cases;
}

function verifyShowAlignment() {
  const fn = findSym('ovl_09', 'lc_alignment_draw');
  assert(fn > 0 && fn < 0x80400000, `Missing 4 MiB lc_alignment_draw (0x${fn.toString(16)})`);
  const m = new Mips();
  loadOverflowAndScope(m, 'ovl_09');
  const menu = 0x80304000, rows = 0x80308000, dl = 0x80310000, order = 0x80309000;
  const source = rom.readUInt32BE(0x5d354);
  const d80213778 = findSym('ovl_09', 'D_80213778') || 0x80213778;
  m.w32(0x80187454, source);
  m.w32(0x800e7a94, order);
  m.w32(d80213778, menu);
  const values = [[42, 30, 50, 50], [58], [33, 34], [], [20], [70], [98]];
  let member = 1;
  for (const [id, squad] of values.entries()) {
    const rec = source + 25 * id;
    m.w8(rec, 7 - id);
    for (const [slot, ali] of squad.entries()) {
      m.w8(rec + 2 + slot, member);
      m.w8(0x80193bdb + member * 56, ali);
      member++;
    }
    m.w8(rec + 6, 99);
  }
  // Mode 0: 3 rows -> squads 6 (98), 5 (70), 4 (20).
  m.w8(menu + 94, 0);
  for (let i = 0; i < 3; ++i) {
    m.w8(menu + 96 + i * 12, 6 - i);
    m.w8(rows + i * 8 + 4, 0);
    m.w8(rows + i * 8 + 5, 129 + i);
  }
  m.w32(0x800e9ba0, dl);
  m.set('sp', 0x803d0000);
  m.set('a0', rows); m.set('a1', 3); m.set('a2', 0); m.set('a3', menu);
  m.call(fn);
  assert.equal(m.r32(0x800e9ba0), dl + 3 * 31 * 8);
  const pal = m.r32(dl + 1 * 8 + 4);
  const tex = m.r32(dl + 7 * 8 + 4);
  assert(pal >= 0x80000000 && pal < 0x80400000 && (pal & 7) === 0);
  assert(tex >= 0x80000000 && tex < 0x80400000 && (tex & 7) === 0);
  const expectedVals = [98, 70, 20];
  for (let r = 0; r < 3; ++r) {
    const base = dl + r * 31 * 8;
    const v = expectedVals[r];
    assert.equal(m.r32(base + 24 * 8 + 4), ((Math.floor(v / 10) * 192) << 16) + 256);
    assert.equal(m.r32(base + 28 * 8 + 4), (((v % 10) * 192) << 16) + 256);
  }
  // Mode 3 with 0xFE separator: squads [6 (98), sep, 0 (43)].
  m.w8(menu + 94, 3);
  [0x81, 0xfe, 0x82].forEach((tag, idx) => m.w8(menu + 984 + idx * 8 + 4, tag));
  [6, 0].forEach((id, idx) => m.w32(order + idx * 4, id));
  m.w8(rows + 0 * 8 + 5, 129); m.w8(rows + 0 * 8 + 4, 0);
  m.w8(rows + 1 * 8 + 5, 0xfe); m.w8(rows + 1 * 8 + 4, 0);
  m.w8(rows + 2 * 8 + 5, 130); m.w8(rows + 2 * 8 + 4, 0);
  m.w32(0x800e9ba0, dl);
  m.set('a0', rows); m.set('a1', 3); m.set('a2', 0); m.set('a3', menu);
  m.call(fn);
  assert.equal(m.r32(0x800e9ba0), dl + 2 * 31 * 8);
  assert.equal(m.r32(dl + 31 * 8 + 24 * 8 + 4), ((4 * 192) << 16) + 256);
  assert.equal(m.r32(dl + 31 * 8 + 28 * 8 + 4), ((3 * 192) << 16) + 256);
  return 5;
}

function verifyChaosFrame() {
  const fn = findSym('slab:loader-dma-00087200', 'lc_chaos_draw_inline');
  assert(fn > 0 && fn < 0x80400000, `Missing 4 MiB lc_chaos_draw_inline (0x${fn.toString(16)})`);
  const dl = 0x80270000;
  const workspace = 0x801f1550;
  const params = [0x340, 0x200, 0x00e00200, 0x01c00200, 0x02a00200, 0x03800200, 0x04600200, 0x05400200, 0x06200200, 0x07000200];
  let cases = 0;
  for (const val of [0, 1, 9, 50, 99, 100, 255]) {
    const m = new Mips();
    loadOverflowAndScope(m, 'slab:loader-dma-00087200');
    m.set('sp', 0x803d0000);
    m.w32(0x80196af8, workspace);
    m.w32(workspace + 4, 0x80320000);
    m.w32(workspace + 8, 0x80340000);
    m.w8(0x801936a9, val);
    m.w32(0x800e9ba0, dl);
    m.call(fn);
    assert.equal(m.get('sp'), 0x803d0000);
    assert.equal(m.r32(0x800e9ba0), dl + 117 * 8);
    const vtx = m.r32(dl + 4 * 8 + 4);
    const lbl = m.r32(dl + 101 * 8 + 4);
    assert(vtx >= 0x80000000 && vtx < 0x80400000 && (vtx & 7) === 0, `Bad 4 MiB vtx ptr 0x${vtx.toString(16)}`);
    assert(lbl >= 0x80000000 && lbl < 0x80400000 && (lbl & 7) === 0, `Bad 4 MiB label ptr 0x${lbl.toString(16)}`);
    assert.equal(m.r32(dl + 70 * 8 + 4), 0x80320948);
    assert.equal(m.r32(dl + 95 * 8 + 4), 0x80340320);
    const clamped = Math.min(val, 100);
    assert.equal(m.r32(dl + 79 * 8 + 4), params[Math.floor(clamped / 100)]);
    assert.equal(m.r32(dl + 84 * 8 + 4), params[Math.floor(clamped / 10) % 10]);
    assert.equal(m.r32(dl + 89 * 8 + 4), params[clamped % 10]);
    cases++;
  }
  return cases;
}

function verifyAnimOverrides() {
  const fn = findSym('slab:resource-loader-00213b10', 'lc_anim_override');
  assert(fn > 0 && fn < 0x80400000, `Missing 4 MiB lc_anim_override (0x${fn.toString(16)})`);
  const m = new Mips();
  loadOverflowAndScope(m, 'slab:resource-loader-00213b10');
  const actor = 0x80350000;
  m.w32(actor + 0x48, 2); // primary_class_id
  m.w32(actor + 0x4c, 2); // secondary_class_id
  m.w32(actor + 0x7c, 5); // action_id
  m.w32(actor + 0x40, 0); // battle_flags
  m.set('sp', 0x803d0000);
  // Mode 0 -> normalSelector 40.
  m.set('a0', 6); m.set('a1', actor); m.set('a2', 0); m.set('a3', (0 << 8) | 0x28);
  m.call(fn);
  assert.equal(m.get('v0') & 0xff, 40);
  // Mode 2 -> blockedSelector 41.
  m.set('a0', 7); m.set('a1', actor); m.set('a2', 0); m.set('a3', (2 << 8) | 0x28);
  m.call(fn);
  assert.equal(m.get('v0') & 0xff, 41);
  // Unmatched class -> passthrough.
  m.w32(actor + 0x48, 99);
  m.set('a0', 6); m.set('a1', actor); m.set('a2', 0); m.set('a3', (1 << 8) | 0x29);
  m.call(fn);
  assert.equal(m.get('v0'), (1 << 8) | 0x29);
  return 3;
}

checkNoLegacyCaves();
const results = [];
if (mode === 'all' || mode === 'reserve') results.push(`reserve=${verifyReserveXp()}`);
if (mode === 'all' || mode === 'luck') results.push(`luck=${verifyShowLuck()}`);
if (mode === 'all' || mode === 'alignment') results.push(`alignment=${verifyShowAlignment()}`);
if (mode === 'all' || mode === 'chaos') results.push(`chaos=${verifyChaosFrame()}`);
if (mode === 'all' || mode === 'anim') results.push(`anim=${verifyAnimOverrides()}`);
console.log(`PASS four-mib-tools-mips (${results.join(', ')}): zero legacy 8 MiB caves, all pointers and code strictly inside 4 MiB RAM.`);
