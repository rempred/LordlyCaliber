'use strict';
// Executes exported Zero-SMC High Attack instructions on the MIPS interpreter,
// verifying:
//   1. Zero OBHS legacy blob at 0x27A0000 and zero .text self-modifying code writes.
//   2. 4 MiB RAM mode allocates 0x4064 bytes via resource_alloc, caps commands at 0x4000 (16 KiB / 8x),
//      (preserving 4 bytes for terminal 0x40/0x41), and frees the stream on teardown.
//   3. 8 MiB Expansion Pak mode places g_battle_command_stream at 0x80450000, zeroes 0xF000,
//      accepts commands well past 16 KiB up to 0xEF9C, and does NOT call resource_free(0x80450000).
//   4. 4 MiB Top-of-RAM overflow slice lives at 0x803FC000 (Tier 1, 16 KiB) with 0x1060 arena clamp.
//   4. Reordered BattleCommandStream offsets (+0x2F/+0x48 formation snapshots, +0x64 commands[])
//      work cleanly across battle_scene_init, func_0021CBC4, battle_command_next_offset,
//      and battle_scene_teardown.
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const { FloatMips } = require('./float-mips.cjs');
const catalog = JSON.parse(fs.readFileSync(path.join(__dirname, '../game/accepted/shiftable-scopes.json'), 'utf8'));
const fb = catalog.fallbackVram;

function loadRom(p) {
    const b = fs.readFileSync(p);
    if (b.readUInt32BE(0) === 0x37804012) b.swap16();
    return b;
}

const retail = loadRom(process.argv[2]);
const patched = loadRom(process.argv[3]);
const layout = JSON.parse(fs.readFileSync(process.argv[4], 'utf8'));

// 1. Legacy v23 OBHS must NOT exist at 0x27A0000.
assert.notEqual(patched.subarray(0x27a0000, 0x27a0004).toString('ascii'), 'OBHS',
    'Zero-SMC High Attack must not install legacy OBHS at 0x27A0000');
assert.equal(
    Buffer.compare(patched.subarray(0x27a0000, 0x27a5000), retail.subarray(0x27a0000, 0x27a5000)),
    0,
    'Legacy 0x27A0000 High Attack region must remain retail');

// 1b. Verify overflow placement: 4 MiB Tier 1 slice at 0x803FC000 (with 0x1060 clamp),
//     or 8 MiB Expansion Pak overflow at 0x80600000 when combined with 8 MiB-only features.
assert.ok(layout.overflow && layout.overflow.romEnd > layout.overflow.romStart,
    'High Attack must link compact stream helpers into overflow arena');
if (layout.overflow.arenaInitHookRom) {
    assert.ok(layout.overflow.ramBase >= 0x803f0000 && layout.overflow.ramBase < 0x80400000,
        'Standalone High Attack must fit in Tier 1/2 (<= 64 KiB) 4 MiB slice at >= 0x803F0000, got 0x' +
        (layout.overflow.ramBase >>> 0).toString(16));
    assert.equal(layout.overflow.arenaInitHookRom, 0x1060,
        '4 MiB overflow must install resource_arena_init clamp hook at z64 0x1060');
} else {
    assert.equal(layout.overflow.ramBase, 0x80600000,
        '8 MiB combined High Attack build must link overflow at 0x80600000');
}

const symMap = new Map();
for (const r of layout.symbols || []) {
    if (Array.isArray(r)) symMap.set(r[2], r[7]);
    else if (r && r.name) symMap.set(r.name, r.vram);
}
const sym = (name, fallback) => symMap.has(name) ? symMap.get(name) : (fb[name] !== undefined ? fb[name] : fallback);

const scopeMap = new Map();
for (const row of layout.scopes || []) {
    if (Array.isArray(row)) {
        const b = Buffer.from(row[3], 'hex');
        scopeMap.set(row[0], {
            id: row[0],
            mode: row[1],
            vramStart: b.readUInt32BE(0),
            romStart: b.readUInt32BE(8),
            romEnd: b.readUInt32BE(12),
            textStart: b.readUInt32BE(24),
            textEnd: b.readUInt32BE(28),
        });
    } else if (row && row.id) {
        scopeMap.set(row.id, row);
    }
}

