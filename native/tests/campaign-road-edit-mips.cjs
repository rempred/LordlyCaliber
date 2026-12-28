'use strict';
const bindings = require('../game/campaign/owners.json').symbols;
const {parseLayout, loadScope, loadOverflow, readShiftableManifest} = require('./support/linked-layout.cjs');
const fs = require('node:fs'), assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');
const read = p => { const b = fs.readFileSync(p); if (b.readUInt32BE(0) === 0x37804012) b.swap16(); return b; };
const romPath = process.argv[2];
const rom = read(romPath), original = read(process.argv[3]);
const manifest = readShiftableManifest(rom);
assert.ok(manifest && manifest.campaignDataRom && manifest.campaignDataSize, 'Wave A LCCAMPD2 manifest required');
const layout = parseLayout(romPath + '.layout.json');
assert.ok(layout, 'Shiftable linked layout sidecar required');
const h = manifest.campaignDataRom;
assert.equal(rom.toString('ascii', h, h + 8), 'LCCAMPD2');
const dataRom = rom.readUInt32BE(h + 12), dataSize = rom.readUInt32BE(h + 16);
const count = rom.readUInt32BE(h + 20), roads = rom.readUInt32BE(h + 24), dots = rom.readUInt32BE(h + 28);
const dataBase = 0x801b0000, bendCapacity = 14, stride = bendCapacity * 4;
const SCOPE_40E80 = 'slab:cold-boot-loader-00040e80';
const SCOPE_79730 = 'slab:cold-boot-loader-00079730';
const sym79 = a => layout.sym(a, SCOPE_79730);
const fnApplyNodes = layout.byName.get('lc_campaign_apply_nodes');
const fnRoadOpen = layout.byName.get('lc_campaign_road_open');
const fnFindSigned = layout.byName.get('world_map_find_signed_path') || sym79(0x8019ec78);
const fnPrepareRoad = layout.byName.get('lc_campaign_prepare_road');
const fnMoreRoad = layout.byName.get('lc_campaign_more_road');
const fnDrawPaths = layout.byName.get('world_map_draw_paths') || sym79(0x801a347c);
assert.ok(fnApplyNodes && fnRoadOpen && fnFindSigned && fnPrepareRoad && fnMoreRoad && fnDrawPaths);

