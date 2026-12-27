'use strict';
// Behavioral MIPS verification of Track 6 (Graduation Oath, Gifts, Stat Bonuses,
// Starting Squads & 5-Independent-Member "LS" Recruitment):
//   1. Verifies Stock 4 MiB compatibility (overflow < 0x80400000).
//   2. Verifies edited D_80238AA0 option word/weights, D_80239084 rank gifts, and
//      D_802390E4 bonus gifts in slab:loader-dma-0029a4c0.
//   3. Executes compiled func_00248C20 (slab:cold-boot-loader-002447a0) for all 4
//      archetypes and verifies exact edited stat offsets (HP..LUCK).
//   4. Executes compiled func_0024A1E0 -> func_00249A14 on Magnus (400 -> 5-independent-
//      member "LS" template) and Oath Slot 0 Arch 0 (430 -> remapped template),
//      verifying all 5 distinct classes/levels/equipment/cells and Magnus's preserved
//      player-chosen name and element!
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const { FloatMips } = require('./float-mips.cjs');

const catalog = JSON.parse(
  fs.readFileSync(path.join(__dirname, '../game/accepted/shiftable-scopes.json'), 'utf8'));
const fb = catalog.fallbackVram;

const romPath = process.argv[2];
const layoutPath = process.argv[3];
const expectedPath = process.argv[4];

const rom = fs.readFileSync(romPath);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
const layout = JSON.parse(fs.readFileSync(layoutPath, 'utf8'));
const expected = JSON.parse(fs.readFileSync(expectedPath, 'utf8'));

if (layout.overflow && layout.overflow.romEnd > layout.overflow.romStart) {
  assert.ok(layout.overflow.ramBase >= 0x80240000 && layout.overflow.ramBase < 0x80400000,
    `Overflow must live in Stock 4 MiB RAM, got 0x${layout.overflow.ramBase.toString(16)}`);
  assert.ok(layout.overflow.ramBase + (layout.overflow.romEnd - layout.overflow.romStart) +
            (layout.overflow.bssBytes || 0) <= 0x80400000,
    'Overflow + BSS exceeds 4 MiB ceiling');
}

const symMap = new Map();
for (const r of layout.symbols || []) {
  if (Array.isArray(r)) symMap.set(r[2], r[7] >>> 0);
  else if (r && r.name) symMap.set(r.name, r.vram >>> 0);
}
const sym = (name) => symMap.has(name) ? symMap.get(name) : (fb[name] >>> 0);

const scopeMap = new Map();
for (const row of layout.scopes || []) {
  if (Array.isArray(row)) {
    const b = Buffer.from(row[3], 'hex');
    scopeMap.set(row[0], {
      id: row[0], vramStart: b.readUInt32BE(0),
      romStart: b.readUInt32BE(8), romEnd: b.readUInt32BE(12),
    });
  } else if (row && row.id) {
    scopeMap.set(row.id, row);
  }
}

function loadScope(m, id, defVram, defRomStart, defRomEnd) {
  const sc = scopeMap.get(id);
  if (sc && sc.romEnd > sc.romStart) m.load(sc.vramStart, rom.subarray(sc.romStart, sc.romEnd));
  else m.load(defVram, rom.subarray(defRomStart, defRomEnd));
}

function makeMachine(scopeId, defVram, defRomStart, defRomEnd) {
  const m = new FloatMips();
  m.ram = new Uint8Array(0x400000);
  m.load(0x80070c00, rom.subarray(0x1000, 0x2f000));
  loadScope(m, scopeId, defVram, defRomStart, defRomEnd);
  if (layout.overflow && layout.overflow.romEnd > layout.overflow.romStart) {
    m.load(layout.overflow.ramBase, rom.subarray(layout.overflow.romStart, layout.overflow.romEnd));
  }
  return m;
}

let checks = 0;

// 1. Verify D_80238AA0, D_80239084, D_802390E4 inside compiled slab:loader-dma-0029a4c0
{
  const m = makeMachine('slab:loader-dma-0029a4c0', 0x8022d2d0, 0x29a4c0, 0x2a8d20);
  const optAddr = sym('D_80238AA0') || 0x80238aa0;
  const rankAddr = sym('D_80239084') || 0x80239084;
  const bonusAddr = sym('D_802390E4') || 0x802390e4;

  const opt0Bytes = Buffer.from(m.ram.subarray(m.phys(optAddr), m.phys(optAddr) + 36));
  const nul = opt0Bytes.indexOf(0);
  const opt0Text = opt0Bytes.subarray(0, nul >= 0 ? nul : 36).toString('ascii');
  assert.equal(opt0Text, expected.option0Text, 'D_80238AA0[0].text mismatch');
  for (let k = 0; k < 5; k++) {
    assert.equal(m.r8(optAddr + 36 + k), expected.option0Scores[k], `D_80238AA0[0].scores[${k}] mismatch`);
  }
  assert.equal(m.r16(rankAddr), expected.rankGift00, 'D_80239084[0][0] mismatch');
  assert.equal(m.r16(bonusAddr), expected.bonusGift00, 'D_802390E4[0][0] mismatch');
  checks += 4;
}

