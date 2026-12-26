'use strict';
// Compare the actual original/exported scenario movement-table initialization helper.
// Verifies func_00101DDC invokes lc_movement_setup and executes native copy, storm column, and bounds.
const assert = require('node:assert/strict');
const { FloatMips } = require('./float-mips.cjs');
const { readRom, readLayout, loadOverlay, loadClassAndOverflow, findMovementData } = require('./support/shiftable-rom.cjs');

const candidatePath = process.argv[2], originalPath = process.argv[3];
const candidate = readRom(candidatePath), original = readRom(originalPath);
const layout = readLayout(candidatePath);
const moveData = findMovementData(candidate);
assert.ok(moveData && moveData.setupEntry >= 0x80243db0, 'LCMOVD02 and lc_movement_setup entry present');
const rows = moveData.rows, initial = moveData.initial, working = moveData.working;
assert(rows >= 8);

// Verify func_00101DDC actually calls lc_movement_setup in the compiled candidate ROM.
const expectedJal = (0x0c000000 | ((moveData.setupEntry >>> 2) & 0x3ffffff)) >>> 0;
let foundJal = false;
{
    const mCheck = new FloatMips();
    mCheck.ram = new Uint8Array(0x800000);
    loadOverlay(mCheck, candidate, 7, 0x801ad5a0, 0x101ce0, 0x145210);
    loadClassAndOverflow(mCheck, candidate, layout);
    const fnRow = layout && layout.symbols ? layout.symbols.find(r => r[2] === 'func_00101DDC') : null;
    const fnVram = fnRow ? (fnRow[7] >>> 0) : 0x801ad69c;
    const fnSize = fnRow ? (fnRow[9] >>> 0) : 4388;
    for (let off = 0; off + 4 <= fnSize; off += 4) {
        if (mCheck.r32(fnVram + off) === expectedJal) {
            foundJal = true;
            break;
        }
    }
}
assert.ok(foundJal, 'Compiled func_00101DDC must emit JAL lc_movement_setup');

function run(image, key, flag, expanded) {
    const m = new FloatMips();
    m.ram = new Uint8Array(0x800000);
    m.load(0x80070000, image.subarray(0x400, 0x2f000));
    loadOverlay(m, image, 7, 0x801ad5a0, 0x101ce0, 0x145210);
    m.set('sp', 0x807ff000);
    if (expanded) loadClassAndOverflow(m, image, layout);
    const count = expanded ? rows : 8, src = expanded ? initial : 0x801eb318, dst = expanded ? working : 0x801f36d8;
    const pattern = Buffer.from(Array.from({ length: count * 64 }, (_, i) => (i * 37 + 17) & 255));
    m.load(src, pattern); m.load(dst, Buffer.alloc(count * 64, 0xa5));
    const tail = Buffer.from(m.ram.subarray(m.phys(dst + count * 64), m.phys(dst + count * 64) + 16));
    m.w8(0x8018f481, key); let queried = [];
    m.trap(0x80186210, c => { queried.push(c.get('a0')); c.set('v0', flag); });
    if (expanded) {
        m.call(moveData.setupEntry);
    } else {
        m.set('a0', 0x801eb318); m.set('a1', 0x801f36d8);
        m.call(0x801ae670, 0x801ae6f4);
    }
    const result = Buffer.from(m.ram.subarray(m.phys(dst), m.phys(dst) + count * 64));
    const expected = Buffer.from(pattern);
    if (flag && (key === 13 || key === 17)) for (let r = 0; r < count; r++) expected.writeUInt16BE(0xffff, r * 64 + 46);
    assert.deepEqual(result, expected, `table initialization ${key}/${flag}/${expanded}`);
    assert.deepEqual(Buffer.from(m.ram.subarray(m.phys(src), m.phys(src) + count * 64)), pattern, 'source remains intact');
    assert.deepEqual(Buffer.from(m.ram.subarray(m.phys(dst + count * 64), m.phys(dst + count * 64) + 16)), tail, 'no write beyond table');
    assert.equal(m.get('sp'), 0x807ff000, 'helper restores caller stack');
    return { table: result.subarray(0, 512), queried };
}
for (const key of [1, 13, 17]) for (const flag of [0, 1])
    assert.deepEqual(run(candidate, key, flag, true), run(original, key, flag, false));
console.log(`PASS original/exported movement setup: 6 scenario/flag cases, ${rows} rows, native copy, storm column, JAL lc_movement_setup verified, and bounds.`);
