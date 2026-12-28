'use strict';
const bindings = require('../game/campaign/owners.json').symbols;
const {decodeLz} = require('./support/resources.cjs');
const {parseLayout, loadScope, loadOverflow, readShiftableManifest} = require('./support/linked-layout.cjs');
// Execute the Wave A event interpreter and world-map picker. UI rendering and
// full mission transitions are outside this instruction-level regression.
const fs = require('node:fs'), assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');
function read(file) { const b = fs.readFileSync(file); if (b.readUInt32BE(0) === 0x37804012) b.swap16(); assert.equal(b.readUInt32BE(0), 0x80371240); return b; }
const romPath = process.argv[2];
const image = read(romPath), original = read(process.argv[3] || romPath);
const manifest = readShiftableManifest(image);
assert.ok(manifest && manifest.campaignDataRom && manifest.campaignDataSize, 'Wave A LCCAMPD2 manifest required');
const layout = parseLayout(romPath + '.layout.json');
assert.ok(layout, 'Shiftable linked layout sidecar required');
const descriptor = manifest.campaignDataRom;
assert.equal(image.toString('ascii', descriptor, descriptor + 8), 'LCCAMPD2');
const dataRom = image.readUInt32BE(descriptor + 12), dataSize = image.readUInt32BE(descriptor + 16);
const count = image.readUInt32BE(descriptor + 20);
const roadAddress = image.readUInt32BE(descriptor + 24), dotAddress = image.readUInt32BE(descriptor + 28);
const displayDirectory = image.readUInt32BE(descriptor + 64), displayPoints = image.readUInt32BE(descriptor + 68);
const dataBase = 0x801b0000, bendCapacity = 14, roadStride = bendCapacity * 4;
const SCOPE_40E80 = 'slab:cold-boot-loader-00040e80';
const SCOPE_79730 = 'slab:cold-boot-loader-00079730';
const sym40 = a => layout.sym(a, SCOPE_40E80);
const sym79 = a => layout.sym(a, SCOPE_79730);
const fnApplyNodes = layout.byName.get('lc_campaign_apply_nodes');
const fnRoadOpen = layout.byName.get('lc_campaign_road_open');
const fnFindSigned = layout.byName.get('world_map_find_signed_path') || sym79(0x8019ec78);
const fnRoute = layout.byName.get('world_map_find_weighted_route') || sym79(0x8019e4c0);
const fnPrepareRoad = layout.byName.get('lc_campaign_prepare_road');
const fnDrawPaths = layout.byName.get('world_map_draw_paths') || sym79(0x801a347c);

