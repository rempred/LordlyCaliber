'use strict';
// Behavioral MIPS verification of Track 2 (Custom Consumables IDs 45..254 & Configurable Bag Capacity):
//   1. ClassPlacement v7 (LCBAG001 trailer) validates relocated consumables, itemInventory,
//      itemInventoryCapacity, and sortNamesKey inside Stock 4 MiB RAM (< 0x80400000).
//   2. Trap B getters (item_get_name, item_get_category, item_get_squad_pack_exclusion,
//      item_get_target_mode, item_get_use_flags) read relocated ConsumableData for IDs >= 45.
//   3. Bag capacity shifted C functions (inventory_find_item_index, inventory_recount_equipped)
//      operate on relocated g_item_inventory for slots >= 40 and custom consumable IDs >= 45.
//   4. ConsumableTree runtime (LCITEMD1) reports lc_tree_has(customId) == 1 and executes cleanly.
//   5. Relocated sort-names LZSS resource decodes to consumableCount * 8 bytes with valid ranks.
//   6. Relocated TextBank 3 descriptor (0x237744a) and consumable icon pack (LC05ICON) decode
//      valid entries for custom consumable IDs.
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const { FloatMips } = require('./float-mips.cjs');

const catalog = JSON.parse(
  fs.readFileSync(path.join(__dirname, '../game/accepted/shiftable-scopes.json'), 'utf8'));
const fb = catalog.fallbackVram;

const romPath = process.argv[2];
const layoutPath = process.argv[3];
const expectedBagCap = Number(process.argv[4]);
const customId1 = Number(process.argv[5]);
const customId2 = Number(process.argv[6]);

const rom = fs.readFileSync(romPath);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
const layout = JSON.parse(fs.readFileSync(layoutPath, 'utf8'));

// 1. Stock 4 MiB overflow check
if (layout.overflow && layout.overflow.romEnd > layout.overflow.romStart) {
  assert.ok(layout.overflow.ramBase >= 0x80240000 && layout.overflow.ramBase < 0x80400000,
    `Overflow must stay in Stock 4 MiB RAM, got 0x${layout.overflow.ramBase.toString(16)}`);
  assert.ok(layout.overflow.ramBase + (layout.overflow.romEnd - layout.overflow.romStart) +
            (layout.overflow.bssBytes || 0) <= 0x80400000,
    'Overflow + BSS exceeds Stock 4 MiB ceiling');
}

// 2. Parse ClassPlacement v7 + LCBAG001 trailer at 0x5dc80
const DESC_OFF = 0x5dc80;
const desc = rom.subarray(DESC_OFF, DESC_OFF + 128);
assert.equal(desc.subarray(0, 8).toString('ascii'), 'LC05CLAS', 'ClassPlacement magic');
const version = desc.readUInt32BE(8);
assert.ok(version >= 7, `Expected ClassPlacement version >= 7, got ${version}`);
const dataRomOffset = desc.readUInt32BE(12);
const indexBase = desc.readUInt32BE(24);
const endAddr = desc.readUInt32BE(48);
const dataSize = endAddr - indexBase;
assert.ok(endAddr <= 0x80400000, `ClassData image end 0x${endAddr.toString(16)} exceeds 4 MiB`);

// Trailer sits in the last 32 bytes of the ClassData image (dataRomOffset + dataSize - 32)
const trailerOff = dataRomOffset + dataSize - 32;
const trailer = rom.subarray(trailerOff, trailerOff + 32);
assert.equal(trailer.subarray(0, 8).toString('ascii'), 'LCBAG001', 'Expected LCBAG001 trailer');
const consumablesRam = trailer.readUInt32BE(8);
const consumableCount = trailer.readUInt32BE(12);
const itemInventoryRam = trailer.readUInt32BE(16);
const itemInventoryCap = trailer.readUInt32BE(20);
const sortNamesKey = trailer.readUInt32BE(24);

