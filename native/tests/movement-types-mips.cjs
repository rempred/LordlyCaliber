'use strict';
// Original entry points in an exported ROM. Terrain interpolation/height and
// unrelated save-name fixups are controlled; movement math, priority and the
// movement-cache reconstruction execute as exported MIPS instructions.
const path = require('node:path'), assert = require('node:assert/strict');
const editor = path.resolve(__dirname, '../..');
const { FloatMips } = require(path.join(editor, 'native/tests/float-mips.cjs'));
const { readRom, readManifest, readLayout, symbolAddress, loadOverlay, loadClassAndOverflow, findMovementData } = require('./support/shiftable-rom.cjs');
const owners = require('../game/accepted/rom-owners.json');
const { member } = require('../tools/lib/accepted-member.cjs');

const candidatePath = process.argv[2], originalPath = process.argv[3];
const candidate = readRom(candidatePath), original = readRom(originalPath);
const layout = readLayout(candidatePath);
const manifest = readManifest(candidate);
assert.ok(manifest && manifest.movementTypes, 'LCBF0001 movementTypes present');
const model = manifest.movementTypes;
assert.equal(model.types['8'].name, 'Scout');
assert.equal(model.types['8'].baseSpeed, 60);
const moveData = findMovementData(candidate);
assert.ok(moveData, 'LCMOVD02 movement data table present in LC05CLAS');
assert.ok(moveData.rows >= 13 && moveData.count >= 12);

const unit = 0x80600000, grid = 0x80610000, record = 0x80620000;
function source(start) {
    const { g, text } = member(owners, start);
    return { address: text[0].address, bindings: g.bindings };
}
function machine(rom, isCandidate) {
    const m = new FloatMips();
    m.ram = new Uint8Array(0x800000);
    m.load(0x80070000, rom.subarray(0x400, 0x2f000));
    m.load(0x8016af80, rom.subarray(0x40e80, 0x66e10));
    loadOverlay(m, rom, 7, 0x801ad5a0, 0x101ce0, 0x145210);
    loadClassAndOverflow(m, rom, isCandidate ? layout : null);
    m.load(0x801f36d8, rom.subarray(0x13fa58, 0x13fc58));
    m.set('sp', 0x807ff000);
    return m;
}
function step(rom, isCandidate, type, terrain, group, curve, destination = 5) {
    const m = machine(rom, isCandidate);
    m.load(grid, Buffer.alloc(4096, terrain));
    m.w8(0x800e7ac3, 0);
    m.w32(0x800e7a90, grid);
    for (const [a, v] of [[0x801f0d98, 0], [0x801f0d9c, 0], [0x801f0da0, 64], [0x801f0da4, 64]]) m.writeFloat(a, v);
    m.w32(unit + 0x70, type); m.w32(unit + 0x24, 1);
    for (const [a, v] of [[8, 1], [16, 1], [0x28, destination], [0x30, 1]]) m.writeFloat(unit + a, v);
    const routine = source(group ? 0x12c788 : 0x125460);
    const fnAddr = isCandidate ? symbolAddress(layout, group ? 'func_0012C788' : 'func_00125460', routine.address) : routine.address;
    let heights = [];
    for (const key of ['func_000F315C', 'func_000F3428'])
        if (routine.bindings[key]) m.trap(routine.bindings[key], c => { heights.push(key); c.setSingle(0, 0); });
    if (curve) {
        m.w32(unit + 0xa4, record);
        m.writeFloat(record + 0x18, 0.01);
        m.writeFloat(record + 0x1c, 0.2);
        m.trap(routine.bindings.func_0011AB74, c => { m.writeFloat(c.get('a2'), 2); m.writeFloat(c.get('a3'), 1); });
    }
    m.set('a0', 0); m.set('a1', unit); m.set('a2', group); m.set('a3', 0);
    m.call(fnAddr);
    return { value: m.readFloat(curve ? record + 0x1c : unit + 8), heights };
}

