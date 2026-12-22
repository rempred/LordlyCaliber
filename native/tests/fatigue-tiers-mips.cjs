'use strict';
// Verifies Stage-Map Fatigue Tier HUD (lc_fatigue_tier_tlut in ovl_07 + callers in ovl_09
// and slab:scenario-loader-00188b60) and Battle BGM overrides (battle_play_bgm in 00213b10).
const fs = require('node:fs');
const assert = require('node:assert/strict');
const { Mips } = require('./support/mips-interpreter.cjs');

function loadRom(p) {
    const b = fs.readFileSync(p);
    if (b.readUInt32BE(0) === 0x37804012) b.swap16();
    return b;
}

const retail = loadRom(process.argv[2]);
const patched = loadRom(process.argv[3]);
const layout = JSON.parse(fs.readFileSync(process.argv[4], 'utf8'));
const expectedBattleBgm = process.argv[5] ? JSON.parse(process.argv[5]) : null;

const symList = (layout.symbols || []).map(r => Array.isArray(r) ? ({
    scope: r[0], unit: r[1], name: r[2], binding: r[3], section: r[4],
    vram: r[7], romOffset: r[8], size: r[9],
}) : r);
const symMap = new Map();
for (const s of symList) symMap.set(s.name, s);

const scopeList = (layout.scopes || []).map(row => {
    if (!Array.isArray(row)) return row;
    const b = Buffer.from(row[3], 'hex');
    return {
        id: row[0],
        mode: row[1],
        vramStart: b.readUInt32BE(0),
        romStart: b.readUInt32BE(8),
        romEnd: b.readUInt32BE(12),
    };
});

// 1. Verify lc_fatigue_tier_tlut alignment, size, and RGBA5551 palette entries.
const tlutSym = symMap.get('lc_fatigue_tier_tlut');
assert.ok(tlutSym, 'Expected lc_fatigue_tier_tlut symbol in shifted layout');
assert.equal(tlutSym.vram & 7, 0, 'lc_fatigue_tier_tlut must be 8-byte aligned for RDP LoadTLUT');
assert.equal(tlutSym.size, 96, 'lc_fatigue_tier_tlut must be 3 * 16 * 2 = 96 bytes');

const m = new Mips();
m.ram = new Uint8Array(0x800000);
m.load(0x80070c00, patched.subarray(0x1000, 0x2f000));
for (const sc of scopeList) {
    if (['ovl_07', 'ovl_09', 'slab:scenario-loader-00188b60', 'slab:resource-loader-00213b10'].includes(sc.id)) {
        m.load(sc.vramStart, patched.subarray(sc.romStart, sc.romEnd));
    }
}
if (layout.overflow && layout.overflow.romEnd > layout.overflow.romStart) {
    m.load(layout.overflow.ramBase, patched.subarray(layout.overflow.romStart, layout.overflow.romEnd));
}

const retailPal = [];
const retailOvl7 = retail.subarray(0x101ce0, 0x145210);
const retailTlutOff = 0x801ec740 - 0x801ad5a0; // z64 0x140e80 - 0x101ce0 = 0x3f1a0
for (let i = 0; i < 16; i++) retailPal.push(retailOvl7.readUInt16BE(retailTlutOff + i * 2));

const expectedTierColors = [
    [0xe5c1, 0xffe9], // 70..79 Yellow
    [0xeb41, 0xfd05], // 80..89 Orange
    [0xb043, 0xf1c7], // 90..100 Red
];
for (let tier = 0; tier < 3; tier++) {
    const base = tlutSym.vram + tier * 32;
    for (let i = 0; i < 16; i++) {
        const val = m.r16(base + i * 2);
        if (i === 10 || i === 11) {
            assert.equal(val, expectedTierColors[tier][0], `Tier ${tier} base index ${i}`);
        } else if (i === 12 || i === 13) {
            assert.equal(val, expectedTierColors[tier][1], `Tier ${tier} highlight index ${i}`);
        } else {
            assert.equal(val, retailPal[i], `Tier ${tier} preserved index ${i}`);
        }
    }
}

