"use strict";
// Linked supply routines with controlled map positions and item services.
const assert = require("node:assert/strict");
const {FloatMips} = require("./float-mips.cjs");
const {readRom, readLayout, symbolAddress, loadOverlay, loadClassAndOverflow} = require("./support/shiftable-rom.cjs");
const romPath = process.argv[2];
const rom = readRom(romPath);
const layout = readLayout(romPath);
const owner = require("../game/movement/owners.json").owners.find(o => o.parts[0].start === 0x124520);
const bindings = owner.bindings;
const m = new FloatMips();
m.ram = new Uint8Array(0x800000);
const header = rom.indexOf("LC07CAPA", 0x2800000);
assert.ok(header >= 0);
const base = rom.readUInt32BE(header + 24);
m.load(0x80070000, rom.subarray(0x400, 0x2f000));
m.load(0x8016af80, rom.subarray(0x40e80, 0x66e10));
loadOverlay(m, rom, 7, 0x801ad5a0, 0x101ce0, 0x145210);
loadClassAndOverflow(m, rom, layout);
const entryNames = {0x124520: "func_00124520", 0x12469c: "func_0012469C", 0x124b98: "func_00124B98"};
const unit = 0x80600000, output = unit + 256, grid = output + 64;
function run(start, ...args) {
    m.set("sp", 0x807ff000);
    [unit, ...args].forEach((v, i) => m.set("a" + i, v));
    const part = owner.parts.find(p => p.start === start);
    m.call(symbolAddress(layout, entryNames[start], part.address));
    assert.equal(m.get("sp"), 0x807ff000);
    return m.get("v0");
}
m.w8(unit + 4, 30);
m.w8(unit + 0xbb, 1);
for (const [id, tag] of [[144, 1], [7, 2]]) {
    m.w8(base + 0x3400 + id, tag);
    m.w16(base + id * 52 + 22, 120);
    m.w16(base + id * 52 + 24, 30);
}
assert.equal(run(0x124520, 1, 144), 1);
assert.equal(run(0x124520, 1, 7), 0);
m.w8(unit + 4, 0);
m.w16(0x80193bc0 + 7 * 56 + 22, 120);
m.w16(0x80193bc0 + 7 * 56 + 24, 30);
assert.equal(run(0x124520, 1, 7), 1);
assert.equal(run(0x124520, 1, 144), 0);
m.w8(unit + 4, 30);
m.w32(bindings.D_801F1070, 1);
m.w32(bindings.D_801F361C, 1);
m.w32(bindings.lc_stage_grids, grid);
m.w8(bindings.D_8018F481, 0x27);
m.writeFloat(bindings.D_801F0D98 + 8, 64);
m.writeFloat(bindings.D_801F0D98 + 12, 64);
m.trap(bindings.func_0012EA80, c => {
    const out = c.get("a1");
    [2, 0, 3].forEach((v, i) => c.writeFloat(out + i * 4, v));
});
m.trap(bindings.func_0013A558, c => c.w8(c.get("a3"), 0));
m.w32(unit + 0x70, 2);
assert.equal(run(0x12469c, output), 0xffffffff);
m.w32(unit + 0x70, Number(process.argv[3]));
m.w8(grid + 194, 1);
assert.equal(run(0x12469c, output), 0);
assert.equal(m.readFloat(output + 8), 3);
for (const name of ["func_00123E38", "func_00124018", "func_00124328", "func_001072B8"])
    m.trap(bindings[name], c => c.set("v0", 0));
m.trap(bindings.func_0012DA10, c => c.set("v0", 1));
const slot = base + 0x3800 + 30 * 25 + 2;
m.w8(slot, 7);
assert.equal(run(0x124b98), 0);
m.w8(slot, 144);
assert.equal(run(0x124b98), 4);
assert.equal(m.r32(unit + 0x58), 194);
console.log("PASS supply thresholds, player controls, custom flight routing and tagged return orders");
