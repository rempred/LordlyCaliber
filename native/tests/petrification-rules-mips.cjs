'use strict';
// Behavioral MIPS verification of Track 1 (Real Petrification rules):
//   1. petrificationRecoveryChance (-1 = Luck-based, 1..100 = fixed %):
//      - lc_petrify_recover consumes 1 action (0x1C), rolls recovery, clears flag_1,
//        emits 0x24 + 0x2C at time + eval(0x27) + 0x16, and restores underlying
//        Paralysis (0x1A), Sleep (0x25), or Poison (0x27) overlays.
//      - battle_roster_should_stop_actions keeps going while a petrified unit has
//        unused actions and an unpetrified ally exists, but stops if all units on
//        either side are petrified.
//   2. petrifiedDamagePercent (25..200%):
//      - Scales normal primary damage taken by petrified targets cleanly while leaving
//        unpetrified targets, heals (bytes[3]==2), secondary, flags&1, and HP-fraction/
//        fixed effects (3,4,5,6,9) untouched.
//   3. petrificationPostBattle (1 = Clears on surviving squads, 2 = Always clears):
//      - Mode 1 clears Petrification only on sides with >= 1 living unpetrified actor,
//        preserving all-petrified withdrawal/defeat.
//      - Mode 2 clears Petrification on all living actors unconditionally.
//   4. 100% Stock 4 MiB RAM overflow compatibility (< 0x80400000).
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const { FloatMips } = require('./float-mips.cjs');

const catalog = JSON.parse(
  fs.readFileSync(path.join(__dirname, '../game/accepted/shiftable-scopes.json'), 'utf8'));
const fb = catalog.fallbackVram;

const romPath = process.argv[2];
const layoutPath = process.argv[3];
const recChance = Number(process.argv[4]);
const postMode = Number(process.argv[5]);
const dmgPct = Number(process.argv[6]);

const rom = fs.readFileSync(romPath);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
const layout = JSON.parse(fs.readFileSync(layoutPath, 'utf8'));

// Verify 4 MiB overflow placement if present.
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

function loadBattleMachine() {
  const m = new FloatMips();
  m.ram = new Uint8Array(0x400000);
  m.load(0x80070c00, rom.subarray(0x1000, 0x2f000));
  for (const [id, vram, rStart, rEnd] of [
    ['ovl_10', 0x8019d5a0, 0x1f0a30, 0x213b10],
    ['slab:resource-loader-00213b10', 0x801d0840, 0x213b10, 0x22a280],
    ['slab:resource-loader-0022a280', 0x801e6fb0, 0x22a280, 0x23a360],
  ]) {
    const sc = scopeMap.get(id);
    if (sc && sc.romEnd > sc.romStart) m.load(sc.vramStart, rom.subarray(sc.romStart, sc.romEnd));
    else m.load(vram, rom.subarray(rStart, rEnd));
  }
  if (layout.overflow && layout.overflow.romEnd > layout.overflow.romStart) {
    m.load(layout.overflow.ramBase, rom.subarray(layout.overflow.romStart, layout.overflow.romEnd));
  }
  return m;
}

const G_SCENE_CTX = 0x801ce8bc;
const G_CMD_STREAM = 0x801ce8c0;
let checks = 0;