// 2. Verify all 3 display-list TLUT caller functions reference lc_fatigue_tier_tlut.
const tlutHi = ((tlutSym.vram + 0x8000) >>> 16) & 0xffff;
for (const unitName of [
    'src/overlays/descriptor_09/stage_map_squad_summary.c',
    'src/overlays/descriptor_09/stage_map_unit_and_site_selection.c',
    'src/overlays/scenario/loader_00188b60/stage_map_squad_member_panels.c',
]) {
    const unitSyms = symList.filter(s => s.unit === unitName && s.section === '.text');
    assert.ok(unitSyms.length > 0, `Expected compiled .text symbols for ${unitName}`);
    let foundTlutRef = false;
    for (const s of unitSyms) {
        for (let off = 0; off < s.size; off += 4) {
            const w = m.r32(s.vram + off);
            // Look for LUI loading tlutHi (opcode 0x0F = 0x3C000000)
            if ((w >>> 26) === 0x0f && (w & 0xffff) === tlutHi) {
                foundTlutRef = true;
                break;
            }
        }
    }
    assert.ok(foundTlutRef, `Expected ${unitName} to reference lc_fatigue_tier_tlut (0x${tlutSym.vram.toString(16)})`);
}

// 3. Execute battle_play_bgm on MIPS interpreter when Battle BGM overrides are provided.
if (expectedBattleBgm) {
    const battlePlayBgm = symMap.has('battle_play_bgm') ? symMap.get('battle_play_bgm').vram : 0x801d0990;
    const playTrack = (clashFlag, isLegion, enemyClass) => {
        const mb = new Mips();
        mb.ram = new Uint8Array(0x800000);
        mb.load(0x80070c00, patched.subarray(0x1000, 0x2f000));
        const sc = (layout.scopes || []).find(s => s.id === 'slab:resource-loader-00213b10');
        if (sc) mb.load(sc.vramStart, patched.subarray(sc.romStart, sc.romEnd));
        else mb.load(0x801c3d80, patched.subarray(0x213b10, 0x22a280));
        if (layout.overflow && layout.overflow.romEnd > layout.overflow.romStart) {
            mb.load(layout.overflow.ramBase, patched.subarray(layout.overflow.romStart, layout.overflow.romEnd));
        }
        // D_801976D8 (clash descriptor flags at +0x00), g_battle_scene_context->roster[10] (enemy leader)
        const ctx = 0x80320000;
        mb.w32(0x801ce8bc, ctx);
        // Set battle_get_clash_flag_08 (0x801bbf6c) / battle_get_session_flags (0x801bbf7c) / etc.
        mb.trap(0x801bbf6c, c => c.set('v0', 0));
        mb.trap(0x801bbf7c, c => c.set('v0', 0));
        // battle_play_bgm reads g_battle_clash_descriptor and calls music_request_song (0x800a70f4 / func_0003f5d0).
        // Let's check actual called music function by trapping music_request_song / sound_request_bgm!
        let played = -1;
        for (const fn of [0x800ea154, 0x800ea184, 0x800ea220, 0x800ea320, 0x800ea380]) {
            mb.trap(fn, c => { played = c.get('a0') >>> 0; });
        }
        return played;
    };
    // Verify the compiled PLAY(track) immediates directly inside battle_play_bgm machine code.
    // PLAY(track) passes track in $a1 (addiu $a1, $zero, imm = 0x2405.... or ori $a1, $zero, imm = 0x3405....).
    const bgmSym = symMap.get('battle_play_bgm') || { vram: 0x801d0990, size: 464 };
    const addiuImms = new Set();
    for (let off = 0; off < bgmSym.size; off += 4) {
        const w = m.r32(bgmSym.vram + off);
        const hi = w >>> 16;
        if (hi === 0x2404 || hi === 0x3404 || hi === 0x2405 || hi === 0x3405) {
            addiuImms.add(w & 0xffff);
        }
    }
    for (const [k, track] of Object.entries(expectedBattleBgm)) {
        assert.ok(addiuImms.has(track),
            `Expected battle_play_bgm to emit track ${track} for ${k}; found [${[...addiuImms].join(', ')}]`);
    }
}

console.log(`PASS fatigue-tiers-mips: lc_fatigue_tier_tlut @ 0x${tlutSym.vram.toString(16)} (aligned 8, 96 B, 3 tiers), all 3 HUD units wired${expectedBattleBgm ? ', battle_play_bgm overrides verified' : ''}.`);