function loadScope(m, scopeId, defVram, defRomStart, defRomEnd, defTextEnd) {
    const sc = scopeMap.get(scopeId);
    if (sc) {
        m.load(sc.vramStart, patched.subarray(sc.romStart, sc.romEnd));
        const tStart = sc.textStart || sc.vramStart;
        const tEnd = (sc.textEnd && sc.textEnd > tStart) ? sc.textEnd : (sc.vramStart + (sc.romEnd - sc.romStart));
        return { start: tStart, end: tEnd };
    }
    m.load(defVram, patched.subarray(defRomStart, defRomEnd));
    return { start: defVram, end: defTextEnd || (defVram + (defRomEnd - defRomStart)) };
}

function makeBattleMachine(ramSize) {
    const m = new FloatMips();
    m.ram = new Uint8Array(0x800000);
    m.load(0x80070c00, patched.subarray(0x1000, 0x2f000));
    const ovl10 = loadScope(m, 'ovl_10', 0x8019d5a0, 0x1f0a30, 0x213b10, 0x801ce890);
    const s213 = loadScope(m, 'slab:resource-loader-00213b10', 0x801d0840, 0x213b10, 0x22a280, 0x801e5b20);
    const s22a = loadScope(m, 'slab:resource-loader-0022a280', 0x801e6fb0, 0x22a280, 0x23a360, 0x801f68d0);
    let ovRange = null;
    if (layout.overflow && layout.overflow.romEnd > layout.overflow.romStart) {
        m.load(layout.overflow.ramBase, patched.subarray(layout.overflow.romStart, layout.overflow.romEnd));
        ovRange = { start: layout.overflow.ramBase, end: layout.overflow.ramBase + (layout.overflow.romEnd - layout.overflow.romStart) };
    }
    m.w32(0x80000318, ramSize);
    const codeRanges = [ovl10, s213, s22a];
    if (ovRange) codeRanges.push(ovRange);
    const snapshots = codeRanges.map(r => ({
        start: r.start,
        bytes: Buffer.from(m.ram.subarray(m.phys(r.start), m.phys(r.end))),
    }));
    const assertNoSmc = (stage) => {
        for (const snap of snapshots) {
            const live = m.ram.subarray(m.phys(snap.start), m.phys(snap.start) + snap.bytes.length);
            assert.equal(Buffer.compare(Buffer.from(live), snap.bytes), 0,
                `Detected self-modifying code write in 0x${snap.start.toString(16)} during ${stage}`);
        }
    };
    return { m, assertNoSmc };
}

const G_SCENE_CTX = sym('g_battle_scene_context', 0x801ce8bc);
const G_CMD_STREAM = sym('g_battle_command_stream', 0x801ce8c0);

