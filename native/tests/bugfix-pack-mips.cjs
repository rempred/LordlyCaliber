'use strict';
// Executes exported Vanilla Bugfix Pack instructions on the MIPS interpreter,
// verifying ShiftableOverflowArena cold-boot loading (4 MiB vs 8 MiB) and
// representative runtime fixes across all 5 tiers against the retail ROM oracle.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const { Mips } = require('./support/mips-interpreter.cjs');

function loadRom(path) {
    const b = fs.readFileSync(path);
    if (b.readUInt32BE(0) === 0x37804012) b.swap16();
    return b;
}

const retail = loadRom(process.argv[2]);
const patched = loadRom(process.argv[3]);
const layout = JSON.parse(fs.readFileSync(process.argv[4], 'utf8'));

assert.ok(layout.overflow && layout.overflow.romStart >= 0x2800000, 'Expected overflow arena in all-88 build');
const ov = layout.overflow;

// 1. Verify lc_boot_overflow at 0x800A4B70 (chained via z64 0x25A8) on 4 MiB and 8 MiB RAM.
let bootChecks = 0;
for (const ramSize of [0x400000, 0x800000]) {
    const m = new Mips();
    m.ram = new Uint8Array(0x800000);
    m.load(0x80070c00, patched.subarray(0x1000, 0x2f000));
    m.load(0x800a4b70, patched.subarray(ov.bootCaveRom, ov.bootCaveRom + 144));
    m.w32(0x80000318, ramSize);
    if (ov.bssBytes) {
        for (let i = 0; i < ov.bssBytes; i += 4) m.w32(ov.bssBase + i, 0xdeadbeef);
    }
    let dmaCalls = 0, bzeroCalls = 0, icacheCalls = 0, origBootCalls = 0;
    m.trap(0x8009da50, c => {
        assert.equal(c.get('a0'), ov.romStart);
        assert.equal(c.get('a1'), ov.ramBase);
        assert.equal(c.get('a2'), ov.romEnd - ov.romStart);
        m.load(ov.ramBase, patched.subarray(ov.romStart, ov.romEnd));
        dmaCalls++;
    });
    m.trap(0x80093380, c => {
        assert.equal(c.get('a0'), ov.bssBase);
        assert.equal(c.get('a1'), ov.bssBytes);
        m.ram.fill(0, m.phys(ov.bssBase), m.phys(ov.bssBase) + ov.bssBytes);
        bzeroCalls++;
    });
    m.trap(0x800900c0, c => {
        assert.equal(c.get('a0'), ov.ramBase);
        assert.equal(c.get('a1'), ov.romEnd - ov.romStart);
        icacheCalls++;
    });
    m.trap(ov.chainedTarget, c => {
        assert.equal(c.get('a0'), 0x80243db0);
        assert.equal(c.get('a1'), 0x1bc250);
        origBootCalls++;
    });
    const sp = 0x803fff00;
    m.r.fill(0);
    m.set('sp', sp);
    m.set('s0', 0x11223344);
    m.set('s1', 0x55667788);
    m.set('a0', 0x80243db0);
    m.set('a1', 0x1bc250);
    m.call(0x800a4b70);
    assert.equal(m.get('sp'), sp);
    assert.equal(m.get('s0'), 0x11223344);
    assert.equal(m.get('s1'), 0x55667788);
    assert.equal(origBootCalls, 1);
    if (ramSize === 0x400000) {
        assert.equal(dmaCalls, 0);
        assert.equal(bzeroCalls, 0);
        assert.equal(icacheCalls, 0);
    } else {
        assert.equal(dmaCalls, 1);
        assert.equal(bzeroCalls, ov.bssBytes ? 1 : 0);
        assert.equal(icacheCalls, 1);
        if (ov.bssBytes) assert.equal(m.r32(ov.bssBase), 0);
    }
    bootChecks++;
}

function makeMachine(image, withOverflow) {
    const m = new Mips();
    m.ram = new Uint8Array(0x800000);
    m.load(0x80070c00, image.subarray(0x1000, 0x2f000));
    m.load(0x8016af80, image.subarray(0x40e80, 0x66e10));
    m.load(0x80214f80, image.subarray(0x1977e0, 0x19c760));
    m.load(0x801c8b80, image.subarray(0x20c010, 0x213b10));
    m.load(0x801d0840, image.subarray(0x213b10, 0x22a280));
    m.load(0x801e6fb0, image.subarray(0x22a280, 0x23c000));
    if (withOverflow) {
        m.load(ov.ramBase, image.subarray(ov.romStart, ov.romEnd));
    }
    return m;
}

