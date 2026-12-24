'use strict';
// Execute the exported battle pose player, duration evaluator (func_001F197C),
// and class record reader. Supports both retail/in-place ovl_10 and shifted
// ovl_10 layouts (--layout <layout.json>).
const fs = require('node:fs');
const assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');

const argv = process.argv.slice(2);
const romPath = argv[0];
let layoutPath = null;
let extraStart = 1;
if (argv[1] === '--layout') {
    layoutPath = argv[2];
    extraStart = 3;
}
const rom = fs.readFileSync(romPath);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
const m = new FloatMips();
let advanceAddr = 0x801adcbc;
let durationAddr = 0x801ae4ec;
let resolveArtAddr = 0x801be138;
let resourceLookupAddr = 0x801c2ce4;
let memsetAddr = 0x8009c970;
let bzeroAddr = 0x80093380;

let overflowBase = 0;
if (layoutPath) {
    const layout = JSON.parse(fs.readFileSync(layoutPath, 'utf8'));
    const symMap = new Map();
    for (const r of layout.symbols || []) {
        if (Array.isArray(r)) symMap.set(r[2], r[7]);
        else if (r && r.name) symMap.set(r.name, r.vram);
    }
    const sym = (name, fb) => symMap.has(name) ? symMap.get(name) : fb;
    let loadedOvl10 = false;
    for (const row of layout.scopes || []) {
        let id, vramStart, romStart, romEnd;
        if (Array.isArray(row)) {
            const b = Buffer.from(row[3], 'hex');
            id = row[0];
            vramStart = b.readUInt32BE(0);
            romStart = b.readUInt32BE(8);
            romEnd = b.readUInt32BE(12);
        } else {
            id = row.id; vramStart = row.vramStart; romStart = row.romStart; romEnd = row.romEnd;
        }
        if (id === 'ovl_10') {
            m.load(vramStart, rom.subarray(romStart, romEnd));
            loadedOvl10 = true;
        }
    }
    if (!loadedOvl10) m.load(0x801ad5a0, rom.subarray(0x1f0a30, 0x213b10));
    if (layout.overflow && layout.overflow.romEnd > layout.overflow.romStart) {
        overflowBase = layout.overflow.ramBase >>> 0;
        m.load(overflowBase, rom.subarray(layout.overflow.romStart, layout.overflow.romEnd));
    }
    advanceAddr = sym('battle_actor_advance_child_poses', advanceAddr);
    durationAddr = sym('func_001F197C', durationAddr);
    resolveArtAddr = sym('func_002015C8', resolveArtAddr);
    resourceLookupAddr = sym('func_00206174', resourceLookupAddr);
    memsetAddr = sym('func_0002CD70', memsetAddr);
    bzeroAddr = sym('bzero', bzeroAddr);
} else {
    m.load(0x801ad5a0, rom.subarray(0x1f0a30, 0x213b10));
}

