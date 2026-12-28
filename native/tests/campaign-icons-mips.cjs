'use strict';
const bindings = require('../game/campaign/owners.json').symbols;
const {parseLayout, loadScope, loadOverflow, readShiftableManifest} = require('./support/linked-layout.cjs');
// Executes the complete Wave A location renderer. Texture setup/drawing services
// are captured; this checks its submissions, not final RDP pixels or gameplay.
const fs = require('node:fs'), assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');
function read(path) {
  const b = fs.readFileSync(path); if (b.readUInt32BE(0) === 0x37804012) b.swap16();
  assert.equal(b.readUInt32BE(0), 0x80371240); return b;
}
const romPath = process.argv[2];
const image = read(romPath), original = read(process.argv[3]);
const manifest = readShiftableManifest(image);
assert.ok(manifest && manifest.campaignDataRom && manifest.campaignDataSize, 'Wave A LCCAMPD2 manifest required');
const layout = parseLayout(romPath + '.layout.json');
assert.ok(layout, 'Shiftable linked layout sidecar required');
const h = manifest.campaignDataRom;
assert.equal(image.toString('ascii', h, h + 8), 'LCCAMPD2');
const dataRom = image.readUInt32BE(h + 12), dataSize = image.readUInt32BE(h + 16);
const dataBase = 0x801b0000, icons = dataBase + 4;
assert.deepEqual(image.subarray(dataRom + 4, dataRom + 9), Buffer.alloc(5, 255), 'exported fixture selects Castle for all 40 locations');
const SCOPE = 'slab:cold-boot-loader-00079730';
function render(edited, id, icon, state, tick) {
  const m = new FloatMips(), ctx = 0x80740000, art = 0x80600000, draw = 0x80640000;
  const sym = a => edited ? layout.sym(a, SCOPE) : a;
  m.load(0x80070c00, original.subarray(0x1000, 0x2f000));
  m.load(0x80163910, original.subarray(0x39810, 0x66e10));
  m.load(0x80197b70, original.subarray(0x76b00, 0x87200));
  if (edited) {
    loadScope(m, image, layout, SCOPE, 0x8019a7a0, 0x79730, 0x87200);
    loadOverflow(m, image, layout);
    m.load(dataBase, image.subarray(dataRom, dataRom + dataSize));
  }
  const worldLocs = sym(bindings.world_locations);
  for (let n = 0; n < 40; n++) { m.w16(worldLocs + n * 8, 0); m.w16(worldLocs + 2 + n * 8, 0); }
  m.w16(worldLocs + (id - 1) * 8, 100); m.w16(worldLocs + 2 + (id - 1) * 8, 120);
  m.load(bindings.world_node_states, Buffer.alloc(10, 0));
  m.w8(bindings.world_node_states + ((id - 1) >> 2), state << (((id - 1) & 3) * 2));
  m.load(0x80196a93, Buffer.alloc(5, 255));
  if (edited) { m.w32(dataBase + 12, 0); m.load(icons, Buffer.alloc(5, icon ? 255 : 0)); }
  else m.load(0x801a8218, Buffer.alloc(10, icon ? id : 0));
  m.w32(bindings.world_map_context, ctx); m.w32(ctx + 4, art); m.w32(ctx + 0x108, tick); m.w32(0x800e9ba0, draw);
  const textures = [], markers = [];
  m.trap(sym(bindings.world_load_texture), () => textures.push([m.get('a0') - art, m.get('a1') - art, m.get('a2'), m.get('a3')]));
  m.trap(sym(bindings.world_draw_dot), () => markers.push([m.get('a0'), m.get('a1'), m.get('a2')]));
  m.set('sp', 0x807ff000); m.set('a0', 0); m.set('a1', 0); m.call(sym(0x801a2d64), 0x80000100, 100000);
  assert.equal(m.get('sp'), 0x807ff000);
  const end = m.r32(0x800e9ba0); assert(end >= draw && end < draw + 4096);
  const commands = []; for (let a = draw; a < end; a += 4) commands.push(m.r32(a));
  return {textures, markers, commands};
}
let cases = 0;
for (let id = 1; id <= 40; id++) for (const icon of [0, 1]) for (const state of [0, 1, 2, 3]) for (const tick of [0, 12, 24, 36]) {
  const actual = render(true, id, icon, state, tick), expected = render(false, id, icon, state, tick);
  assert.deepEqual(actual, expected, `location ${id}, icon ${icon}, state ${state}, tick ${tick}`);
  if (state === 1) {
    assert.equal(actual.textures.length, 1);
    assert.equal(actual.textures[0][0], icon ? 0x140 : 0x100);
    if (icon) assert.equal(actual.textures[0][1], 0xf68);
  }
  cases++;
}
console.log(`PASS: ${cases} native renderer comparisons: all 40 locations, Flag/Castle, four game states, animation frames, texture and display-list submissions. No full-console pixel claim.`);