function row(b, id) { const at = 0x594280 + b.readUInt32BE(0x9398ec + id * 4); return Buffer.from(decodeLz(b, at + 8, b.readUInt32BE(at + 4))); }
function machine(b, isEdited = true) {
  const m = new FloatMips();
  m.load(0x80070c00, original.subarray(0x1000, 0x2f000));
  m.load(0x80163910, b.subarray(0x39810, 0x66e10));
  m.load(0x80197b70, b.subarray(0x76b00, 0x87200));
  if (isEdited) {
    loadScope(m, b, layout, SCOPE_40E80, 0x8016af80, 0x40e80, 0x66e10);
    loadScope(m, b, layout, SCOPE_79730, 0x8019a7a0, 0x79730, 0x87200);
    loadOverflow(m, b, layout);
    m.load(dataBase, b.subarray(dataRom, dataRom + dataSize));
    m.set('sp', 0x807ff000);
    m.call(fnApplyNodes);
  }
  m.set('sp', 0x807ff000);
  return m;
}
function run(m, program, start, isEdited = true) {
  m.load(0x80700000, program);
  m.w16(0x80197b04, start / 2);
  m.set('a0', 0x80700000);
  m.call(isEdited ? sym40(0x80170954) : 0x80170954, 0x80000100, 1000000);
  assert.equal(m.get('sp'), 0x807ff000);
  return m.get('v0');
}
function flag(m, id, value) { const at = 0x80193686 + (id >> 3), mask = 1 << (id & 7); m.w8(at, (m.r8(at) & ~mask) | (value ? mask : 0)); }
const pos = id => [image.readInt16BE(dataRom + 6096 + (id - 1) * 8), image.readInt16BE(dataRom + 6096 + (id - 1) * 8 + 2)];
const world = row(image, 0), stock = row(original, 0);
const newNodes = [];
for (let id = 1; id <= 40; id++) if (!original.readInt16BE(0x864a0 + (id - 1) * 8) && pos(id)[0]) newNodes.push(id);
assert.ok(newNodes.length, 'Supply the freshly exported Campaign test ROM');
for (const id of newNodes) {
  const m = machine(image, true), program = row(image, 4), table = program.readUInt16BE(10), handler = program.readUInt16BE(table);
  assert.equal(run(m, program, handler, true), 0);
  assert.equal((m.r8(bindings.world_node_states + ((id - 1) >> 2)) >> (((id - 1) & 3) * 2)) & 3, 2, 'native mission handler unlocks node');
  assert.equal((m.r8(0x80196a93 + ((id - 1) >> 3)) >> ((id - 1) & 7)) & 1, 1, 'native mission handler marks active mission');
  const [x, y] = pos(id), cursor = 0x80740000;
  m.w32(bindings.world_map_context, cursor); m.w32(cursor + 64, x + 32); m.w32(cursor + 68, y + 32); m.w16(cursor + 82, 0); m.w16(cursor + 84, 0);
  m.call(sym79(0x8019dcd8), 0x80000100, 100000); assert.equal(m.get('v0'), id - 1, 'retail map picker selects the created node');
  assert.equal(run(m, world, world.readUInt16BE(id * 2), true), 2); assert.equal(m.r8(0x801936a8), 5, 'native world entry selects the configured event');
}
for (const value of [false, true]) {
  const edited = machine(image, true), baseline = machine(original, false); flag(edited, 250, value); flag(baseline, 250, value);
  assert.equal(run(edited, world, world.readUInt16BE(12), true), 2);
  if (value) assert.equal(edited.r8(0x801936a8), 5, 'flag ON takes the custom branch');
  else { assert.equal(run(baseline, stock, stock.readUInt16BE(12), false), 2); assert.equal(edited.r8(0x801936a8), baseline.r8(0x801936a8), 'flag OFF follows the unchanged native entry rule'); }
}
assert.equal(count, 42);
assert.ok(dataBase + dataSize <= 0x801f1510, 'Wave A LCCAMPD2 data pack remains inside native reservation');
function state(m, id, value) { const at = bindings.world_node_states + ((id - 1) >> 2), shift = ((id - 1) & 3) * 2; m.w8(at, (m.r8(at) & ~(3 << shift)) | (value << shift)); }
function route(m, from, to, isEdited = true) {
  m.set('a0', from); m.set('a1', to); m.set('a2', 0x80750000);
  m.load(0x80750000, Buffer.alloc(48, 0xcc));
  m.call(isEdited ? fnRoute : 0x8019e4c0, 0x80000100, 2000000);
  let out = []; for (let i = 0; i < 42; i++) { const v = m.r8(0x80750000 + i); if (!v) return out; out.push(v); }
  throw Error('route lacks terminator');
}
const native = machine(original, false), edited = machine(image, true), placed = [];
for (let id = 2; id <= 40; ++id) if (original.readInt16BE(0x864a0 + (id - 1) * 8)) { placed.push(id); state(native, id, 1); state(edited, id, 1); }
native.load(bindings.world_path_flags, Buffer.alloc(5, 255)); edited.load(bindings.world_path_flags, Buffer.alloc(5, 255));
let comparisons = 0;
for (let seed = 0; seed < 4; seed++) {
  for (const id of placed) { const value = seed && ((id + seed) % 7 === 0) ? 2 : 1; state(native, id, value); state(edited, id, value); }
  for (const id of placed) if (id !== 6) { assert.deepEqual(route(edited, 6, id, true), route(native, 6, id, false), `native route preserved to ${id}, pattern ${seed}`); comparisons++; }
}
const created = newNodes[0]; state(edited, created, 2); state(edited, 6, 1); state(edited, 8, 1);
assert.deepEqual(route(edited, 6, created, true), [6, created]);
assert.deepEqual(route(edited, created, 6, true), [created, 6]);
assert.deepEqual(route(edited, created, 8, true), [created, 8]);
for (const [from, to, value] of [[6, created, 41], [created, 6, -41], [created, 8, 42]]) { edited.set('a0', from); edited.set('a1', to); edited.call(fnFindSigned); assert.equal(edited.get('v0') | 0, value); }
state(edited, created, 0); edited.set('a0', 41); edited.call(fnRoadOpen); assert.equal(edited.get('v0'), 0); state(edited, created, 2);
for (const [from, to, signedRoad] of [[6, created, 41], [created, 6, -41]]) {
  const m = machine(image, true), ctx = 0x80740000;
  m.w32(bindings.world_map_context, ctx); m.w8(ctx + 0xa1, from); m.w8(ctx + 0xa2, to); m.w8(ctx + 0xe1, signedRoad & 0xff); m.w8(ctx + 0xe2, 0); m.w8(ctx + 0xe4, 0);
  m.call(fnPrepareRoad, 0x80000100, 100000);
  const points = []; for (let n = 0; n < 16; ++n) { const x = m.r16(ctx + 0x60 + n * 2), y = m.r16(ctx + 0x80 + n * 2); if (!x) break; points.push([x, y]); }
  const dots = []; for (let n = 0; n < bendCapacity; ++n) { const x = m.r16(dotAddress + 40 * roadStride + n * 4), y = m.r16(dotAddress + 40 * roadStride + n * 4 + 2); if (x) dots.push([x, y]); }
  if (signedRoad < 0) dots.reverse();
  assert.deepEqual(points, [pos(from), ...dots, pos(to)], 'native travel follows the newly exported connection');
}
function renderedPoints(m, roads) {
  const points = [];
  for (let r = 0; r < roads; r++) for (let n = m.r32(displayDirectory + r * 4); n < m.r32(displayDirectory + (r + 1) * 4); n++)
    points.push([m.r16(displayPoints + n * 4), m.r16(displayPoints + n * 4 + 2), 5]);
  return points;
}
{
  const context = 0x80740000; edited.w32(bindings.world_map_context, context); edited.w32(context + 4, 0x80600000);
  const draws = []; edited.trap(sym79(bindings.world_load_texture), () => {}); edited.trap(sym79(bindings.world_draw_dot), () => draws.push([edited.get('a0'), edited.get('a1'), edited.get('a2')]));
  edited.set('a0', 0); edited.set('a1', 0); edited.call(fnDrawPaths, 0x80000100, 2000000);
  assert.deepEqual(draws, renderedPoints(edited, count), 'original and added road dots use the exported positions');
}
console.log(`PASS: Wave A campaign DMA bounds; ${comparisons} original path comparisons; added connections in both directions; unlock filtering; route-dot drawing.`);
