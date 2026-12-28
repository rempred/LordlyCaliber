'use strict';
const bindings = require('../game/campaign/owners.json').symbols;
const {parseLayout, loadScope, loadOverflow, readShiftableManifest} = require('./support/linked-layout.cjs');
// Execute the exported Wave A story list, reveal completion, flag helpers
// and renderer. No Testing-tab seeding is involved. Audio/drawing are captured.
const fs = require('node:fs'), assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');
const read = p => { const b = fs.readFileSync(p); if (b.readUInt32BE(0) === 0x37804012) b.swap16(); return b; };
const romPath = process.argv[2];
const rom = read(romPath), stock = read(process.argv[3]);
const manifest = readShiftableManifest(rom);
assert.ok(manifest && manifest.campaignDataRom && manifest.campaignDataSize, 'Wave A LCCAMPD2 manifest required');
const layout = parseLayout(romPath + '.layout.json');
assert.ok(layout, 'Shiftable linked layout sidecar required');
const h = manifest.campaignDataRom;
assert.equal(rom.toString('ascii', h, h + 8), 'LCCAMPD2');
const dataRom = rom.readUInt32BE(h + 12), dataSize = rom.readUInt32BE(h + 16);
const count = rom.readUInt32BE(h + 20), roads = rom.readUInt32BE(h + 24);
const dataBase = 0x801b0000, flagsAddress = dataBase + 28, ctx = 0x80740000, list = 0x80720000;
const SCOPE_40E80 = 'slab:cold-boot-loader-00040e80';
const SCOPE_79730 = 'slab:cold-boot-loader-00079730';
const sym40 = a => layout.sym(a, SCOPE_40E80);
const sym79 = a => layout.sym(a, SCOPE_79730);
const fnRoadOpen = layout.byName.get('lc_campaign_road_open');
const fnWriteVis = layout.byName.get('world_map_write_path_visibility') || sym79(0x8019e96c);
const fnReadCmd = layout.byName.get('world_map_read_path_command') || sym79(0x8019ea3c);
const fnFindSigned = layout.byName.get('world_map_find_signed_path') || sym79(0x8019ec78);
const fnDrawPaths = layout.byName.get('world_map_draw_paths') || sym79(0x801a347c);
const fnSetFlag = layout.byName.get('world_map_set_path_flag') || sym40(0x80172b68);
const fnTestFlag = layout.byName.get('world_map_test_path_flag') || sym40(0x80172bbc);
assert.ok(fnRoadOpen && fnWriteVis && fnReadCmd && fnFindSigned && fnDrawPaths && fnSetFlag && fnTestFlag);

