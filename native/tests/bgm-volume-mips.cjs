'use strict';
// Executes exported Master BGM Volume (func_00012f64 at z64 0x012F64 / RAM 0x80082B64)
// on the MIPS interpreter across 0%, 50%, and 100% ROMs, proving:
//   1. Song channels (unk78 == 0) scale linearly (0% -> 0, 50% -> ~50%, 100% -> retail).
//   2. Sound effects (unk78 != 0) remain bit-identical to retail at every BGM volume.
//   3. Sound Test (D_800E810E == 16) plays song channels at full retail volume even at 0%.
//   4. Fade divisor (unk10 != -1) executes divu cleanly without corrupting voice/pan calls.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const { Mips } = require('./support/mips-interpreter.cjs');

function loadRom(p) {
    const b = fs.readFileSync(p);
    if (b.readUInt32BE(0) === 0x37804012) b.swap16();
    return b;
}

const rom0 = loadRom(process.argv[2]);
const rom50 = loadRom(process.argv[3]);
const rom100 = loadRom(process.argv[4]);

function runChannel(rom, { isSfx, soundTest, fadeNum = -1, fadeDen = 100 }) {
    const m = new Mips();
    m.ram = new Uint8Array(0x800000);
    m.load(0x80070000, rom.subarray(0x400, 0x2f000));

    const musState = 0x800b1808;
    const voicesBase = 0x80410000;
    const chanPtr = 0x80400000;

    m.w32(musState + 0x00, voicesBase);
    m.w32(musState + 0x10, 16666); // time
    m.w16(musState + 0x14, 26623); // fx_vol
    m.w16(musState + 0x16, 32767); // song_vol
    m.w16(0x800e810e, soundTest ? 16 : 0);

    m.w32(chanPtr + 0x10, fadeNum >>> 0);
    m.w32(chanPtr + 0x1c, fadeDen >>> 0);
    m.w32(chanPtr + 0x78, isSfx ? 0x8010a760 : 0);
    m.w16(chanPtr + 0x9e, 128);
    m.w16(chanPtr + 0xa0, 0xffff); // force volume call even when volume == 0
    m.w16(chanPtr + 0xb0, 128);
    m.w8(chanPtr + 0xbb, 128);
    m.w8(chanPtr + 0xbc, 127);
    m.w8(chanPtr + 0xbd, 64);
    m.w8(chanPtr + 0xbe, 0xff);   // force pan call
    m.w8(chanPtr + 0xc4, 127);

    let volCall = null, panCall = null;
    m.trap(0x80088410, c => { // func_00018810(voice, volume, time)
        volCall = { voice: c.get('a0') >>> 0, volume: c.get('a1') >>> 0, time: c.get('a2') >>> 0 };
    });
    m.trap(0x800882e0, c => { // func_000186e0(voice, pan)
        panCall = { voice: c.get('a0') >>> 0, pan: c.get('a1') >>> 0 };
    });

    const sp = 0x803fff00;
    m.r.fill(0);
    m.set('sp', sp);
    m.set('a0', chanPtr);
    m.set('a1', 3); // voice index 3 -> voicesBase + 84
    m.call(0x80082b64);
    assert.equal(m.get('sp'), sp);
    assert.ok(volCall, 'Expected func_00018810 volume call');
    assert.ok(panCall, 'Expected func_000186e0 pan call');
    assert.equal(volCall.voice, voicesBase + 3 * 28);
    assert.equal(volCall.time, 16666);
    assert.equal(panCall.voice, voicesBase + 3 * 28);
    assert.equal(panCall.pan, 64);
    return volCall.volume;
}

const song100 = runChannel(rom100, { isSfx: false, soundTest: false });
const song50 = runChannel(rom50, { isSfx: false, soundTest: false });
const song0 = runChannel(rom0, { isSfx: false, soundTest: false });
assert.ok(song100 > 10000, `Expected audible retail song volume, got ${song100}`);
assert.equal(song0, 0, '0% BGM must mute song channels');
assert.ok(Math.abs(song50 - Math.floor(song100 / 2)) <= 2,
    `50% BGM (${song50}) should be half of 100% (${song100})`);

const sfx100 = runChannel(rom100, { isSfx: true, soundTest: false });
const sfx50 = runChannel(rom50, { isSfx: true, soundTest: false });
const sfx0 = runChannel(rom0, { isSfx: true, soundTest: false });
assert.ok(sfx100 > 10000);
assert.equal(sfx50, sfx100, '50% BGM must not alter SFX volume');
assert.equal(sfx0, sfx100, '0% BGM must not alter SFX volume');

const test100 = runChannel(rom100, { isSfx: false, soundTest: true });
const test50 = runChannel(rom50, { isSfx: false, soundTest: true });
const test0 = runChannel(rom0, { isSfx: false, soundTest: true });
assert.equal(test100, song100);
assert.equal(test50, song100, 'Sound Test must play at full retail volume even at 50%');
assert.equal(test0, song100, 'Sound Test must play at full retail volume even at 0%');

const fade50 = runChannel(rom50, { isSfx: false, soundTest: false, fadeNum: 50, fadeDen: 100 });
assert.equal(fade50, Math.floor((song50 * 50) / 100), 'Fade division must apply cleanly after BGM scaling');

console.log(`PASS bgm-volume-mips: song(100%=${song100}, 50%=${song50}, 0%=${song0}), sfx=${sfx0}, soundTest=${test0}, fade50=${fade50}.`);
