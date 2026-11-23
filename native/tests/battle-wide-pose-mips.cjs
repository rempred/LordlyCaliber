'use strict';
// Execute the exported battle pose player and class record reader. Only resource
// lookup and the two memory-fill services are supplied by the fixture.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');
const rom = fs.readFileSync(process.argv[2]);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
const m = new FloatMips();
m.load(0x801ad5a0, rom.subarray(0x1f0a30, 0x213b10));
const parent = 0x80300000, child = parent + 0x200, state = child + 0x44;
const bankAddress = 0x80330000, stack = 0x803ff000;
m.w32(parent, child);
m.w32(state + 0x4c, child);
m.w32(child + 0x40, parent);
let identity, flags;
m.trap(0x801be138, c => {
    assert.deepEqual([c.get('a0'), c.get('a1'), c.get('a2'), c.get('a3')],
                     [identity, identity, flags >> 1, flags & 1]);
    c.set('v0', 1);
});
m.trap(0x801c2ce4, c => c.set('v0', bankAddress));
m.trap(0x8009c970, c => c.load(c.get('a0'), Buffer.alloc(c.get('a2'), c.get('a1') & 255)));
m.trap(0x80093380, c => c.load(c.get('a0'), Buffer.alloc(c.get('a1'))));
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
    m.call(0x801adcbc);
    assert.equal(m.get('sp'), stack);
    return m.r16(state + 10);
}
function makeBank(programs) {
    const header = Buffer.alloc(programs.length * 4);
    let at = header.length;
    programs.forEach((p, i) => { header.writeUInt32BE(at, i * 4); at += p.length; });
    return Buffer.concat([header, ...programs.map(p => Buffer.from(p))]);
}
const programs = Array.from({length: 258}, () => [0]);
programs[0] = [2, 1, 77, 2, 4, 0];
programs[5] = [2, 21, 45, 1, 4, 22, 0, 1];
programs[256] = [2, 21, 57, 1, 2, 22, 5, 0];
programs[11] = [2, 1, 11, 2, 22, 1, 1];
programs[257] = [2, 1, 17, 2, 0];
const sample = makeBank(programs);
start(sample, 5);
for (let i = 0; i < 12; i++) assert.equal(advance(), [301, 301, 313][i % 3], 'loop tick ' + i);
start(sample, 11);
assert.deepEqual(Array.from({length: 4}, advance), [11, 17, 77, 77]);
console.log('Battle player repeated a two-program loop four times and finished a separate two-program one-shot.');
// Optional authored fixture consists of an exported bank and the independently
// expected frame holds. Both files are local; no game data ships with the test.
for (let i = 3; i < process.argv.length; i += 2) {
    const bank = fs.readFileSync(process.argv[i]);
    const {pose, frames, classId, bodyFlags, loop = true} = JSON.parse(fs.readFileSync(process.argv[i + 1]));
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
    console.log(process.argv[i] + ': ' + (loop ? 'three cycles' : 'one pass then idle') +
                ' of ' + frames.length + ' authored frames.');
}