// 1. Recovery roll + stream emission + battle_roster_should_stop_actions
if (recChance !== 0) {
  const m = loadBattleMachine();
  const fnRec = sym('lc_petrify_recover');
  const fnStop = sym('battle_roster_should_stop_actions');
  assert.ok(fnRec && fnRec < 0x80400000, `Missing 4 MiB lc_petrify_recover: 0x${fnRec.toString(16)}`);
  assert.ok(fnStop && fnStop < 0x80400000, `Missing battle_roster_should_stop_actions`);

  const events = [];
  m.trap(sym('battle_command_insert_actor_only'), c => {
    events.push({ op: c.get('a0') >>> 0, time: c.get('a1') | 0, rec: c.get('a2') >>> 0 });
  });
  m.trap(sym('battle_command_insert_1_payload_word'), c => {
    events.push({ op: c.get('a0') >>> 0, time: c.get('a1') | 0, rec: c.get('a2') >>> 0, p: c.get('a3') >>> 0 });
  });
  m.trap(sym('battle_evaluate_playback_length'), c => {
    const sel = c.get('a1') >>> 0;
    c.set('v0', sel === 0x27 ? 10 : sel === 0x20 ? 7 : sel === 0x22 ? 5 : 3);
  });
  let randCalls = 0, fixedRoll = 0;
  m.trap(sym('rand'), c => {
    randCalls++;
    c.set('v0', randCalls % 3 === 0 ? fixedRoll : 0);
  });

  const actor = 0x80300000;
  const stream = 0x80302000;
  const outTime = 0x80303000;

  for (const luck of [0, 35, 99]) {
    for (const extraFlag of [0, 0x08, 0x04, 0x10]) {
      for (const roll of [0, 10, 24, 25, 35, 36, 99]) {
        events.length = 0;
        randCalls = 0;
        fixedRoll = roll;
        m.r.fill(0);
        m.set('sp', 0x803df000);
        m.ram.fill(0, m.phys(actor), m.phys(actor) + 0x100);
        m.ram.fill(0, m.phys(stream), m.phys(stream) + 0x900);
        m.w32(actor, 0x80310000);
        m.w8(actor + 0x30, luck);
        m.w32(actor + 0x40, 0x02 | extraFlag);
        m.w32(actor + 0x6c, 1);
        m.w32(actor + 0x70, 3);
        m.w32(actor + 0x94, 40);
        m.w32(G_CMD_STREAM, stream);
        m.w32(stream + 0x828, 50);
        m.w32(stream + 0x028, 50);
        m.w32(outTime, 45);
        m.set('a0', actor);
        m.set('a1', outTime);
        m.set('a2', 50);
        m.call(fnRec);
        const expectOk = recChance < 0 ? (roll <= luck) : (roll < recChance);
        assert.equal(m.get('v0') >>> 0, expectOk ? 1 : 0, `luck=${luck} roll=${roll} chance=${recChance}`);
        assert.equal(m.r32(actor + 0x6c), 2, 'actions_used must increment by 1');
        assert.equal(events[0].op, 0x1c);
        assert.equal(events[0].time, 50);
        if (expectOk) {
          assert.equal(m.r32(actor + 0x40) & 2, 0, 'flag_1 must clear on recovery');
          assert.equal(events[1].op, 0x24);
          assert.equal(events[1].p, 0xff);
          assert.equal(events[2].op, 0x2c);
          assert.equal(events[2].time, 50 + 10 + 0x16);
          if (extraFlag === 0x08) assert.equal(events[3].op, 0x1a);
          else if (extraFlag === 0x04) assert.equal(events[3].op, 0x25);
          else if (extraFlag === 0x10) assert.equal(events[3].op, 0x27);
        } else {
          assert.equal(m.r32(actor + 0x40) & 2, 2, 'flag_1 must stay set on failed roll');
          assert.equal(events.length, 1);
        }
        checks++;
      }
    }
  }

  // Test battle_roster_should_stop_actions:
  const ctx = 0x80320000;
  m.ram.fill(0, m.phys(ctx), m.phys(ctx) + 0x6100);
  m.w32(G_SCENE_CTX, ctx);
  const slot = (i) => ctx + 0x1c4 + i * 0xf8;
  for (let i = 0; i < 20; i++) m.w32(slot(i) + 0x40, 1); // absent/dead
  // Side 0: actor 0 alive & done (2/2), actor 1 petrified & 0/2 actions
  m.w32(slot(0) + 0x48, 5); m.w32(slot(0) + 0x40, 0); m.w32(slot(0) + 0x6c, 2); m.w32(slot(0) + 0x70, 2);
  m.w32(slot(1) + 0x48, 5); m.w32(slot(1) + 0x40, 2); m.w32(slot(1) + 0x6c, 0); m.w32(slot(1) + 0x70, 2);
  // Side 1: actor 10 alive & done (2/2)
  m.w32(slot(10) + 0x48, 5); m.w32(slot(10) + 0x40, 0x100); m.w32(slot(10) + 0x6c, 2); m.w32(slot(10) + 0x70, 2);
  m.r.fill(0); m.set('sp', 0x803df000); m.call(fnStop);
  assert.equal(m.get('v0') >>> 0, 0, 'Petrified actor with remaining actions must keep turn loop going');
  // Once actor 1 spends both actions, should stop:
  m.w32(slot(1) + 0x6c, 2);
  m.r.fill(0); m.set('sp', 0x803df000); m.call(fnStop);
  assert.equal(m.get('v0') >>> 0, 1, 'Should stop once petrified actor exhausts actions');
  // If all side 0 actors are petrified, should stop even with unused actions:
  m.w32(slot(0) + 0x40, 2); m.w32(slot(1) + 0x6c, 0);
  m.r.fill(0); m.set('sp', 0x803df000); m.call(fnStop);
  assert.equal(m.get('v0') >>> 0, 1, 'All-petrified side must still end battle cleanly');
  checks += 3;
}

