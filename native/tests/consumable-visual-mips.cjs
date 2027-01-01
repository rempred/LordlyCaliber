'use strict';
// Executes newly exported C, including both actual menu activation owners.
const fs = require('fs'), assert = require('assert/strict');
const { Mips } = require('./support/mips-interpreter.cjs');
const { parseLayout, loadScope, loadOverflow } = require('./support/linked-layout.cjs');
// The map owner also contains camera math in other states. This test executes
// only integer item confirmation, but its prologue saves/restores FP registers.
// Model those memory instructions; leave FP arithmetic unsupported deliberately.
class MenuMips extends Mips {
  constructor() { super(); this.fp = Uint32Array.from({ length:32 }, (_, n) => 0x3f000000 + n); }
  exec(pc, next) {
    const word = this.r32(pc), op = word >>> 26;
    if (![49, 53, 57, 61].includes(op)) return super.exec(pc, next);
    const base = this.r[(word >>> 21) & 31], ft = (word >>> 16) & 31, at = (base + ((word << 16) >> 16)) >>> 0;
    if (op === 49) this.fp[ft] = this.r32(at);
    if (op === 57) this.w32(at, this.fp[ft]);
    if (op === 53 || op === 61) {
      assert.equal(ft & 1, 0, 'FR=0 double register pairs are even');
      if (op === 53) { this.fp[ft + 1] = this.r32(at); this.fp[ft] = this.r32(at + 4); }
      else { this.w32(at, this.fp[ft + 1]); this.w32(at + 4, this.fp[ft]); }
    }
    return [next >>> 0, (next + 4) >>> 0];
  }
}
const rom = fs.readFileSync(process.argv[2]);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
const layout = fs.existsSync(process.argv[2] + '.layout.json') ? parseLayout(process.argv[2] + '.layout.json') : null;
const fixture = JSON.parse(fs.readFileSync(process.argv[3], 'utf8'));
const nativePixels = Buffer.from(fixture.pixels, 'hex'), nativePalettes = Buffer.from(fixture.palettes, 'hex');
const descriptor = 0x27c5400, offset = rom.readUInt32BE(descriptor + 12), address = rom.readUInt32BE(descriptor + 16), size = rom.readUInt32BE(descriptor + 20);
const data = rom.subarray(offset, offset + size), entry = data.readUInt32BE(24);
assert.ok(entry >= address && entry < address + size);
assert.equal(rom.readUInt32BE(descriptor + 8), 3);
const tail = rom.readUInt32BE(descriptor + 28), json = tail + rom.readUInt32BE(descriptor + 40);
const model = JSON.parse(rom.subarray(json, json + rom.readUInt32BE(descriptor + 44)));
const pixels = 0x80510000, palettes = 0x80512000, resourcePointers = 0x80513000, ui = 0x80520000;
assert.ok(address + size < pixels, 'test buffers do not overlap the runtime');
function cpu() {
  const m = new MenuMips();
  m.ram = new Uint8Array(0x800000);
  loadScope(m, rom, layout, 'slab:cold-boot-loader-00040e80', 0x8016af80, 0x40e80, 0x66e10);
  loadScope(m, rom, layout, 'slab:loader-dma-00087200', 0x8019a7a0, 0x87200, 0xddf60);
  loadScope(m, rom, layout, 'slab:scenario-loader-001a9290', 0x80214f80, 0x1a9290, 0x1b2670);
  loadOverflow(m, rom, layout);
  if (rom.subarray(0x5dc80, 0x5dc88).toString('ascii') === 'LC05CLAS') {
    const cOff = rom.readUInt32BE(0x5dc8c), cLen = rom.readUInt32BE(0x5dc90), cRam = rom.readUInt32BE(0x5dc98);
    m.load(cRam, rom.subarray(cOff, cOff + cLen));
  }
  m.load(address, data);
  if (!layout) for (const [at, ram] of [[0x41098, 0x8016b198], [0xc9850, 0x801dcdf0], [0x1a9290, 0x80214f80]]) m.load(ram, rom.subarray(at, at + 8));
  m.set('sp', 0x805ff000);
  m.load(pixels, Buffer.alloc(2872, 0x55)); m.load(palettes, nativePalettes);
  m.load(pixels, nativePixels);
  m.dmas = [];
  m.trap(0x8009da50, c => {
    const src = c.get('a0'), dst = c.get('a1'), length = c.get('a2');
    assert.equal((src | dst | length) & 15, 0);
    assert.ok(src >= tail && src + length <= json);
    c.dmas.push([dst, length]);
    c.load(dst, rom.subarray(src, src + length));
  });
  m.flushes = []; m.trap(0x80090140, c => c.flushes.push([c.get('a0'), c.get('a1')]));
  return m;
}
function bytes(m, at, length) { return Buffer.from(Array.from({ length }, (_, n) => m.r8(at + n))); }
function expected(m, id, pixelsAt = pixels, palettesAt = palettes) {
  const visual = model.visuals[id];
  assert.deepEqual(bytes(m, pixelsAt, 2048), visual ? Buffer.from(visual.pixels, 'base64') : nativePixels);
  const palette = Buffer.from(nativePalettes);
  if (visual) { Buffer.from(visual.palette, 'base64').copy(palette, 0); Buffer.from(visual.palette, 'base64').copy(palette, 96); }
  assert.deepEqual(bytes(m, palettesAt, 128), palette);
  assert.deepEqual(bytes(m, pixelsAt + 2048, 824), Buffer.alloc(824, 0x55), 'result artwork is untouched');
}
for (const [p, pal] of [[pixels, palettes], [pixels + 1, palettes], [pixels, palettes + 3]]) {
  const m = cpu(), direct = p === pixels && pal === palettes;
  m.load(p, Buffer.alloc(2872, 0x55)); m.load(p, nativePixels); m.load(pal, nativePalettes);
  let dirty = false;
  for (const id of [1, 2, 3, 1, 8]) {
    m.dmas = []; m.flushes = [];
    m.set('a0', id); m.set('a1', p); m.set('a2', pal); m.call(entry);
    expected(m, id, p, pal);
    const custom = !!model.visuals[id];
    if (!custom && !dirty) {
      assert.equal(m.dmas.length, 0);
      assert.equal(m.flushes.length, 0);
    } else {
      assert.equal(m.dmas.length, (direct ? 2 : 34) + Number(custom));
      if (direct) assert.deepEqual(m.dmas.slice(0, 2), [[p, 2048], [pal, 128]]);
      assert.deepEqual(m.flushes, direct ? (custom ? [[pal, 128]] : []) : [[p, 2048], [pal, 128]]);
    }
    dirty = custom;
  }
  assert.deepEqual(bytes(m, address, size), data);
}
// Army Management: confirm a single-target or squad item. Calls the full generated
// C9850 owner, while unrelated sound/UI routines are isolated as traps.
for (const group of [false, true]) {
  const m = cpu(), character = 0x80193bc0 + 56, inventory = 0x80193ac0 + 4;
  const id = group ? 3 : 2;
  m.w32(0x80196af8, ui); m.w16(ui + 0x122, group ? 4 : 3); m.w16(ui + 0x1bda, 0); m.w16(ui + 0x1bee, 1);
  m.w16(ui + 0x18a, 1); m.w16(0x800e8100, 0x8000); m.w32(ui + 0x1e28, resourcePointers);
  m.w32(resourcePointers, pixels); m.w32(resourcePointers + 4, palettes);
  m.load(ui + 0x1180, Buffer.from([1,255,255,255,255,255,255,255,255]));
  m.w16(inventory, id); m.w8(inventory + 3, 5); m.w16(character + 0x16, 500); m.w16(character + 0x18, 100);
  const owners = JSON.parse(fs.readFileSync(require('path').join(__dirname, '../game/consumables/tree-owners.json'))).owners;
  const owner = owners.find(o => /000c9850/i.test(o.name));
  for (const name of ['func_000bc7e4', 'func_000bc828', 'army_org_play_sound_effect']) m.trap(owner.bindings[name], () => {});
  m.call(0x801dcdf0); expected(m, id);
  assert.equal(m.r16(ui + 0x122), 5); if (!group) assert.equal(m.r32(ui + 0x24fc), 300);
  assert.equal(m.r16(character + 0x18), 100, 'visual selection does not prematurely apply healing');
  assert.equal(m.r8(inventory + 3), 4, 'one item is consumed');
  assert.equal(m.r32(resourcePointers), pixels); assert.equal(m.r32(resourcePointers + 4), palettes, 'heap ownership is retained');
}
// Unit menu on the mission map: native confirmation and effect preparation use
// the same item artwork, queue the native amount and preserve character state.
{
  const m = cpu(), item = 0x80513100, target = item + 2, character = 0x80193bc0 + 56;
  m.w32(0x8021e194, 0x100); m.w16(item, 2); m.w8(target, 1);
  m.w8(0x8019ee40, 0); m.w8(0x8021e3c3, 0); m.w16(0x8021e3b4, 0);
  m.w32(0x80214a6c, pixels); m.w32(0x80214eac, palettes);
  m.w16(character + 0x16, 500); m.w16(character + 0x18, 100);
  m.trap(0x801e027c, c => c.set('v0', 1)); m.trap(0x8020cda0, () => {});
  const queued = []; m.trap(0x8021dc08, c => queued.push([c.get('a0'), c.get('a2')]));
  m.set('a0', 0); m.set('a1', 0); m.set('a2', item); m.set('a3', target); m.call(0x80214f80);
  assert.deepEqual(m.fp, Uint32Array.from({ length:32 }, (_, n) => 0x3f000000 + n), 'callee restores FP registers');
  expected(m, 2); assert.deepEqual(queued, [[2, 300]]);
  assert.equal(m.r32(0x8021e194), 0x8000); assert.equal(m.r16(character + 0x18), 100);
}
console.log('Item visuals: independent copies, native restoration, icon preservation, cache writeback, Army confirmation and map preparation passed.');