// 2. Execute compiled func_00248C20 (stat bonuses)
{
  const m = makeMachine('slab:cold-boot-loader-002447a0', 0x801d0840, 0x2447a0, 0x24c640);
  const fnStats = sym('func_00248C20');
  assert.ok(fnStats && fnStats < 0x80400000);
  let activeArch = 0;
  m.trap(sym('func_0004890C'), c => c.set('v0', activeArch));
  // Stub func_00248A3C(double scale) -> return -scale so (func_00248A3C(scale) + scale) == 0.0!
  m.trap(sym('func_00248A3C'), c => {
    c.setDouble(0, -c.double(12));
  });

  const ch = 0x80300000;
  for (let arch = 0; arch < 4; arch++) {
    activeArch = arch;
    m.r.fill(0);
    m.ram.fill(0, m.phys(ch), m.phys(ch) + 64);
    m.w8(ch + 0x11, 5); // primary_class_id = 5 (Fighter)
    m.w16(ch + 0x16, 100); m.w16(ch + 0x18, 100); // max_hp (+0x16), hp (+0x18)
    for (let s = 0; s < 6; s++) m.w16(ch + 0x1c + s * 2, 50); // STR..DEX
    m.w8(ch + 0x28, 50); // LUCK
    m.set('sp', 0x803df000);
    m.set('a0', ch);
    m.call(fnStats);
    const row = expected.statOffsets[arch];
    assert.equal(m.r16(ch + 0x16), 100 + row[0], `Arch ${arch} max_hp mismatch`);
    assert.equal(m.r16(ch + 0x18), 100 + row[0], `Arch ${arch} hp refill mismatch`);
    for (let s = 0; s < 6; s++) {
      assert.equal(m.r16(ch + 0x1c + s * 2), 50 + row[s + 1], `Arch ${arch} stat ${s + 1} mismatch`);
    }
    assert.equal(m.r8(ch + 0x28), 50 + row[7], `Arch ${arch} luck mismatch`);
    checks++;
  }
}