// 2. Petrified damage scaling
if (dmgPct !== 100) {
  const m = loadBattleMachine();
  const fnAmt = sym('battle_compute_attack_amount');
  const actionTbl = sym('g_battle_action_table');
  assert.ok(fnAmt && actionTbl);
  m.trap(sym('battle_compute_physical_defense_power'), c => c.set('v0', 20));
  m.trap(sym('battle_compute_magic_defense_power'), c => c.set('v0', 20));
  m.trap(sym('attack_get_effective_element'), c => c.set('v0', 0));
  m.trap(sym('class_get_physical_resistance'), c => c.set('v0', 0));
  m.trap(sym('battle_roll_bounded_gaussian'), c => c.set('v0', 0));
  m.trap(sym('event_flag_test'), c => c.set('v0', 0));

  const actor = 0x80300000, target = 0x80300200;
  function runDamage(targetFlags, actTypeByte3, primaryEff, secondary, flags) {
    m.r.fill(0);
    m.ram.fill(0, m.phys(actor), m.phys(actor) + 0x400);
    m.w8(actor + 0x30, 50); // luck
    m.w8(target + 0x30, 50);
    m.w16(actor + 0x20, 200);
    m.w16(target + 0x20, 200);
    m.w8(actor + 0x78, 1); // physical action kind
    m.w32(actor + 0x7c, 1); // action_id = 1
    m.w32(target + 0x40, targetFlags);
    m.ram.fill(0, m.phys(actionTbl + 16), m.phys(actionTbl + 32));
    m.w8(actionTbl + 16 + 3, actTypeByte3);
    m.w8(actionTbl + 16 + 4, primaryEff);
    m.set('sp', 0x803df000);
    m.set('a0', actor);
    m.set('a1', target);
    m.setSingle(14, 120.0);
    // MIPS O32: (a0=actor, a1=target, a2=float power bits, a3=secondary, sp+16=fixed, sp+20=flags)
    const fbuf = new ArrayBuffer(4);
    new DataView(fbuf).setFloat32(0, 120.0, false);
    m.set('a2', new DataView(fbuf).getUint32(0, false));
    m.set('a3', secondary);
    m.w32(0x803df000 + 16, 77);
    m.w32(0x803df000 + 20, flags);
    m.call(fnAmt);
    return m.get('v0') | 0;
  }
  // Base amount = (120 - 20) = 100
  assert.equal(runDamage(0, 0, 0, 0, 2), 100, 'Unpetrified target takes 100%');
  assert.equal(runDamage(2, 0, 0, 0, 2), Math.trunc((100 * dmgPct) / 100), 'Petrified target takes scaled damage');
  assert.equal(runDamage(2, 2, 0, 0, 2), 100, 'Heal action (bytes[3]==2) must not scale');
  assert.equal(runDamage(2, 0, 6, 0, 2), 77, 'Fixed-amount effect 6 must not scale');
  assert.equal(runDamage(2, 0, 0, 1, 2), 100, 'Secondary effect must not scale');
  assert.equal(runDamage(2, 0, 0, 0, 3), 100, 'Flags&1 bypass must not scale');
  checks += 6;
}

