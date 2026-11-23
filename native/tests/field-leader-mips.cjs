'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {Mips} = require('../../tests/lib/mips-interpreter.cjs');
const [original, edited, dataOffset, dataAddress, dataLength, ...templates] = process.argv.slice(2);

function load(file) {
    const rom = fs.readFileSync(file);
    if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
    const cpu = new Mips();
    cpu.ram = new Uint8Array(4 * 1024 * 1024);
    cpu.load(0x801f4030, rom.subarray(0x145210, 0x145280));
    cpu.load(0x801fcd50, rom.subarray(0x14df30, 0x14e148));
    if (file === edited)
        cpu.load(Number(dataAddress), rom.subarray(Number(dataOffset), Number(dataOffset) + Number(dataLength)));
    return cpu;
}
function graphic(cpu, id, mode) {
    cpu.set('a0', id);
    cpu.set('a1', mode);
    cpu.call(0x801f4030);
    return cpu.get('v0');
}
const before = load(original), after = load(edited);
assert.equal(graphic(before, 22, 0), 0x100);
for (let id = 0; id < 165; ++id)
    for (const mode of [0, 1])
        assert.equal(graphic(after, id, mode), graphic(before, id, mode), 'retail class ' + id);
templates.forEach((source, i) =>
    assert.equal(graphic(after, 165 + i, 0), graphic(before, Number(source), 0), 'added class ' + i));
