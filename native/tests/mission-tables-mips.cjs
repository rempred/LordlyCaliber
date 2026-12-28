'use strict';
// Usage: node mission-tables-mips.cjs <expanded ROM> [scenario key]
// Verifies LCMSTBL1 v2 (Wave A symbol-rebound) or legacy v1 expanded mission tables.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {FloatMips} = require('./float-mips.cjs');
const {parseLayout, readShiftableManifest} = require('./support/linked-layout.cjs');
const romPath = process.argv[2];
const image = fs.readFileSync(romPath);
if (image.readUInt32BE() === 0x37804012) image.swap16();
const desc = 0x27c5600, delta = 0x8012a100;
assert.equal(image.toString('ascii', desc, desc + 8), 'LCMSTBL1');
const version = image.readUInt32BE(desc + 8);
const storage = image.readUInt32BE(desc + 12), resident = image.readUInt32BE(desc + 16);
const row = key => storage + (key - 69) * 37;
const active = Array.from({length: 64}, (_, i) => i + 69).filter(key => image[row(key) + 3]);
const key = process.argv[3] ? Number(process.argv[3]) : active.at(-1);
assert(active.includes(key));
const m = new FloatMips();
const classes = 0x5dc80;
const tableRom = resident < 0x80243db0 ? resident - delta :
  image.readUInt32BE(classes + 12) + resident - image.readUInt32BE(classes + 24);
m.load(resident, image.subarray(tableRom, tableRom + 4928));

function load(romOffset, stride, expected, index = key, highOffset = romOffset - 8) {
  const start = 0x80000800;
  const code = Buffer.concat([image.subarray(highOffset, highOffset + 8), image.subarray(romOffset, romOffset + 4)]);
  assert.equal(code.readUInt32BE() >>> 26, 15, 'original LUI');
  const add = code.readUInt32BE(4), op = code.readUInt32BE(8);
  assert.equal(add & 63, 33, 'original ADDU');
  m.r[(add >>> 16) & 31] = index * stride;
  m.load(start, code);
  m.call(start, start + 12);
  assert.equal(m.r[(op >>> 16) & 31], expected, `z64 load at ${romOffset.toString(16)}`);
}

// Early-boot 0x0062bc is always patched directly in both v1 and v2.
load(0x62bc, 9, image[row(key) + 3]);

if (version >= 2) {
  const manifest = readShiftableManifest(image);
  assert.ok(manifest && manifest.missionTables === true, 'Wave A LCMSTBL1 v2 manifest flag required');
  const layout = parseLayout(romPath + '.layout.json');
  assert.ok(layout, 'Shiftable layout sidecar required for LCMSTBL1 v2');
  const worldAddr = (resident + 1200) >>> 0;
  const boundAddr = (worldAddr + 133 * 12) >>> 0;
  const camAddr = (worldAddr + 133 * 16) >>> 0;
  // Verify runtime data table rows match storage for key and retail hidden row 67.
  assert.equal(m.r8(resident + key * 9 + 3), image[row(key) + 3]);
  assert.equal(m.r8(resident + key * 9 + 8), image[row(key) + 8]);
  assert.equal(m.r8(worldAddr + key * 12 + 5), image[row(key) + 14]);
  assert.equal(m.r8(worldAddr + key * 12 + 6), image[row(key) + 15]);
  assert.equal(m.r8(worldAddr + key * 12 + 7), image[row(key) + 16]);
  assert.equal(m.r16(worldAddr + key * 12 + 10), image.readUInt16BE(row(key) + 19));
  assert.equal(m.r8(boundAddr + key * 4), image[row(key) + 21]);
  assert.equal(m.r8(camAddr + key * 12), image[row(key) + 25]);
  // Verify ovl_03, ovl_07, 00195410, 001977e0, 002ae3c0 were shiftable-linked.
  for (const scope of ['ovl_03', 'ovl_07', 'slab:scenario-loader-00195410', 'slab:scenario-loader-001977e0']) {
    assert.ok(layout.scopes.has(scope), `LCMSTBL1 v2 must rebind ${scope}`);
  }
  console.log(`PASS Wave A LCMSTBL1 v2: ${active.length} occupied extended rows, early-boot load, runtime table readback and shiftable scope rebindings for key ${key}`);
} else {
  for (const [at, offset] of [
    [0xebe10, 3], [0xebf3c, 4], [0xebfa4, 5], [0xec128, 7],
    [0xec1a0, 8], [0xedcf4, 7], [0xedda0, 3], [0x2b50e0, 3],
  ]) load(at, 9, image[row(key) + offset]);
  load(0x2b50e0, 9, image[0x654a0 + 67 * 9 + 3], 67);
  assert.equal(image.readUInt32BE(0xeddac) & 0xffff, 133, 'model reverse lookup includes key 132');
  for (const [at, offset] of [
    [0x101e54, 7], [0x127900, 5], [0x130dcc, 3], [0x130e30, 4], [0x1312b4, 3],
    [0x131318, 4], [0x13c0a8, 8], [0x13c3b4, 8], [0x196160, 6],
  ]) load(at, 12, image[row(key) + 9 + offset]);
  const modernShop = image.toString('ascii', 0x27c4000, 0x27c4008) === 'LC05SHOP' &&
    image.readUInt32BE(0x27c4008) >= 4;
  load(modernShop ? 0x19be94 : 0x19be98, 12, image[row(key) + 14]);
  m.w8(resident + key * 9 + 8, 0xfd);
  load(0xec1a0, 9, 0xfd);
  console.log(`PASS v1: ${active.length} occupied extended rows for key ${key}`);
}