// 3. Execute compiled func_0024A1E0 -> func_00249A14 on Magnus (400 -> 5-independent-member "LS")
//    and Oath Slot 0 Arch 0 (430 -> remapped template)!
{
  const m = makeMachine('slab:cold-boot-loader-002447a0', 0x801d0840, 0x2447a0, 0x24c640);
  const fnApply = sym('func_0024A1E0');
  const reqAddr = sym('D_8018F320');
  const pRecs = sym('g_player_character_records');
  assert.ok(fnApply && reqAddr && pRecs);

  const enemyBuf = Buffer.from(expected.enemyDataHex, 'hex');
  const enemyVram = 0x80320000;
  m.load(enemyVram, enemyBuf);
  const linkVram = 0x80310000;
  m.w32(linkVram, 0x12345678);

  m.trap(sym('resource_dma_read'), c => {
    const key = c.get('a1') >>> 0;
    c.set('v0', key === 0x021ae74c ? linkVram : 0x80311000);
  });
  m.trap(sym('resource_read_header_size'), c => c.set('v0', 0x100));
  m.trap(sym('resource_free'), () => {});
  m.trap(sym('boot_resource_archive_load_many'), c => {
    // scratch.second is passed in a1; write enemyVram to second.buffer (offset +8 of ResourceArchiveRequest)
    const req = c.get('a1') >>> 0;
    c.w32(req + 8, enemyVram);
  });
  m.trap(sym('equipment_get_category'), c => {
    const id = c.get('a0') >>> 0;
    c.set('v0', id === 0 ? 0 : 1);
  });
  // Load LC05CLAS relocated tables into RAM when present (e.g. custom equipment 278 triggered relocation)
  let eqBase = sym('D_80187C42') || 0x80187c42;
  if (rom.subarray(0x5dc80, 0x5dc88).toString('ascii') === 'LC05CLAS') {
    const dataRom = rom.readUInt32BE(0x5dc80 + 12);
    const dataSize = rom.readUInt32BE(0x5dc80 + 16);
    const dataBase = rom.readUInt32BE(0x5dc80 + 24);
    const recordsBase = rom.readUInt32BE(0x5dc80 + 28);
    m.load(dataBase, rom.subarray(dataRom, dataRom + dataSize));
    eqBase = recordsBase + 46; // l.records + 46 (relocated D_80187C42)
  }
  // Make D_80187C42[class][0] return non-zero item 1 so equipment overrides match slot 0
  for (let c = 0; c < 180; c++) m.w16(eqBase + c * 72, 1);

  const created = [];
  let nextCharSlot = 1;
  m.trap(sym('func_00249290'), c => {
    const cls = c.get('a0') >>> 0;
    const eqPtr = c.get('a1') >>> 0;
    const lvOff = (c.get('a2') << 24) >> 24;
    const opt = c.get('a3') >>> 0;
    const slotId = nextCharSlot++;
    created.push({ cls, eq0: m.r16(eqPtr), lvOff, opt, slotId });
    // Simulate creating character into g_player_character_records[slotId]
    m.w8(pRecs + slotId * 56 + 0x11, cls);
    c.set('v0', slotId);
  });
  const formed = [];
  m.trap(sym('func_002488D0'), c => {
    const staged = c.get('a0') >>> 0;
    const cells = [];
    for (let i = 0; i < 5; i++) {
      const id = m.r8(staged + i * 8 + 0);
      const cell = m.r8(staged + i * 8 + 1);
      if (id || cell) cells.push({ id, cell });
    }
    formed.push(cells);
    c.set('v0', 0);
  });
  m.trap(sym('inventory_recount_equipped'), () => {});
  m.trap(sym('story_event_reload_programs'), () => {});
  m.trap(sym('story_event_resume_dispatch'), () => {});
  m.trap(sym('story_event_free_programs'), () => {});

  // Seed Magnus's custom player-chosen name ("Hero") and element (3 = Earth) in slot 1!
  m.ram.fill(0, m.phys(pRecs), m.phys(pRecs) + 100 * 56);
  const customName = Buffer.from('Hero\0');
  m.load(pRecs + 56, customName);
  m.w8(pRecs + 56 + 0x11, 1); // temporary pre-oath class
  m.w8(pRecs + 56 + 0x1a, 3); // element = 3

  // Request Magnus (400) -> remapped to 5-independent-member "LS" template!
  m.w8(reqAddr + 0, 1); // kind = 1 (form squad)
  m.w8(reqAddr + 1, 1); // option = 1
  m.w16(reqAddr + 2, 400); // index = 400
  m.r.fill(0);
  m.set('sp', 0x803df000);
  m.call(fnApply);

  assert.equal(created.length, 5, `Expected 5 independent members created for Magnus, got ${created.length}`);
  for (let i = 0; i < 5; i++) {
    assert.equal(created[i].cls, expected.magnusMembers[i].classId, `Member ${i} class mismatch`);
    assert.equal(created[i].lvOff, expected.magnusMembers[i].levelOffset, `Member ${i} levelOffset mismatch`);
    assert.equal(created[i].eq0, expected.magnusMembers[i].eq0, `Member ${i} equipment mismatch`);
  }
  assert.equal(formed.length, 1);
  assert.equal(formed[0].length, 5);
  for (let i = 0; i < 5; i++) {
    assert.equal(formed[0][i].cell, expected.magnusMembers[i].cell + 1, `Member ${i} cell mismatch`);
  }
  // Verify Magnus's custom name & element survived the remapped template!
  assert.equal(Buffer.from(m.ram.subarray(m.phys(pRecs + 56), m.phys(pRecs + 56) + 5)).toString('ascii'), 'Hero\0');
  assert.equal(m.r8(pRecs + 56 + 0x1a), 3, 'Magnus element must be preserved after template remap');
  checks += 3;

  // Now test Oath Slot 0 Arch 0 (430 -> remapped template)!
  created.length = 0;
  formed.length = 0;
  m.w8(reqAddr + 0, 1);
  m.w8(reqAddr + 1, 1);
  m.w16(reqAddr + 2, 430);
  m.r.fill(0);
  m.set('sp', 0x803df000);
  m.call(fnApply);
  assert.equal(created.length, expected.oath430Classes.length, 'Remapped 430 member count mismatch');
  for (let i = 0; i < expected.oath430Classes.length; i++) {
    assert.equal(created[i].cls, expected.oath430Classes[i], `Remapped 430 member ${i} class mismatch`);
  }
  checks += 1;
}

console.log(`PASS graduation-oath-mips (${checks} checks verified on compiled MIPS)`);