let cases = 0;
for (const type of [1, 2, 3, 4, 5, 6]) for (const terrain of [1, 3, 5, 7]) for (const group of [0, 1, 5]) for (const curve of [false, true]) {
    assert.deepEqual(step(candidate, true, type, terrain, group, curve), step(original, false, type, terrain, group, curve), `retail ${type}/${terrain}/${group}/${curve}`);
    cases++;
}
for (const [terrain, cost] of [[1, 1], [5, 4], [7, 8]]) for (const group of [0, 1, 3, 5]) for (const curve of [false, true]) {
    const factor = 60 - (group ? cost * 2 * 10 / (11 - group) : cost * 2);
    const expected = curve ? 0.2 + 0.01 * factor / 100 : 1 + (3 / 256) * factor / 100;
    const actual = step(candidate, true, 8, terrain, group, curve);
    assert.ok(Math.abs(actual.value - expected) < 2e-7, `Scout ${terrain}/${group}/${curve}: ${actual.value}/${expected}`);
    cases++;
}
for (const curve of [false, true]) {
    assert.deepEqual(step(candidate, true, 9, 5, 0, curve), step(original, false, 1, 5, 0, curve), 'Copied Sky retains flying height');
    cases++;
}
for (const group of [0, 1, 5]) {
    const actual = step(candidate, true, 10, 1, group, false, 1.015);
    assert.ok(Math.abs(actual.value - 1.015) < 1e-6, 'Fast type must stop at the waypoint');
    cases++;
}
// Movement availability checks the physical kind, including custom immobile IDs.
for (const type of [2, 7, 11]) {
    const m = machine(candidate, true);
    m.w32(0x801f367c, 1); m.w32(0x801f0cb0, unit); m.w32(unit, 2); m.w8(unit + 4, 30);
    m.w32(unit + 0x70, type); m.w8(0x8018f481, 1); m.w32(0x801f0de0, 0);
    m.call(symbolAddress(layout, 'func_0010756C', 0x801ad5a0 + 0x10756c - 0x101ce0));
    assert.equal(m.r32(unit) & 0x40000, type === 2 ? 0x40000 : 0);
    cases++;
}
// Flying types bypass ground-region restrictions when seeking supplies.
for (const type of [1, 9]) {
    const m = machine(candidate, true), r = source(0x12469c);
    m.w32(0x801f1070, 1); m.w32(0x801f361c, 1); m.w8(0x8018f481, 0x27); m.w16(0x801951cc, 4);
    m.w8(0x800e7ac3, 0); m.w32(0x800e7a90, grid); m.load(grid, Buffer.alloc(4096, 1));
    m.w32(unit + 0x70, type);
    m.writeFloat(0x801f0d98, 0); m.writeFloat(0x801f0d9c, 0); m.writeFloat(0x801f0da0, 64); m.writeFloat(0x801f0da4, 64);
    let groundQueries = 0;
    m.trap(r.bindings.func_0012EA80, c => { m.writeFloat(c.get('a1'), 1); m.writeFloat(c.get('a1') + 4, 0); m.writeFloat(c.get('a1') + 8, 1); });
    m.trap(r.bindings.func_0013A558, c => { groundQueries++; m.w8(c.get('a3'), 1); });
    m.set('a0', unit); m.set('a1', record);
    m.call(symbolAddress(layout, 'func_0012469C', r.address));
    assert.equal(m.get('v0'), 0); assert.equal(groundQueries, 0);
    cases++;
}
const m = machine(candidate, true);
[8, 2, 1, 0].forEach((v, i) => m.set('a' + i, v));
m.w32(m.get('sp') + 16, 0);
m.call(symbolAddress(layout, 'army_resolve_squad_movement_type', 0x8016b088));
assert.equal(m.get('v0'), 8);
cases++;
// Battle callers receive the original physical behavior, Army aggregation the custom ID.
m.set('a0', 5); m.set('a1', 5);
m.call(symbolAddress(layout, 'class_get_movement_type', 0x8016dbd8));
assert.equal(m.get('v0'), 2);
cases++;
const army = source(0xbd154), heap = 0x80670000;
m.load(army.address, candidate.subarray(0xbd154, 0xbd268));
m.w32(0x80196af8, heap);
m.load(heap + 0x117c, Buffer.alloc(54, 255));
m.w8(heap + 0x117c + 4, 1);
m.w8(0x80193bc0 + 56 + 17, 5); m.w8(0x80193bc0 + 56 + 18, 5);
m.set('a0', 0);
m.call(symbolAddress(layout, 'army_org_get_squad_movement_type', army.address));
assert.equal(m.get('v0'), 8);
cases++;
// The normal save load callback reconstructs the derived 3-bit movement caches.
const loader = source(0x42dc4); let decoded = false;
for (const [key, address] of Object.entries(loader.bindings))
    if (/^func_|boot_bitstream/.test(key)) m.trap(address, c => c.set('v0', 0x80680000));
m.trap(loader.bindings.boot_bitstream_descriptor_decode, () => {
    decoded = true;
    m.w8(0x801971f0 + 25 + 1, 1); m.w8(0x801971f0 + 25 + 2, 1); m.w8(0x801971f0 + 25 + 24, 0);
    m.w8(0x801969b8 + 1, 1); m.load(0x801969b8 + 2, Buffer.from([1, 255, 255, 255, 255])); m.w8(0x801969b8 + 9, 0);
});
m.set('a0', 0x80690000);
m.call(symbolAddress(layout, 'func_00042dc4', loader.address));
assert.ok(decoded); assert.equal(m.r8(0x801971f0 + 25 + 24), 8); assert.equal(m.r8(0x801969b8 + 9), 8);
cases++;
console.log(`PASS ${cases} exported movement cases: retail parity, Scout terrain/group speeds, copied Sky, mixed priority, battle/Army lookup separation and normal-load cache restoration.`);