function symVram(name, retailVram, isFixed) {
    if (!isFixed) return retailVram;
    const hit = layout.symbols.find(s => Array.isArray(s) && s[2] === name && s[3] !== 'LOCAL');
    return hit ? (hit[7] >>> 0) : retailVram;
}

// 2. Tier 1 (1.24 shop_quantity_16bit_truncation): func_0019B26C at 0x80218A0C.
for (const [image, isFixed] of [[retail, false], [patched, true]]) {
    const m = makeMachine(image, isFixed);
    m.trap(0x8016b738, c => c.set('v0', 0x1ff)); // inventory_find_item_index -> not owned
    m.trap(0x8016b6fc, c => c.set('v0', 0x1ff)); // inventory_find_equipment_index -> not owned
    m.w32(0x80196a6c, 65536); // g_player_goth
    m.w16(0x8018e6d2 + 1 * 12, 1); // consumable item 1 price = 1 Goth
    m.r.fill(0);
    m.set('sp', 0x803fff00);
    m.set('a0', 1);
    m.set('a1', 0);
    m.call(symVram('func_0019B26C', 0x80218a0c, isFixed));
    assert.equal(m.get('v0') & 0xff, isFixed ? 99 : 0, `1.24 shop_quantity_16bit_truncation fixed=${isFixed}`);
}

// 3. Tier 2 (2.1 equipment_str_growth_bonus): character_apply_level_up at 0x8016EBA4.
let strDiff = 0;
{
    const runLevelUp = (image, isFixed) => {
        const m = makeMachine(image, isFixed);
        m.trap(0x8009c7cc, c => c.set('v0', 0)); // deterministic rand() == 0
        const charPtr = 0x80320000;
        m.ram.fill(0, m.phys(charPtr), m.phys(charPtr) + 0x40);
        // CharacterRecord: +0x11 primary_class, +0x12 secondary_class, +0x13 level,
        // +0x16 max_hp, +0x18 hp, +0x1C strength, +0x2A equipment_slot_0.
        m.w8(charPtr + 0x11, 5);
        m.w8(charPtr + 0x12, 5);
        m.w8(charPtr + 0x13, 1);
        m.w16(charPtr + 0x16, 50);
        m.w16(charPtr + 0x18, 50);
        m.w16(charPtr + 0x1c, 20);
        m.w16(charPtr + 0x2a, 10); // equipment_slot_0..3 = item 10 (no class default fallback)
        m.w16(charPtr + 0x2c, 10);
        m.w16(charPtr + 0x2e, 10);
        m.w16(charPtr + 0x30, 10);
        // Set item 10 packed growth[0] (+0x18): bits 7..6 HP growth = 0, bits 5..4 STR growth = 3 -> 0x30.
        m.w8(0x8018c40c + 10 * 0x20 + 0x18, 0x30);
        m.r.fill(0);
        m.set('sp', 0x803fff00);
        m.set('a0', charPtr);
        m.call(symVram('character_apply_level_up', 0x8016eba4, isFixed));
        assert.equal(m.r16(charPtr + 0x16), 54, `2.1 max_hp should stay 54 (fixed=${isFixed})`);
        return m.r16(charPtr + 0x1c);
    };
    const retailStr = runLevelUp(retail, false);
    const fixedStr = runLevelUp(patched, true);
    strDiff = fixedStr - retailStr;
    assert.equal(strDiff, 12, `2.1 equipment_str_growth_bonus expected +12 STR over retail (${retailStr} -> ${fixedStr})`);
}

