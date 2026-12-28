'use strict';
const bindings = require('../game/campaign/owners.json').symbols;
const {decodeLz} = require('./support/resources.cjs');
const {parseLayout, loadScope, loadOverflow, readShiftableManifest} = require('./support/linked-layout.cjs');
// Executes the actual location renderer and its freshly exported Wave A C selectors.
// Texture submission is captured; this is not an RDP/pixel or full-console test.
const fs = require('node:fs'), assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');
function rom(file) { const b = fs.readFileSync(file); if (b.readUInt32BE(0) === 0x37804012) b.swap16(); return b; }
const romPath = process.argv[2];
const image = rom(romPath), stock = rom(process.argv[3]);
function resource(b, at) { return Buffer.from(decodeLz(b, at + 8, b.readUInt32BE(at + 4))); }
const manifest = readShiftableManifest(image);
assert.ok(manifest && manifest.campaignDataRom && manifest.campaignDataSize, 'Wave A LCCAMPD2 manifest required');
const layout = parseLayout(romPath + '.layout.json');
assert.ok(layout, 'Shiftable linked layout sidecar required');
const header = manifest.campaignDataRom;
assert.equal(image.toString('ascii', header, header + 8), 'LCCAMPD2');
assert.ok([6, 7].includes(image.readUInt32BE(header + 8)));
const dataRom = image.readUInt32BE(header + 12), dataSize = image.readUInt32BE(header + 16);
const dataBase = 0x801b0000;
const offset = a => dataRom + (a - dataBase);
const art = image.readUInt32BE(dataRom + 12);
assert.ok(art >= dataBase && art < dataBase + dataSize);
const metadata = JSON.parse(image.subarray(offset(art) + 96, offset(art) + 96 + image.readUInt32BE(offset(art) + 92)));
const markers = resource(stock, 0x594280 + 0x1dd2486);
const SCOPE = 'slab:cold-boot-loader-00079730';
function machine(edited) {
  const m = new FloatMips();
  m.load(0x80070c00, stock.subarray(0x1000, 0x2f000));
  if (edited) {
    loadScope(m, image, layout, SCOPE, 0x8019a7a0, 0x79730, 0x87200);
    loadOverflow(m, image, layout);
    m.load(dataBase, image.subarray(dataRom, dataRom + dataSize));
  } else {
    m.load(0x8019a7a0, stock.subarray(0x79730, 0x87200));
  }
  m.load(0x80600000, markers);
  m.set('sp', 0x807ff000);
  m.w32(bindings.world_map_context, 0x80700000);
  m.w32(0x80700004, 0x80600000);
  return m;
}
function render(m, id, state, tick, isEdited) {
  const sym = addr => isEdited ? layout.sym(addr, SCOPE) : addr;
  const worldLocations = sym(bindings.world_locations);
  for (let n = 0; n < 40; n++) {
    m.w16(worldLocations + n * 8, n === id - 1 ? 100 : 0);
    m.w16(worldLocations + 2 + n * 8, 100);
  }
  m.load(bindings.world_node_states, Buffer.alloc(24));
  m.w8(bindings.world_node_states + ((id - 1) >> 2), state << (((id - 1) & 3) * 2));
  m.w32(0x80700108, tick);
  m.w32(0x800e9ba0, 0x80500000);
  let captured = [];
  m.trap(sym(bindings.world_load_texture), () => {
    const a = m.get('a0'), b = m.get('a1'), w = m.get('a2'), h = m.get('a3');
    captured.push({
      w, h,
      palette: Buffer.from(Array.from({length: 32}, (_, i) => m.r8(a + i))),
      pixels: Buffer.from(Array.from({length: w * h / 2}, (_, i) => m.r8(b + i))),
    });
  });
  m.trap(sym(bindings.world_draw_dot), () => {});
  m.set('a0', 32);
  m.set('a1', 32);
  m.call(sym(0x801a2d64), 0x80000100, 100000);
  return captured;
}
const edited = machine(true), original = machine(false);
let cases = 0;
const phases = stock.subarray(0x871b4, 0x871b8);
for (let id = 1; id <= 40; id++) for (let state = 0; state <= 3; state++) for (const tick of [0, 1, 2, 3, 4, 5, 6, 12, 17, 89, 90, 91, 180]) {
  const icon = image[offset(art) + 52 + id - 1], record = metadata[icon];
  assert.ok(record);
  const actual = render(edited, id, state, tick, true);
  if (state === 0 || state === 3) assert.equal(actual.length, 0);
  else {
    assert.equal(actual.length, 1);
    const frame = record.kind ? 0 : state === 1 ? ((id - 1) + Math.floor(tick / 6)) % 3 : tick % 90 < 4 ? phases[tick % 90] : 0;
    const data = Buffer.from(record.frames, 'base64').subarray(((state - 1) * 3 + frame) * 160);
    const height = !record.kind && state === 2 ? 13 : 16;
    assert.deepEqual(actual[0], {w: 16, h: height, palette: data.subarray(0, 32), pixels: data.subarray(32, 32 + 8 * height)}, `location ${id}, state ${state}, tick ${tick}`);
    const nativeCastle = stock.subarray(0x871a8, 0x871b2).includes(id);
    if (icon < 2 && nativeCastle === !!record.kind) assert.deepEqual(actual, render(original, id, state, tick, false));
  }
  cases++;
}
// Run world_map_init through DMA load of LCCAMPD2 and background resource_load_decompressed.
{
  const initM = machine(true);
  initM.load(dataBase, Buffer.alloc(dataSize, 0xaa)); // Prove DMA loads it cleanly from ROM.
  let selectedKey = 0, dmaArgs = null;
  initM.trap(layout.sym(0x800ea6b0), () => {}); // func_0003FC40
  initM.trap(0x80070f30, () => initM.set('v0', 0x80700000)); // resource_alloc
  initM.trap(0x80090010, () => {}); // os_inval_dcache
  initM.trap(0x8009da50, () => {
    dmaArgs = [initM.get('a0') >>> 0, initM.get('a1') >>> 0, initM.get('a2') >>> 0];
    initM.load(dmaArgs[1], image.subarray(dmaArgs[0], dmaArgs[0] + dmaArgs[2]));
  });
  initM.trap(0x8009dd38, () => {
    selectedKey = initM.get('a0') >>> 0;
    initM.set('v0', 0x80680000);
    initM.set('ra', 0x80000100);
  });
  initM.call(layout.sym(0x8019a7a0, SCOPE), 0x80000100, 100000);
  assert.deepEqual(dmaArgs, [dataRom, dataBase, dataSize], 'world_map_init DMAs Wave A LCCAMPD2 payload');
  assert.equal(selectedKey, (image.readUInt32BE(offset(art) + 8) - 0x594280) >>> 0);
  assert.equal(resource(image, selectedKey + 0x594280).length, 512 + 512 * 320);
}
console.log(`PASS: ${cases} native icon renders across 40 locations, all four states and animation boundaries; original icon texture parity; exported Wave A map loader DMA and resource key. Rasterization and full-console gameplay are not modeled.`);
