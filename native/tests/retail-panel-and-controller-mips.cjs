'use strict';
// Exercise the display and scheduler interfaces on the supplied ROM. The caller
// supplies the overlay and records. Graphics submission and scheduling are observed services.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {FloatMips} = require('./float-mips.cjs');
const rom = fs.readFileSync(process.argv[2]);
if (rom.readUInt32BE() === 0x37804012) rom.swap16();
assert.equal(rom.readUInt32BE(), 0x80371240);
const stack = 0x803ff000, panel = 0x80310000, content = panel + 0x100;
const dl = 0x80320000, pixels = 0x80340000, palette = 0x80350000;
function runner(offset, length, address) {
    const m = new FloatMips();
    m.ram = new Uint8Array(0x400000);
    m.load(address, rom.subarray(offset, offset + length));
    m.set('sp', stack);
    return m;
}
function commands(m) {
    const end = m.r32(0x800e9ba0);
    assert.ok(end >= dl && end < dl + 4096 && (end - dl) % 8 === 0);
    const result = [];
    for (let p = dl; p < end; p += 8) result.push([m.r32(p), m.r32(p+4)]);
    return result;
}
function checkLabel(key, doubled) {
    const m = runner(0x52ae8, 2792, 0x8017cbe8);
    m.w32(0x800e9ba0, dl);
    m.w32(0x8018fdc0, 0x80300000);
    m.w32(0x803000c8, pixels);
    m.w32(0x803000cc, palette);
    m.w8(0x80187020, doubled);
    m.w32(panel+0x2c, 30); m.w32(panel+0x30, 40);
    m.w32(content+0x600, (key << 16) | 19);
    m.set('a0', panel); m.set('a1', content);
    const images = [];
    m.trap(0x8017bb50, c => images.push([c.get('a0')-pixels, c.get('a1'), c.get('a2')]));
    m.call(0x8017cbe8);
    const words = commands(m);
    const rect = words.filter(([w]) => w >>> 24 === 0xe4);
    if (!key || key > 4) {
        assert.deepEqual(images, []); assert.deepEqual(rect, []);
        return;
    }
    const [offset, pal, w, h] = [[0x1120,0x120,48,16],[0x12a0,0x140,48,8],
        [0xda0,0xe0,48,16],[0xf20,0x100,64,16]][key-1];
    assert.deepEqual(images, [[offset,w,h]]);
    assert.ok(words.some(([a,b]) => a >>> 24 === 0xfd && b === palette+pal));
    const [[last, first]] = rect;
    const unit = doubled ? 8 : 4;
    const xy = n => [(n >>> 12 & 4095)/unit, (n & 4095)/unit];
    const top = 40-h/2-1;
    assert.deepEqual([xy(first),xy(last)], [[36,top],[36+w-1,top+h]]);
}
function checkSquad(empty) {
    const m = runner(0x18d164, 2560, 0x80219584);
    const calls = [], squad = 2, member = 7, tactic = 3, strategyName = 0x80360000;
    // Secondary window, with no drag or swap in progress.
    m.w32(0x8021b588, panel-0x100); m.w32(0x8021b58c, panel);
    m.w32(0x8021b5b0, empty ? 255 : squad); m.w32(0x8021b5a8, 0xffffffff);
    m.w32(0x800e9ba0, dl); m.w16(panel+0x1a, 255);
    m.w32(panel+0x2c, 30); m.w32(panel+0x30, 40);
    const rec = 0x801971f0 + 25*squad;
    m.w8(rec, 17); m.w8(rec+2, member); m.w8(rec+23, tactic); m.w8(rec+24, 3);
    for (const target of [0x8017c4b4,0x802027dc,0x80200dd0,0x802001a8,0x80200a38,
        0x8020078c,0x80200f70,0x8016b070,0x80179034,0x802012d8]) {
        m.trap(target, c => {
            calls.push([target,c.get('a0'),c.get('a1'),c.get('a2')]);
            if (target === 0x8016b070) c.set('v0', strategyName);
        });
    }
    m.set('a0', panel); m.set('a1', 1); m.call(0x80219584);
    const text = calls.filter(([address]) => address === 0x80179034);
    if (empty) { assert.deepEqual(text, []); return; }
    assert.equal(calls.find(([address]) => address === 0x8016b070)[1], tactic);
    assert.equal(calls.find(([address]) => address === 0x8020078c)[1], 2);
    assert.deepEqual(text, [[0x80179034,strategyName,58,72],[0x80179034,0x80193bc0+56*member,58,56]]);
}
function checkTitle(format, stride) {
    const m = runner(0x2908cc, 428, 0x8023498c);
    const image = 0x80360000;
    m.w32(0x800e9ba0, dl); m.w16(image+4, 17); m.w16(image+6, 3); m.w8(image+3, format);
    m.set('a0', image);
    let drawn = false;
    m.trap(0x8022b980, c => {
        assert.deepEqual([c.get('a0'),c.get('a1'),c.get('a2')], [image,0,0]); drawn = true;
    });
    m.call(0x8023498c);
    assert.ok(drawn);
    assert.ok(commands(m).some(([w,p]) => w >>> 24 === 0xfd && p === image+8+3*stride));
}
function checkEffect(index) {
    const m = runner(0x2a7010, 80, 0x802377e0);
    const words = [0xbf400000,0x80000000,0x41680000], handle = 0x80367000;
    const callback = 0x80230100 + index*32;
    m.w32(0x80239110+index*4, callback);
    m.set('a0',index); words.forEach((w,i) => m.set('a'+(i+1),w));
    let requests = 0;
    m.trap(0x8020dd60, c => {
        assert.deepEqual([c.get('a0'),c.get('a1')],[callback,0]);
        assert.deepEqual(words.map((_,i) => c.r32(0x80220f68+4*i)), words);
        c.set('v0',handle); ++requests;
    });
    m.call(0x802377e0);
    assert.equal(requests,1); assert.equal(m.get('v0'),handle);
}
for (const doubled of [0,1]) for (const key of [0,1,2,3,4,5]) checkLabel(key,doubled);
checkSquad(false); checkSquad(true);
for (const [format, stride] of [[0,16],[1,24],[2,40],[3,80]]) checkTitle(format,stride);
for (let i=0;i<6;++i) checkEffect(i);
console.log('PASS panel label TLUTs and rectangles, squad display, title palette placement and positioned effect launch');