for (const ramSize of [0x400000, 0x800000]) {
    const is8M = ramSize >= 0x800000;
    const { m, assertNoSmc } = makeBattleMachine(ramSize);
    const allocs = [];
    const frees = [];
    const bzeros = [];
    const formations = [];
    let heapCursor = 0x80300000;

    m.trap(0x80070f30, c => { // resource_alloc
        const sz = c.get('a0') >>> 0;
        const ptr = heapCursor;
        heapCursor = (heapCursor + ((sz + 15) & ~15)) >>> 0;
        allocs.push({ size: sz, ptr });
        c.set('v0', ptr);
    });
    m.trap(0x800712c4, c => { // resource_free
        const ptr = c.get('a0') >>> 0;
        if (ptr) frees.push(ptr);
    });
    m.trap(0x80093380, c => { // bzero
        const ptr = c.get('a0') >>> 0, sz = c.get('a1') >>> 0;
        bzeros.push({ ptr, size: sz });
        m.ram.fill(0, m.phys(ptr), m.phys(ptr) + sz);
    });
    // Stub unrelated battle scene setup/teardown subsystems (exact VRAMs from shiftable-scopes.json).
    for (const name of [
        'battle_get_clash_flag_08',
        'battle_get_session_flags',
        'battle_art_load_scene_tables',
        'battle_art_free_scene_tables',
        'func_00205220',
        'func_00205228',
        'func_00204F24',
        'func_00204F2C',
        'func_002057A0',
        'func_00205760',
        'func_002057DC',
        'func_001FFA8C',
        'func_001FFAD0',
        'func_001FB32C',
        'func_001F1F20',
        'battle_roster_build_scene_actors',
        'func_00200480',
        'func_0025FBE0',
        'func_0025FC48',
        'func_001FF108',
        'battle_effect_init_pool',
        'battle_effect_free_pool',
        'func_00201108',
        'battle_dispatch_state_selector',
        'panel_destroy',
    ]) {
        const addr = sym(name, 0);
        assert.ok(addr, `Missing catalog symbol ${name}`);
        m.trap(addr, c => c.set('v0', 0));
    }
    m.trap(sym('func_00209774', 0), c => {
        formations.push({ side: c.get('a0') >>> 0, dst: c.get('a1') >>> 0 });
    });

    // Verify resource_arena_init (0x80070C60) clamps Arena 0 end to <= 0x803FC000 in 4 MiB builds,
    // and leaves retail 0x80400000 untouched in 8 MiB Expansion Pak builds.
    m.r.fill(0);
    m.set('sp', 0x803df000);
    m.set('a0', 0x80243db0);
    m.set('a1', 0x001bc250); // 0x80243DB0 + 0x001BC250 = 0x80400000
    m.call(0x80070c60);
    if (layout.overflow.arenaInitHookRom) {
        const expectedCeil = layout.overflow.ramBase >>> 0;
        assert.equal(m.r32(0x800aedb4), expectedCeil,
            `resource_arena_init must clamp Arena 0 ceiling to 0x${expectedCeil.toString(16)}`);
    } else {
        assert.equal(m.r32(0x800aedb4), 0x80400000,
            '8 MiB build must preserve retail Arena 0 ceiling 0x80400000');
    }
    bzeros.length = 0;

    // Execute real battle_scene_init
    m.r.fill(0);
    m.set('sp', 0x803df000);
    m.set('a0', 0);
    m.call(sym('battle_scene_init', 0x801afc0c));

    const ctxPtr = m.r32(G_SCENE_CTX);
    const streamPtr = m.r32(G_CMD_STREAM);
    assert.ok(ctxPtr >= 0x80300000, 'Expected allocated BattleSceneContext');
    if (is8M) {
        assert.equal(streamPtr, 0x80450000, '8 MiB mode must place stream at 0x80450000');
        assert.equal(allocs.length, 1, '8 MiB mode must not heap-allocate BattleCommandStream');
        assert.ok(bzeros.some(b => b.ptr === 0x80450000 && b.size === 0xf000),
            '8 MiB mode must zero 0xF000 bytes at 0x80450000');
    } else {
        assert.equal(allocs.length, 2, '4 MiB mode must heap-allocate BattleCommandStream');
        assert.equal(allocs[1].size, 0x4064, '4 MiB BattleCommandStream size must be 0x4064');
        assert.equal(streamPtr, allocs[1].ptr);
        assert.notEqual(streamPtr, (ctxPtr + 0x57e0) >>> 0);
        assert.ok(bzeros.some(b => b.ptr === streamPtr && b.size === 0x4064),
            '4 MiB mode must zero 0x4064 bytes of stream');
    }
    assert.equal(formations.length, 2);
    assert.equal(formations[0].dst, (streamPtr + 0x2f) >>> 0, 'Side 0 formation at +0x2F');
    assert.equal(formations[1].dst, (streamPtr + 0x48) >>> 0, 'Side 1 formation at +0x48');
    assertNoSmc('battle_scene_init');

    // Test capacity guard & reordered commands[] (+0x64) via func_0021CBC4 and battle_command_next_offset.
    const cap = is8M ? 0xef9c : 0x4000;
    const insertFn = sym('func_0021CBC4', 0x801d98f4);
    const nextFn = sym('battle_command_next_offset', 0x801d96a0);
    const callInsert = (cmd, delay, actor, p1, p2, p3, p4) => {
        m.r.fill(0);
        m.set('sp', 0x803df000);
        m.set('a0', cmd);
        m.set('a1', delay);
        m.set('a2', actor);
        m.set('a3', p1);
        m.w32(0x803df000 + 16, p2);
        m.w32(0x803df000 + 20, p3);
        m.w32(0x803df000 + 24, p4);
        m.call(insertFn, 0x80000100, 2000000);
    };

    // Place two valid 0x40 (3-byte) commands near the top of the stream (well past retail 0x800).
    const baseOff = is8M ? 0xe000 : 0x3800;
    m.w32(streamPtr + 0x10, 0);        // cursor = 0
    m.w8(streamPtr + 0x64 + baseOff + 0, 0x40);
    m.w8(streamPtr + 0x64 + baseOff + 1, 0);
    m.w8(streamPtr + 0x64 + baseOff + 2, 10);
    m.w8(streamPtr + 0x64 + baseOff + 3, 0x41);
    m.w8(streamPtr + 0x64 + baseOff + 4, 0);
    m.w8(streamPtr + 0x64 + baseOff + 5, 10);
    m.w32(streamPtr + 0x14, baseOff + 6);
    // Verify battle_command_next_offset advances past the 3-byte 0x40 command at baseOff,
    // and returns -1 (0xFFFFFFFF) at the final 0x41 command.
    m.r.fill(0);
    m.set('sp', 0x803df000);
    m.set('a0', baseOff);
    m.call(nextFn);
    assert.equal(m.get('v0') >>> 0, baseOff + 3, 'battle_command_next_offset must read commands at +0x64');
    m.r.fill(0);
    m.set('sp', 0x803df000);
    m.set('a0', baseOff + 3);
    m.call(nextFn);
    assert.equal(m.get('v0') >>> 0, 0xffffffff, 'battle_command_next_offset must return -1 at end of stream');

    // Fill right up to capacity - 5, verify non-terminal 0x1E (3 bytes) is dropped by 4-byte reserve,
    // while terminal 0x41 (3 bytes) IS accepted!
    m.w32(streamPtr + 0x14, cap - 5);
    callInsert(0x1e, 1, 0, 0, 0, 0, 0); // 3 + reserve 4 = 7 > 5 -> must drop!
    assert.equal(m.r32(streamPtr + 0x14), cap - 5, 'Non-terminal command near cap must be dropped to reserve terminal slot');
    callInsert(0x41, 1, 0, 0, 0, 0, 0); // 3 + reserve 0 = 3 <= 5 -> must succeed!
    assert.equal(m.r32(streamPtr + 0x14), cap - 2, 'Terminal 0x41 must still fit in reserved tail');
    assert.equal(m.r8(streamPtr + 0x64 + baseOff), 0x41, 'Terminal 0x41 inserted into commands[] at +0x64');
    assertNoSmc('func_0021CBC4');

    // Execute real battle_scene_teardown
    m.r.fill(0);
    m.set('sp', 0x803df000);
    m.call(sym('battle_scene_teardown', 0x801b00b0));
    assert.equal(m.r32(G_SCENE_CTX), 0);
    assert.equal(m.r32(G_CMD_STREAM), 0);
    assert.ok(frees.includes(ctxPtr), 'Teardown must free BattleSceneContext');
    if (is8M) {
        assert.ok(!frees.includes(0x80450000), '8 MiB teardown must NOT free fixed 0x80450000 buffer');
    } else {
        assert.ok(frees.includes(streamPtr), '4 MiB teardown must free heap-allocated stream');
    }
    assertNoSmc('battle_scene_teardown');
}

console.log('PASS high-attack-zero-smc-mips: 0 OBHS, 0 SMC writes, 4 MiB (0x4064 alloc/free + 16 KiB cap) & 8 MiB (0x80450000 + 60 KiB cap) verified.');