function machine() {
  const m = new FloatMips();
  m.load(0x80070c00, stock.subarray(0x1000, 0x2f000));
  m.load(0x80163910, rom.subarray(0x39810, 0x66e10));
  loadScope(m, rom, layout, SCOPE_40E80, 0x8016af80, 0x40e80, 0x66e10);
  m.load(0x80197b70, rom.subarray(0x76b00, 0x87200));
  loadScope(m, rom, layout, SCOPE_79730, 0x8019a7a0, 0x79730, 0x87200);
  loadOverflow(m, rom, layout);
  m.load(dataBase, rom.subarray(dataRom, dataRom + dataSize));
  m.set('sp', 0x807ff000);
  m.w32(bindings.world_map_context, ctx);
  m.w32(ctx + 4, 0x80600000);
  m.trap(0x800ea604, () => {});
  m.trap(0x80093380, () => {});
  m.trap(layout.sym(0x80169c94), () => {}); // func_0003fb94
  return m;
}
const bytes = (m, a, n) => Buffer.from(m.ram.subarray(m.phys(a), m.phys(a) + n));
function state(m, id, value) { const at = bindings.world_node_states + ((id - 1) >> 2), shift = ((id - 1) & 3) * 2; m.w8(at, (m.r8(at) & ~(3 << shift)) | (value << shift)); }
function open(m, id) { m.set('a0', id); m.call(fnRoadOpen); return m.get('v0'); }
function story(m, a, b, value) {
  m.w32(0x80193a8c, list);
  m.load(list, Buffer.from([a, value ? 3 : 4, b, 3, 255]));
  m.call(fnReadCmd);
  const queued = m.r8(ctx + 0x312);
  if (queued) {
    m.set('a0', queued);
    m.set('a1', m.r8(ctx + 0x315));
    m.call(fnWriteVis);
  }
  return queued;
}
// Recreate the reported retail pair under a new ID.
{
  const m = machine();
  m.w8(bindings.world_node_states, 2);
  const before = bytes(m, bindings.world_node_states, 24);
  story(m, 35, 30, 1);
  assert.deepEqual(bytes(m, bindings.world_node_states, 24), before, 'story unlock must not overwrite location state');
}
assert.equal(rom.readUInt32BE(h + 8), 6, 'story-safe campaign format');
for (const [a, b] of [[0, 0], [0, 6], [6, 0], [41, 6], [6, 41], [255, 255], [6, 6]]) {
  const m = machine();
  m.set('a0', a); m.set('a1', b);
  m.call(fnFindSigned);
  assert.equal(m.get('v0'), 0, 'invalid locations must not match deleted road slots');
}
let storyCases = 0, removed = 0;
for (let id = 1; id <= count; id++) {
  const probe = machine(), a = probe.r8(roads + (id - 1) * 2), b = probe.r8(roads + (id - 1) * 2 + 1), flag = probe.r8(flagsAddress + id - 1);
  if (!a) { assert.equal(open(probe, id), 0); removed++; continue; }
  for (const reverse of [false, true]) for (const value of [0, 1]) {
    const m = machine();
    m.load(bindings.world_path_flags, Buffer.alloc(5, value ? 0 : 255));
    m.load(bindings.world_node_states, Buffer.alloc(24, 0x55));
    const before = bytes(m, bindings.world_path_flags, 29), expected = Buffer.from(before);
    assert.equal(story(m, reverse ? b : a, reverse ? a : b, value), id);
    if (flag) { const n = flag - 1, mask = 1 << (n & 7); expected[n >> 3] = (expected[n >> 3] & ~mask) | (value ? mask : 0); }
    assert.deepEqual(bytes(m, bindings.world_path_flags, 29), expected, `only owned road bit may change: ${id}`);
    assert.equal(open(m, id), flag ? value : 1);
    if (!flag) { state(m, a, 0); assert.equal(open(m, id), 0); state(m, a, 1); state(m, b, 0); assert.equal(open(m, id), 0); }
    storyCases++;
  }
}
// Deleted original pairs remain absent even when old saves have their bits set.
for (let id = 1; id <= 40; id++) {
  const a = stock[0x858e4 + (id - 1) * 2], b = stock[0x858e5 + (id - 1) * 2], m = machine();
  m.set('a0', a); m.set('a1', b); m.call(fnFindSigned);
  if (m.get('v0')) continue;
  m.load(bindings.world_path_flags, Buffer.alloc(29, 0x55));
  const before = bytes(m, bindings.world_path_flags, 29);
  assert.equal(story(m, a, b, 1), 0);
  assert.deepEqual(bytes(m, bindings.world_path_flags, 29), before);
}
// Both resident VM helpers must stay safe without a world overlay or LCCAMPD2 loaded.
for (let id = 0; id < 256; id++) for (const value of [0, 1]) {
  const m = machine();
  m.load(0x8019a7a0, Buffer.alloc(0xdad0, 0xcc));
  m.load(dataBase, Buffer.alloc(dataSize, 0xcc));
  m.load(bindings.world_path_flags, Buffer.alloc(29, 0x55));
  const expected = bytes(m, bindings.world_path_flags, 29);
  if (id >= 1 && id <= 40) { const n = id - 1, mask = 1 << (n & 7); expected[n >> 3] = (expected[n >> 3] & ~mask) | (value ? mask : 0); }
  m.set('a0', id); m.set('a1', value); m.call(fnSetFlag);
  assert.deepEqual(bytes(m, bindings.world_path_flags, 29), expected);
  m.set('a0', id); m.call(fnTestFlag);
  assert.equal(m.get('v0'), id >= 1 && id <= 40 ? value : 0);
}
// Every reveal phase, each direction, opening and closing.
const directory = rom.readUInt32BE(h + 64), points = rom.readUInt32BE(h + 68);
let renders = 0;
for (let id = 1; id <= count; id++) for (const reverse of [0, 1]) for (const opening of [0, 1]) for (let phase = 0; phase < 7; phase++) {
  const m = machine(), draws = [];
  m.load(bindings.world_path_flags, Buffer.alloc(5, 0));
  m.load(bindings.world_node_states, Buffer.alloc(10, 0));
  m.w8(ctx + 0x312, id); m.w8(ctx + 0x313, reverse); m.w8(ctx + 0x314, phase); m.w8(ctx + 0x315, opening); m.w8(ctx + 0x316, 1);
  m.trap(sym79(bindings.world_load_texture), () => {});
  m.trap(sym79(bindings.world_draw_dot), () => draws.push([m.get('a0'), m.get('a1')]));
  m.set('a0', 0); m.set('a1', 0); m.call(fnDrawPaths, 0x80000100, 200000);
  const expected = [];
  let first = m.r32(directory + (id - 1) * 4), last = m.r32(directory + id * 4), n = last - first;
  if (reverse && opening) first += Math.floor(n * phase / 7);
  else if (reverse || opening) last = first + Math.ceil(n * (phase + 1) / 7);
  else first += Math.ceil(n * (phase + 1) / 7);
  if (m.r8(roads + (id - 1) * 2)) for (let p = first; p < last; p++) expected.push([m.r16(points + p * 4), m.r16(points + p * 4 + 2)]);
  assert.deepEqual(draws, expected, `reveal road ${id}, phase ${phase}, reverse ${reverse}, open ${opening}`);
  renders++;
}
console.log(`PASS: ${storyCases} native story open/close cases, ${removed} removed slots, all 256 resident command IDs, ${renders} native reveal renders; adjacent save state preserved.`);