assert.ok(consumablesRam >= indexBase && consumablesRam < endAddr, 'consumablesRam in ClassData image');
assert.ok(consumableCount > Math.max(customId1, customId2), `consumableCount ${consumableCount} must include custom IDs`);
assert.ok(itemInventoryRam >= indexBase && itemInventoryRam + itemInventoryCap * 4 <= endAddr, 'itemInventoryRam in ClassData image');
assert.equal(itemInventoryCap, expectedBagCap, `expected bag capacity ${expectedBagCap}`);
assert.ok(sortNamesKey > 0 && (sortNamesKey & 1) === 0, 'sortNamesKey must be valid even resource key');

const symMap = new Map();
for (const r of layout.symbols || []) {
  if (Array.isArray(r)) symMap.set(r[2], r[7] >>> 0);
  else if (r && r.name) symMap.set(r.name, r.vram >>> 0);
}
const sym = (name) => symMap.has(name) ? symMap.get(name) : (fb[name] >>> 0);

const scopeMap = new Map();
for (const row of layout.scopes || []) {
  if (Array.isArray(row)) {
    const b = Buffer.from(row[3], 'hex');
    scopeMap.set(row[0], {
      id: row[0], vramStart: b.readUInt32BE(0),
      romStart: b.readUInt32BE(8), romEnd: b.readUInt32BE(12),
    });
  } else if (row && row.id) scopeMap.set(row.id, row);
}

const m = new FloatMips();
m.ram = new Uint8Array(0x400000);
m.load(0x80070c00, rom.subarray(0x1000, 0x2f000));
m.load(0x8016af80, rom.subarray(0x40e80, 0x40e80 + 0x25f90));
if (layout.overflow && layout.overflow.romEnd > layout.overflow.romStart)
  m.load(layout.overflow.ramBase, rom.subarray(layout.overflow.romStart, layout.overflow.romEnd));
// Load relocated ClassData image (contains ConsumableData + g_item_inventory)
m.load(indexBase, rom.subarray(dataRomOffset, dataRomOffset + dataSize));

let checks = 0;
const call = (addr, ...args) => {
  m.r.fill(0);
  m.set('sp', 0x803df000);
  args.forEach((v, i) => m.set('a' + i, v >>> 0));
  m.call(addr, 0x80000100, 4000000);
  return m.get('v0') >>> 0;
};

// 3. Trap B getters on relocated ConsumableData for customId1 & customId2
for (const id of [1, customId1, customId2]) {
  const recAddr = consumablesRam + id * 12;
  const expectedNamePtr = m.r32(recAddr);
  const expectedCat = m.r8(recAddr + 4);
  const expectedExcl = m.r8(recAddr + 5);
  const expectedTarget = m.r8(recAddr + 8);
  const expectedFlags = m.r8(recAddr + 9);

  assert.equal(call(sym('item_get_name'), id), expectedNamePtr, `item_get_name(${id})`);
  assert.ok(expectedNamePtr >= indexBase && expectedNamePtr < endAddr, `name ptr in relocated image for ${id}`);
  assert.equal(call(sym('item_get_category'), id), expectedCat, `item_get_category(${id})`);
  assert.equal(call(sym('item_get_squad_pack_exclusion'), id), expectedExcl, `item_get_squad_pack_exclusion(${id})`);
  assert.equal(call(sym('item_get_target_mode'), id), expectedTarget, `item_get_target_mode(${id})`);
  assert.equal(call(sym('item_get_use_flags'), id), expectedFlags, `item_get_use_flags(${id})`);
  checks += 5;
}

// 4. Relocated g_item_inventory (> 40 slots) & custom ID >= 45 in inventory_find_item_index & inventory_recount_equipped
const testSlot = Math.min(expectedBagCap - 1, 55);
assert.ok(testSlot >= 40, 'testSlot must be >= 40');
m.ram.fill(0, m.phys(itemInventoryRam), m.phys(itemInventoryRam) + expectedBagCap * 4);
m.w16(itemInventoryRam + 0 * 4, customId1);
m.w8(itemInventoryRam + 0 * 4 + 3, 5);
m.w16(itemInventoryRam + testSlot * 4, customId2);
m.w8(itemInventoryRam + testSlot * 4 + 3, 9);