// 4. Tier 3 (3.3 fix_leader_affinity_fallthrough_and_petrify): battle_compute_leader_class_bonus at 0x801F14E8.
{
    const evalAffinity = (image, isFixed, leaderCls, memberCls, leaderFlags, memberFlags) => {
        const m = makeMachine(image, isFixed);
        const pool = 0x80100000;
        const actors = [0, 1, 2].map(i => pool + 0x1c4 + i * 0xf8);
        m.w32(0x801ce8bc, pool);
        m.ram.fill(0, m.phys(pool), m.phys(pool) + 0x1800);
        for (const [i, cls, flags] of [
            [0, 9, 0x300],
            [1, leaderCls, 0x200 | leaderFlags],
            [2, memberCls, memberFlags],
        ]) {
            m.w32(actors[i] + 0x48, cls);
            m.w32(actors[i] + 0x4c, cls);
            m.w32(actors[i] + 0x40, flags);
        }
        m.r.fill(0);
        m.set('sp', 0x803fff00);
        m.set('a0', actors[2]);
        m.call(symVram('battle_compute_leader_class_bonus', 0x801f14e8, isFixed));
        return m.get('v0') | 0;
    };
    // Switch fallthrough fix: Beast Tamer (0x09) boosts Beasts (0x45), not Golems (0x4E) or Dragons (0x38).
    assert.equal(evalAffinity(retail, false, 0x09, 0x45, 0, 0), 10);
    assert.equal(evalAffinity(patched, true, 0x09, 0x45, 0, 0), 10);
    assert.equal(evalAffinity(retail, false, 0x09, 0x4e, 0, 0), 10);
    assert.equal(evalAffinity(patched, true, 0x09, 0x4e, 0, 0), 0);
    assert.equal(evalAffinity(retail, false, 0x09, 0x38, 0, 0), 10);
    assert.equal(evalAffinity(patched, true, 0x09, 0x38, 0, 0), 0);
    // Petrify target fix: petrified leader gives 0; healthy leader still boosts petrified member.
    assert.equal(evalAffinity(retail, false, 0x09, 0x45, 2, 0), 10);
    assert.equal(evalAffinity(patched, true, 0x09, 0x45, 2, 0), 0);
    assert.equal(evalAffinity(retail, false, 0x09, 0x45, 0, 2), 0);
    assert.equal(evalAffinity(patched, true, 0x09, 0x45, 0, 2), 10);
}

// 5. Tier 3 (3.5 fix_class_accessory_virtue_bane_resists): 0x8016F8B4 / 0x8016F8CC.
{
    const mRet = makeMachine(retail, false);
    const mFix = makeMachine(patched, true);
    const call1 = (m, pc, arg) => {
        m.r.fill(0);
        m.set('sp', 0x803fff00);
        m.set('a0', arg);
        m.call(pc);
        return (m.get('v0') << 24) >> 24;
    };
    const virtueFix = symVram('equipment_get_virtue_resist', 0x8016f8b4, true);
    const baneFix = symVram('equipment_get_bane_resist', 0x8016f8cc, true);
    for (const id of [268, 270, 271]) {
        const rv = call1(mRet, 0x8016f8b4, id);
        const rb = call1(mRet, 0x8016f8cc, id);
        const fv = call1(mFix, virtueFix, id);
        const fb = call1(mFix, baneFix, id);
        assert.notEqual(rv, rb, `Item ${id} should have distinct retail virtue/bane values`);
        assert.equal(fv, rb, `Item ${id} fixed virtue should match retail bane`);
        assert.equal(fb, rv, `Item ${id} fixed bane should match retail virtue`);
    }
    assert.equal(call1(mFix, virtueFix, 1), call1(mRet, 0x8016f8b4, 1));
    assert.equal(call1(mFix, baneFix, 1), call1(mRet, 0x8016f8cc, 1));
}

// 6. Tier 5 (5.1 middle_row_attack_primary_class_lookup): class_get_middle_row_attack_id at 0x8016DCD4.
for (const [image, isFixed] of [[retail, false], [patched, true]]) {
    const m = makeMachine(image, isFixed);
    // Synthetic unique class 100 linked to base class 5 with distinct middle-row attack IDs.
    m.w8(0x80187c14 + 100 * 0x48 + 0x45, 5);    // related_class_id = 5
    m.w8(0x80187c14 + 100 * 0x48 + 0x39, 0x55); // middle_row_attack_id = 0x55
    m.w8(0x80187c14 + 5 * 0x48 + 0x39, 0x11);   // base class middle_row_attack_id = 0x11
    m.r.fill(0);
    m.set('sp', 0x803fff00);
    m.set('a0', 100);
    m.set('a1', 5);
    m.call(symVram('class_get_middle_row_attack_id', 0x8016dcd4, isFixed));
    assert.equal(m.get('v0') & 0xff, isFixed ? 0x55 : 0x11, `5.1 middle_row_attack fixed=${isFixed}`);
}

console.log(`PASS bugfix-pack-mips: ${bootChecks} boot loader cases (4/8 MiB), Tier 1 (1.24), Tier 2 (2.1 +${strDiff} STR), Tier 3 (3.3 fallthrough+petrify, 3.5 virtue/bane), Tier 5 (5.1 middle-row attack) verified via ShiftableOverflowArena.`);