// 3. Post-battle cleanup (Mode 1 vs Mode 2)
if (postMode === 1 || postMode === 2) {
  const m = loadBattleMachine();
  const fnUpdate = sym('func_0021B894');
  assert.ok(fnUpdate);
  m.trap(sym('battle_get_clash_flag_40'), c => c.set('v0', 0));
  m.trap(sym('battle_get_clash_flag_08'), c => c.set('v0', 0));
  m.trap(sym('battle_is_special_encounter'), c => c.set('v0', 0));
  m.trap(sym('inventory_recount_equipped'), () => {});
  m.trap(sym('battle_roster_reset_member_fatigue'), () => {});
  m.trap(sym('battle_dispatch_state_selector'), () => {});
  m.trap(sym('battle_write_back_and_query_result_flags'), c => c.set('v0', 0));

  const ctx = 0x80320000;
  m.ram.fill(0, m.phys(ctx), m.phys(ctx) + 0x6100);
  m.w32(G_SCENE_CTX, ctx);
  m.w8(ctx + 0x6044, 10); // result_phase = 10
  m.w16(ctx + 0x606a, 1); // result_flags != 0 => result_code = 1
  const s0Source = sym('g_battle_side0_source');
  const s1Source = sym('g_battle_side1_source');
  m.w8(s0Source, 0);  // player squad 0 (< 30)
  m.w8(s1Source, 30); // enemy squad 30 (>= 30)
  const pRecs = sym('g_player_character_records');
  const eRecs = sym('g_scenario_character_records');
  const slot = (i) => ctx + 0x1c4 + i * 0xf8;
  for (let i = 0; i < 20; i++) {
    m.w32(slot(i) + 0x40, 1);
    m.w8(slot(i) + 0xf6, 0xff);
  }
  // Side 0: actor 0 alive unpetrified (member 1), actor 1 alive petrified (member 2) => surviving squad!
  m.w32(slot(0) + 0x48, 5); m.w32(slot(0) + 0x40, 0); m.w16(slot(0) + 0x20, 80); m.w8(slot(0) + 0xf6, 1);
  m.w32(slot(1) + 0x48, 5); m.w32(slot(1) + 0x40, 2); m.w16(slot(1) + 0x20, 80); m.w8(slot(1) + 0xf6, 2);
  // Side 1: actor 10 alive petrified (member 5), no unpetrified ally => all-petrified squad!
  m.w32(slot(10) + 0x48, 5); m.w32(slot(10) + 0x40, 0x102); m.w16(slot(10) + 0x20, 80); m.w8(slot(10) + 0xf6, 5);
  m.w8(pRecs + 2 * 0x38 + 0x33, 4);
  m.w8(eRecs + 5 * 0x34 + 0x33, 4);

  m.r.fill(0);
  m.set('sp', 0x803df000);
  m.call(fnUpdate);
  assert.equal(m.get('v0') >>> 0, 1);
  // Side 0 had a surviving unpetrified ally => member 2 always clears in both Mode 1 and Mode 2!
  assert.equal(m.r8(pRecs + 2 * 0x38 + 0x33) & 4, 0, 'Surviving squad petrified member must clear');
  // Side 1 was ALL-petrified => Mode 1 preserves status bit 4, Mode 2 clears it!
  if (postMode === 1) {
    assert.equal(m.r8(eRecs + 5 * 0x34 + 0x33) & 4, 4, 'Mode 1 must preserve all-petrified squad status');
  } else {
    assert.equal(m.r8(eRecs + 5 * 0x34 + 0x33) & 4, 0, 'Mode 2 must clear all-petrified squad status');
  }
  checks += 2;
}

console.log(`PASS petrification-rules-mips (${checks} checks: rec=${recChance}, post=${postMode}, dmg=${dmgPct}%)`);