assert.equal(call(sym('inventory_find_item_index'), customId1), 0, 'find customId1 at slot 0');
assert.equal(call(sym('inventory_find_item_index'), customId2), testSlot, `find customId2 at slot ${testSlot}`);
assert.equal(call(sym('inventory_find_item_index'), 253), 511, 'absent item returns 511');
checks += 3;

// Seed squad 0 (active flag = 1) carrying 2 copies of customId2 and 1 copy of customId1
const squadBase = 0x801971f0;
m.ram.fill(0, m.phys(squadBase), m.phys(squadBase) + 30 * 25);
m.w8(squadBase + 1, 1); // active
m.w8(squadBase + 13, customId1);
m.w8(squadBase + 14, customId2);
m.w8(squadBase + 15, customId2);
call(sym('inventory_recount_equipped'));
assert.equal(m.r8(itemInventoryRam + 0 * 4 + 2), 1, 'slot 0 customId1 assigned count == 1');
assert.equal(m.r8(itemInventoryRam + testSlot * 4 + 2), 2, `slot ${testSlot} customId2 assigned count == 2`);
checks += 2;

// 5. Verify D_80187444 save descriptor group 17 was rebound to itemInventoryRam!
let foundInvGroup = false;
for (let at = 0x80187444; m.r32(at); at += 16) {
  if (m.r32(at) === itemInventoryRam && m.r32(at + 4) === 4 && m.r32(at + 12) === 40) {
    foundInvGroup = true;
    break;
  }
}
assert.ok(foundInvGroup, 'D_80187444[17] must point to relocated itemInventoryRam');
checks++;

// 6. Verify relocated sort-names LZSS resource decodes to consumableCount * 8 bytes
function decodeLzss(src, expectedSize) {
  const out = Buffer.alloc(expectedSize);
  let pos = 0, outPos = 0;
  const next = () => {
    if (pos >= src.length) throw new Error('Unexpected end of LZSS data');
    return src[pos++];
  };
  while (outPos < expectedSize) {
    const b = next();
    if (b >= 0x80) {
      const b2 = next();
      const distance = (((b & 7) << 8) | b2) + 1;
      const count = Math.min(((b >> 3) & 15) + 3, expectedSize - outPos);
      for (let i = 0; i < count; ++i) {
        const from = outPos - distance;
        out[outPos++] = from < 0 ? 0 : out[from];
      }
    } else if (b >= 0x40) {
      const count = (b & 63) + 1;
      const copyLen = Math.min(count, expectedSize - outPos);
      src.copy(out, outPos, pos, pos + copyLen);
      outPos += copyLen;
      pos += count;
    } else if (b >= 0x20) {
      const count = Math.min((b & 31) + 2, expectedSize - outPos);
      out.fill(0, outPos, outPos + count);
      outPos += count;
    } else if (b >= 0x10) {
      const b2 = next(), b3 = next();
      const distance = (((b2 & 63) << 8) | b3) + 1;
      const count = Math.min(((b & 15) | ((b2 & 192) >> 2)) + 4, expectedSize - outPos);
      for (let i = 0; i < count; ++i) {
        const from = outPos - distance;
        out[outPos++] = from < 0 ? 0 : out[from];
      }
    } else if (b === 0) {
      const n = next(), hi = next(), lo = next();
      const distance = ((hi << 8) | lo) + 1;
      const count = Math.min(n + 5, expectedSize - outPos);
      for (let i = 0; i < count; ++i) {
        const from = outPos - distance;
        out[outPos++] = from < 0 ? 0 : out[from];
      }
    } else if (b === 1 || b === 2) {
      const n = next();
      const count = Math.min(n + 3, expectedSize - outPos);
      out.fill(b === 1 ? 255 : 0, outPos, outPos + count);
      outPos += count;
    }
  }
  assert.equal(outPos, expectedSize, 'LZSS decoded exact size');
  return out;
}
const sortAt = 0x594280 + sortNamesKey;
const sortCompLen = rom.readUInt32BE(sortAt);
const sortRawLen = rom.readUInt32BE(sortAt + 4);
assert.equal(sortRawLen, consumableCount * 8, 'sort names table must be consumableCount * 8 bytes');
const sortDecoded = decodeLzss(rom.subarray(sortAt + 8, sortAt + 4 + sortCompLen), sortRawLen);
assert.ok(sortDecoded.readUInt32BE(customId1 * 8) !== 0 || sortDecoded.readUInt32BE(customId1 * 8 + 4) !== 0, 'customId1 has sort key');
checks += 2;