const parent = 0x80300000, child = parent + 0x200, state = child + 0x44;
const durState = parent + 0x400, markersAddr = parent + 0x500;
const bankAddress = 0x80330000, stack = overflowBase ? Math.min(0x8037f000, overflowBase - 0x200) : 0x803ff000;
m.w32(parent, child);
m.w32(state + 0x4c, child);
m.w32(child + 0x40, parent);
let identity, flags;
m.trap(resolveArtAddr, c => {
    assert.deepEqual([c.get('a0'), c.get('a1'), c.get('a2'), c.get('a3')],
                     [identity, identity, flags >> 1, flags & 1]);
    c.set('v0', 1);
});
m.trap(resourceLookupAddr, c => c.set('v0', bankAddress));
m.trap(memsetAddr, c => c.load(c.get('a0'), Buffer.alloc(c.get('a2'), c.get('a1') & 255)));
m.trap(bzeroAddr, c => c.load(c.get('a0'), Buffer.alloc(c.get('a1'))));
function start(bank, pose, classId = 2, bodyFlags = 0) {
    identity = classId;
    flags = bodyFlags;
    m.w32(parent + 0x48, identity);
    m.w32(parent + 0x4c, identity);
    m.w32(parent + 0x40, ((flags >> 1) << 10) | ((flags & 1) << 8));
    m.load(bankAddress, bank);
    m.w16(state + 4, pose);
    m.w16(state + 6, 0xffff);
    m.w16(state + 8, 0);
}
function advance() {
    m.set('sp', stack);
    m.set('a0', parent);
    m.call(advanceAddr);
    assert.equal(m.get('sp'), stack);
    return m.r16(state + 10);
}
function measureDuration(bank, pose, withMarkers = false, classId = 2, bodyFlags = 0) {
    identity = classId;
    flags = bodyFlags;
    m.w32(parent + 0x48, identity);
    m.w32(parent + 0x4c, identity);
    m.w32(parent + 0x40, ((flags >> 1) << 10) | ((flags & 1) << 8));
    m.load(bankAddress, bank);
    m.load(durState, Buffer.alloc(0x50));
    m.w16(durState + 4, pose);
    m.w16(durState + 6, 0xffff);
    if (withMarkers) m.load(markersAddr, Buffer.alloc(0x40, 0xaa));
    m.set('sp', stack);
    m.set('a0', parent);
    m.set('a1', durState);
    m.set('a2', withMarkers ? markersAddr : 0);
    m.call(durationAddr);
    assert.equal(m.get('sp'), stack);
    const total = m.get('v0') | 0;
    const markers = [];
    if (withMarkers) {
        for (let i = 0; i < 8; i++) {
            const v = m.r32(markersAddr + i * 4) | 0;
            markers.push(v);
            if (v === -1) break;
        }
    }
    return {total, markers};
}
function makeBank(programs) {
    const header = Buffer.alloc(programs.length * 4);
    let at = header.length;
    programs.forEach((p, i) => { header.writeUInt32BE(at, i * 4); at += p.length; });
    return Buffer.concat([header, ...programs.map(p => Buffer.from(p))]);
}
const programs = Array.from({length: 301}, () => [0]);
programs[0] = [2, 1, 77, 2, 4, 0];
programs[5] = [2, 21, 45, 1, 4, 22, 0, 1];
programs[256] = [2, 21, 57, 1, 2, 22, 5, 0];
programs[11] = [2, 1, 11, 2, 22, 1, 1];
programs[257] = [2, 1, 17, 2, 0];
programs[100] = [2, 1, 12, 4, 22, 2, 1];
programs[258] = [4, 1, 19, 6, 11, 1, 20, 2, 0];
programs[300] = [2, 1, 21, 8, 0];
const sample = makeBank(programs);
start(sample, 5);
for (let i = 0; i < 12; i++) assert.equal(advance(), [301, 301, 313][i % 3], 'loop tick ' + i);
start(sample, 11);
assert.deepEqual(Array.from({length: 4}, advance), [11, 17, 77, 77]);

// Verify func_001F197C duration measurement across private selectors >= 100,
// multiples of 50 above 50, wide opcode 22 continuations, markers, and cycle termination.
assert.equal(measureDuration(sample, 0).total, 0, 'selector 0 immediate stop');
assert.equal(measureDuration(sample, 50).total, 0, 'selector 50 immediate stop');
assert.equal(measureDuration(sample, 5).total, 3, 'cyclic 5 -> 256 -> 5 terminates without loop');
assert.equal(measureDuration(sample, 11).total, 2, '11 -> 257 -> 0 wide continuation duration');
const dur100 = measureDuration(sample, 100, true);
assert.equal(dur100.total, 6, 'selector 100 -> 258 wide continuation duration');
assert.deepEqual(dur100.markers, [5, -1], 'selector 100 -> 258 opcode 11 marker time');
assert.equal(measureDuration(sample, 300).total, 4, 'selector 300 (multiple of 50 > 50) measured');
console.log('Battle player repeated a two-program loop four times, finished a two-program one-shot, and func_001F197C measured wide/100/300/cyclic chains cleanly.');
// Optional authored fixture consists of an exported bank and the independently
// expected frame holds. Both files are local; no game data ships with the test.
for (let i = extraStart; i < argv.length; i += 2) {
    const bank = fs.readFileSync(argv[i]);
    const {pose, frames, classId, bodyFlags, loop = true} = JSON.parse(fs.readFileSync(argv[i + 1]));
    const expected = frames.flatMap(([token, hold]) => Array(Math.ceil(hold / 2)).fill(token));
    start(bank, pose, classId, bodyFlags);
    for (let step = 0; step < (loop ? 3 : 1) * expected.length; step++) {
        assert.equal(advance(), expected[step % expected.length], 'authored battle update ' + step);
        assert.equal(m.r16(state + 4), pose);
    }
    if (!loop) {
        advance();
        assert.equal(m.r16(state + 4), 0, 'finite motion returns to idle');
    }
    console.log(argv[i] + ': ' + (loop ? 'three cycles' : 'one pass then idle') +
                ' of ' + frames.length + ' authored frames.');
}