function machine() {
  const m = new FloatMips();
  m.load(0x80070c00, original.subarray(0x1000, 0x2f000));
  m.load(0x80163910, rom.subarray(0x39810, 0x66e10));
  loadScope(m, rom, layout, SCOPE_40E80, 0x8016af80, 0x40e80, 0x66e10);
  m.load(0x80197b70, rom.subarray(0x76b00, 0x87200));
  loadScope(m, rom, layout, SCOPE_79730, 0x8019a7a0, 0x79730, 0x87200);
  loadOverflow(m, rom, layout);
  m.load(dataBase, rom.subarray(dataRom, dataRom + dataSize));
  m.load(bindings.world_path_flags, Buffer.alloc(5, 255));
  m.load(bindings.world_node_states, Buffer.alloc(10, 0x55));
  m.set('sp', 0x807ff000);
  m.call(fnApplyNodes);
  return m;
}
const m = machine();
for (let id = 1; id <= count; id++) {
  m.set('a0', id); m.call(fnRoadOpen);
  assert.equal(m.get('v0'), id === 1 ? 0 : 1);
  const a = m.r8(roads + (id - 1) * 2), b = m.r8(roads + (id - 1) * 2 + 1);
  if (!a) { assert.equal(b, 0); continue; }
  for (const [from, to, expected] of [[a, b, id], [b, a, -id]]) {
    m.set('a0', from); m.set('a1', to); m.call(fnFindSigned);
    assert.equal(m.get('v0') | 0, expected);
  }
}
m.set('a0', original[0x858e4]); m.set('a1', original[0x858e5]); m.call(fnFindSigned);
assert.equal(m.get('v0'), 0, 'removed connection cannot be selected');
const pos = id => [rom.readInt16BE(dataRom + 6096 + (id - 1) * 8), rom.readInt16BE(dataRom + 6096 + (id - 1) * 8 + 2)];
for (const direction of [1, -1]) {
  const tm = machine(), ctx = 0x80740000, id = 2, a = tm.r8(roads + 2), b = tm.r8(roads + 3);
  const from = direction > 0 ? a : b, to = direction > 0 ? b : a;
  tm.w32(bindings.world_map_context, ctx);
  tm.w8(ctx + 0x5f, 0x5a); tm.w8(ctx + 0xa0, 0xa5);
  tm.w8(ctx + 0xa1, from); tm.w8(ctx + 0xa2, to); tm.w8(ctx + 0xe1, (id * direction) & 0xff);
  tm.w8(ctx + 0xe2, 0); tm.w8(ctx + 0xe4, 0);
  const flags = Buffer.from(tm.ram.subarray(tm.phys(bindings.world_path_flags), tm.phys(0x80196a93)));
  tm.call(fnPrepareRoad, 0x80000100, 100000);
  const shape = [];
  for (let n = 0; n < bendCapacity; n++) {
    const x = tm.r16(dots + stride + n * 4), y = tm.r16(dots + stride + n * 4 + 2);
    if (x) shape.push([x, y]);
  }
  if (direction < 0) shape.reverse();
  const points = []; let pages = 0;
  for (;;) {
    const start = tm.r8(ctx + 0xe4), page = []; let end = start;
    for (; end < 16; end++) {
      const x = tm.r16(ctx + 0x60 + end * 2), y = tm.r16(ctx + 0x80 + end * 2);
      if (!x) break;
      page.push([x, y]);
    }
    assert(end < 16, 'page has a terminator inside the native buffer');
    if (pages) assert.deepEqual(page[0], points.at(-1), 'sections meet at the same position');
    points.push(...(pages ? page.slice(1) : page)); pages++;
    assert(pages <= 2, 'at most two seven-bend sections');
    tm.w8(ctx + 0xe4, end - 1);
    tm.call(fnMoreRoad, 0x80000100, 100000);
    if (!tm.get('v0')) break;
    assert.equal(tm.r8(ctx + 0xe4), 1, 'continued page bypasses native road reinitialization');
  }
  assert.deepEqual(points, [pos(from), ...shape, pos(to)], 'native travel consumes every bend in order');
  assert.equal(pages, shape.length > 7 ? 2 : 1);
  assert.equal(tm.r8(ctx + 0x5f), 0x5a); assert.equal(tm.r8(ctx + 0xa0), 0xa5);
  assert.equal(tm.r8(ctx + 0xa1), from); assert.equal(tm.r8(ctx + 0xa2), to); assert.equal(tm.r8(ctx + 0xe2), 0);
  assert.deepEqual(Buffer.from(tm.ram.subarray(tm.phys(bindings.world_path_flags), tm.phys(0x80196a93))), flags, 'section handoff leaves availability/story state alone');
}
const ctx = 0x80740000;
m.w32(bindings.world_map_context, ctx); m.w32(ctx + 4, 0x80600000);
const rendered = [];
m.trap(sym79(bindings.world_load_texture), () => {});
m.trap(sym79(bindings.world_draw_dot), () => rendered.push([m.get('a0'), m.get('a1'), m.get('a2')]));
m.set('a0', 0); m.set('a1', 0); m.call(fnDrawPaths, 0x80000100, 2000000);
const expected = [];
const directory = rom.readUInt32BE(h + 64), display = rom.readUInt32BE(h + 68);
for (let r = 0; r < count; r++) {
  for (let n = m.r32(directory + r * 4); n < m.r32(directory + (r + 1) * 4); n++)
    expected.push([m.r16(display + n * 4), m.r16(display + n * 4 + 2), 5]);
}
assert(m.r32(directory + 8) - m.r32(directory + 4) > 7, 'stretched road submits additional visible dots');
assert.deepEqual(rendered, expected, 'renderer draws changed points and no removed connection');
console.log('PASS: removed-road availability/lookup, retained connection lookup, native travel over edited dots in both directions, and actual native dot-render submissions.');