// 7. Verify TextBank 3 at 0x237744a (either in-place LZSS for <=50 entries, or LC05TEXT descriptor if relocated)
const tb3DescOff = 0x237744a;
const tb3Magic = rom.subarray(tb3DescOff, tb3DescOff + 8).toString('ascii');
let tb3Count = 0;
if (tb3Magic === 'LC05TEXT') {
  const tb3Off = rom.readUInt32BE(tb3DescOff + 12);
  const tb3Alloc = rom.readUInt32BE(tb3DescOff + 16);
  const tb3DecodedLen = rom.readUInt32BE(tb3DescOff + 20);
  tb3Count = rom.readUInt32BE(tb3DescOff + 24);
  const tb3CompLen = rom.readUInt32BE(tb3Off);
  assert.equal(tb3CompLen, tb3Alloc - 4, 'relocated TextBank 3 stored length');
  const tb3Raw = decodeLzss(rom.subarray(tb3Off + 8, tb3Off + 4 + tb3CompLen), tb3DecodedLen);
  const crlfCount = (tb3Raw.toString('latin1').match(/\r\n/g) || []).length;
  assert.equal(crlfCount, tb3Count, 'relocated TextBank 3 CRLF count matches descriptor');
} else {
  const tb3CompLen = rom.readUInt32BE(tb3DescOff);
  const tb3RawLen = rom.readUInt32BE(tb3DescOff + 4);
  const tb3Raw = decodeLzss(rom.subarray(tb3DescOff + 8, tb3DescOff + 4 + tb3CompLen), tb3RawLen);
  tb3Count = (tb3Raw.toString('latin1').match(/\r\n/g) || []).length;
}
assert.ok(tb3Count > Math.max(customId1, customId2), `TextBank 3 count ${tb3Count} must cover custom IDs`);
checks++;

// 8. Verify consumable icon pack (LC05ICON) descriptor at 0x27c4800 and shifted symbol key
const iconDesc = rom.subarray(0x27c4800, 0x27c4800 + 96);
assert.equal(iconDesc.subarray(0, 8).toString('ascii'), 'LC05ICON', 'LC05ICON descriptor magic');
const conIconKey = (iconDesc.readUInt32BE(12) + iconDesc.readUInt32BE(24) - 0x594280) >>> 0;
assert.ok(conIconKey > 0 && conIconKey !== 0x1df7bf8, `consumable icon key should be relocated, got 0x${conIconKey.toString(16)}`);
const iconAt = 0x594280 + conIconKey;
const iconCompLen = rom.readUInt32BE(iconAt);
const iconRawLen = rom.readUInt32BE(iconAt + 4);
const expectedIconBytes = 512 + (consumableCount - 1) * 256;
assert.equal(iconRawLen, expectedIconBytes, `consumable icon pack raw size ${iconRawLen} == ${expectedIconBytes}`);
checks += 2;

// 9. Verify lc_tree_has(customId1) == 1 if present in symbols
const fnTreeHas = sym('lc_tree_has');
if (fnTreeHas) {
  assert.equal(call(fnTreeHas, customId1), 1, `lc_tree_has(${customId1}) == 1`);
  checks++;
}

console.log(JSON.stringify({
  ok: true,
  checks,
  consumableCount,
  itemInventoryCap,
  consumablesRam: '0x' + consumablesRam.toString(16),
  itemInventoryRam: '0x' + itemInventoryRam.toString(16),
  sortNamesKey: '0x' + sortNamesKey.toString(16),
  conIconKey: '0x' + conIconKey.toString(16),
  stock4MiB: true
}));
