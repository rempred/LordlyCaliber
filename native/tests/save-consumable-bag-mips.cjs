'use strict';
// Behavioral MIPS verification of Track 2 Save Formats (v5 / LC10 / SRA5 / cb[6] / LZSS Pak):
//   1. Blank SRAM (0x00 & 0xFF) upgrades to v5 (LC10SRA5), detects missing headers,
//      and initializes valid slots 0, 1, 14, and compressed suspend slot 15.
//   2. Lossless migration from v0 (retail), v1 (LC05), v3 (LC07), and v4 (LC08 compressed)
//      to v5 (LC10) preserving all slots, discovery flags, custom flags, and suspend.
//   3. cb[6] (560 B) round-trip of 8-bit squad supply IDs (1..254), 8-bit bag slot 0..39 IDs,
//      and extra bag slots 40..bagCapacity-1, invoking lc_inventory_recount_equipped() on load.
//   4. LC10 (format 7) and LC11 expanded-armies (format 8) LZSS suspend commit/read within 18,976 B.
//   5. Controller Pak LZSS export (0x1900 note with 32 B summary + LC06ZSV1 frame), import,
//      legacy QuestOG3 / LC05OG3! / LC07OG3! Pak import upgrade, and corruption rejection.
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const cp = require('node:child_process');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const { Mips } = require('./support/mips-interpreter.cjs');

const romPath = process.argv[2] || process.env.LORDLY_TEST_ROM;
if (!romPath) { console.log('SKIP: supply the private Rev 0 ROM'); process.exit(77); }
const rom = fs.readFileSync(romPath);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();

const native = path.resolve(__dirname, '..');
const tools = process.env.LORDLY_N64_TOOLCHAIN || path.join(native, '.local/n64-toolchain');
const pins = JSON.parse(fs.readFileSync(path.join(native, 'rebuild/toolchain.json'), 'utf8'));
for (const [file, expected] of Object.entries(pins.tools))
  assert.equal(crypto.createHash('sha256').update(fs.readFileSync(path.join(tools, file))).digest('hex'), expected);

function compileSaveRuntime(extraDefines, bagCapacity) {
  const work = fs.mkdtempSync(path.join(os.tmpdir(), 'lc-save-bag-mips-'));
  for (const file of ['save-format.c', 'save_format.h', 'save_checksums.h', 'save_compression.h', 'native-services.h'])
    fs.copyFileSync(path.join(native, 'game/classes', file), path.join(work, file));
  fs.copyFileSync(path.join(native, 'game/scenarios/capacity-save.h'), path.join(work, 'capacity-save.h'));
  for (const file of ['save-compression.c', 'save-image.c', 'save-runtime.c'])
    fs.appendFileSync(path.join(work, 'save-format.c'), '\n' + fs.readFileSync(path.join(native, 'game/classes', file), 'utf8'));
  if (extraDefines.includes('-DLC_SAVE_RUNTIME_FORMAT=8'))
    fs.appendFileSync(path.join(work, 'save-format.c'), '\n' + fs.readFileSync(path.join(native, 'game/scenarios/capacity-save.c'), 'utf8'));
  const run = (tool, args) => cp.execFileSync(path.join(tools, tool), args, { cwd: work, encoding: 'utf8' });
  run('cpp.exe', [
    '-P', '-undef', '-nostdinc',
    '-DLC_CUSTOM_STORY_FLAGS',
    '-DLC_CONSUMABLE_BAG',
    `-DLC_BAG_CAPACITY=${bagCapacity}`,
    ...extraDefines,
    '-I', path.join(native, 'game/accepted/library/include'),
    '-I', work,
    'save-format.c', 'save-format.i'
  ]);
  run('cc1.exe', ['-quiet', '-O2', '-meb', '-mips3', '-mgp32', '-mfp32', '-G', '0', '-fno-PIC', '-mno-abicalls', '-fno-builtin', '-funsigned-char', 'save-format.i', '-o', 'save-format.s']);
  run('mips-kmc-elf-as.exe', ['-G', '0', '-mips3', '-mabi=32', '-force-n64align', '-EB', '-o', 'save-format.o', 'save-format.s']);
  fs.writeFileSync(path.join(work, 'save-format.ld'),
    'lc_save_cache = 0x800A83B8; lc_save_dirty = 0x800A83BC; lc_discovery_flags = 0x80250000;\n' +
    'lc_custom_story_flags = 0x80250040; lc_custom_story_flags_defaults = 0x80250080;\n' +
    'lc_item_inventory = 0x80250200; lc_squad_records = 0x801971F0;\n' +
    'lc_inventory_recount_equipped = 0x8025FFF0; lc_native_services = 0x8025F000;\n' +
    'g_unlocked_class_flags = 0x80196A76; lc_native_save_alloc = 0x80070F30;\n' +
    'lc_native_sram_io = 0x8008A0F0; save_encode_player_roster = 0x8016CF64;\n' +
    'lc_native_save_free = 0x800712C4; lc_native_save_cleanup = 0x80074BF0; lc_save_callbacks = 0x800A824C;\n' +
    'save_reset_probe_bits = 0x8016CD90; save_load_probe_bits = 0x8016CDCC; save_store_probe_bits = 0x8016CDF4;\n' +
    'lc_native_clear = 0x80093380;\n' +
    'SECTIONS { .text 0x80200000 : { *(.text) } }\n');
  run('mips-kmc-elf-ld.exe', ['-EB', '-T', 'save-format.ld', '-o', 'save-format.elf', 'save-format.o']);
  run('mips-kmc-elf-objcopy.exe', ['-O', 'binary', ...['.data', '.bss', '.reginfo', '.pdr', '.mdebug', '.comment'].map(x => '--remove-section=' + x), 'save-format.elf', 'save-format.bin']);
  const elf = fs.readFileSync(path.join(work, 'save-format.elf'));
  const entries = {};
  const sections = elf.readUInt32BE(32), sectionCount = elf.readUInt16BE(48);
  for (let i = 0; i < sectionCount; ++i) {
    const h = sections + i * 40;
    if (elf.readUInt32BE(h + 4) !== 2) continue;
    const start = elf.readUInt32BE(h + 16), end = start + elf.readUInt32BE(h + 20);
    const names = sections + elf.readUInt32BE(h + 24) * 40, strings = elf.readUInt32BE(names + 16);
    for (let s = start; s < end; s += 16) if ((elf[s + 12] & 15) === 2) {
      const text = strings + elf.readUInt32BE(s);
      const name = elf.toString('ascii', text, elf.indexOf(0, text));
      if (name.startsWith('lc_')) entries[name] = elf.readUInt32BE(s + 4);
    }
  }
  const code = fs.readFileSync(path.join(work, 'save-format.bin'));
  fs.rmSync(work, { recursive: true, force: true });
  return { code, entries };
}

function makeMachine(code, entries) {
  const m = new Mips();
  m.ram = new Uint8Array(0x400000);
  m.set('sp', 0x80060000);
  m.load(0x80070C00, rom.subarray(0x1000, 0x2F000));
  m.load(0x8016AF80, rom.subarray(0x40E80, 0x40E80 + 0x25F90));
  m.load(0x80200000, code);
  m.load(0x800A8240, rom.subarray(0x38640, 0x38648));

  const cartridge = Buffer.alloc(0x8000, 0);
  let nextAlloc = 0x80280000;
  const live = new Map();
  let recountCalls = 0;
  let clearCalls = 0;

  m.trap(0x80093060, c => c.load(c.get('a1'), Buffer.from(c.ram.slice(c.phys(c.get('a0')), c.phys(c.get('a0')) + c.get('a2')))));
  m.trap(0x80093380, c => {
    clearCalls++;
    const at = c.phys(c.get('a0')), sz = c.get('a1') >>> 0;
    c.ram.fill(0, at, at + sz);
  });
  m.trap(0x80070F30, c => {
    const size = (c.get('a0') + 15) & ~15;
    const addr = nextAlloc;
    nextAlloc += size + 32;
    if (nextAlloc > 0x803F0000) { c.set('v0', 0); return; }
    live.set(addr, size);
    c.set('v0', addr);
  });
  m.trap(0x800712C4, c => {
    const addr = c.get('a0') >>> 0;
    assert.ok(live.has(addr), `free unknown ptr 0x${addr.toString(16)}`);
    live.delete(addr);
  });
  m.trap(0x8008A0F0, c => {
    const off = c.get('a0') >>> 0, ptr = c.get('a1') >>> 0, sz = c.get('a2') >>> 0, wr = c.get('a3') >>> 0;
    if (wr) Buffer.from(c.ram.slice(c.phys(ptr), c.phys(ptr) + sz)).copy(cartridge, off);
    else c.load(ptr, cartridge.subarray(off, off + sz));
  });
  m.trap(0x80074BF0, c => {
    const cache = c.r32(0x800A83B8);
    if (cache && c.r8(0x800A83BC)) {
      Buffer.from(c.ram.slice(c.phys(cache), c.phys(cache) + 0x8000)).copy(cartridge, 0);
      c.w8(0x800A83BC, 0);
    }
  });
  m.trap(0x8025FFF0, () => { recountCalls++; });
  // Populate shift-proof lc_native_services table (LC_NSVC_COUNT = 18)
  const NSVC = 0x8025F000;
  [
    0x8016fef4, 0x8016fe78, 0x8016b6fc, 0x8016f614, 0x8016b0f4, 0x8016f540,
    0x8016cf64, 0x8016cd90, 0x8016cdcc, 0x8016cdf4, 0x801702f8, 0x8017049c,
    0x8025FFF0, 0x8017aa18, 0x8017aaf4, 0x8018f481, 0x80186210, 0x8016eba4,
  ].forEach((addr, idx) => m.w32(NSVC + idx * 4, addr));
  // Probe bits stubs
  m.trap(0x8016CD90, () => {});
  m.trap(0x8016CDCC, () => {});
  m.trap(0x8016CDF4, () => {});
  // Save callbacks table: wire cb[0] summary, cb[4] discovery, cb[5] custom flags, cb[6] bag!
  const CB_BASE = 0x800A824C;
  m.ram.fill(0, m.phys(CB_BASE), m.phys(CB_BASE) + 13 * 28);
  const summaryBytes = Buffer.from('Magnus_Test_Summary_Header');
  assert.equal(summaryBytes.length, 26);
  // cb[0]: summary at offset 4 (record + 0x10)
  m.trap(0x8025FC00, c => c.load(c.get('a0'), summaryBytes));
  m.w32(CB_BASE + 0 * 28 + 0, 0x8025FC00);
  m.w32(CB_BASE + 0 * 28 + 8, 0x8025FC00);
  m.w32(CB_BASE + 0 * 28 + 12, 4);
  // cb[4]: discovery at 0x1844 (record + 0x1850)
  m.w32(CB_BASE + 4 * 28 + 0, entries.lc_discovery_init);
  m.w32(CB_BASE + 4 * 28 + 4, entries.lc_discovery_load);
  m.w32(CB_BASE + 4 * 28 + 8, entries.lc_discovery_save);
  m.w32(CB_BASE + 4 * 28 + 12, 0x1844);
  // cb[5]: custom flags at 0x1864 (record + 0x1870)
  m.w32(CB_BASE + 5 * 28 + 0, entries.lc_custom_flags_init);
  m.w32(CB_BASE + 5 * 28 + 4, entries.lc_custom_flags_load);
  m.w32(CB_BASE + 5 * 28 + 8, entries.lc_custom_flags_save);
  m.w32(CB_BASE + 5 * 28 + 12, 0x1864);
  // cb[6]: consumable bag at 0x18A4 (record + 0x18B0) + quick enemy-squad bag extension
  m.w32(CB_BASE + 6 * 28 + 0, entries.lc_consumable_bag_init);
  m.w32(CB_BASE + 6 * 28 + 4, entries.lc_consumable_bag_load);
  m.w32(CB_BASE + 6 * 28 + 8, entries.lc_consumable_bag_save);
  m.w32(CB_BASE + 6 * 28 + 12, 0x18A4);
  m.w32(CB_BASE + 6 * 28 + 16, entries.lc_enemy_bag_quick_load);
  m.w32(CB_BASE + 6 * 28 + 20, entries.lc_enemy_bag_quick_save);
  m.w32(CB_BASE + 6 * 28 + 24, entries.lc_capacity_save_quick_save ? 21000 : 0x3298);

  const resetCache = () => {
    const cache = m.r32(0x800A83B8);
    if (cache && live.has(cache)) live.delete(cache);
    m.w32(0x800A83B8, 0);
    m.w8(0x800A83BC, 0);
    nextAlloc = 0x80280000;
    live.clear();
  };
  const call = (name, ...args) => {
    const sp = 0x80060000;
    m.set('sp', sp);
    args.forEach((v, i) => {
      if (i < 4) m.set('a' + i, v >>> 0);
      else m.w32(sp + i * 4, v >>> 0);
    });
    const entry = typeof name === 'number' ? name : entries[name];
    assert.ok(entry, `missing symbol ${name}`);
    m.call(entry, 0x80000100, 40000000);
    return m.get('v0') >>> 0;
  };
  const read = (at, len) => Buffer.from(m.ram.slice(m.phys(at), m.phys(at) + len));
  return { m, cartridge, call, read, resetCache, live, getRecountCalls: () => recountCalls, resetRecount: () => { recountCalls = 0; }, summaryBytes };
}

// ============================================================================
// PART 1: Format 7 (LC10 / SRA5, bagCapacity = 80)
// ============================================================================
const BAG_CAP = 80;
const rt7 = compileSaveRuntime(['-DLC_SAVE_RUNTIME_FORMAT=7'], BAG_CAP);
let checks = 0;

// 1A. Blank SRAM (0x00 and 0xFF)
for (const fillByte of [0x00, 0xFF]) {
  const ctx = makeMachine(rt7.code, rt7.entries);
  ctx.cartridge.fill(fillByte);
  assert.equal(ctx.call('lc_save_headers_missing'), 1, `blank 0x${fillByte.toString(16)} must report missing headers`);
  const cache = ctx.m.r32(0x800A83B8);
  assert.equal(ctx.call('lc_save_image_version', cache, 0x8000), 5, 'blank SRAM upgrades in-memory to v5');
  assert.equal(ctx.read(cache + 0x7FF0, 8).toString('ascii'), 'LC10SRA5');
  for (const slot of [0, 1, 14, 15]) ctx.call('lc_save_initialize_slot', slot);
  assert.equal(ctx.call('lc_save_headers_missing'), 0, 'initialized v5 image has valid headers');
  assert.equal(ctx.call('lc_save_check_slot', 0), 1);
  assert.equal(ctx.call('lc_save_check_slot', 1), 1);
  assert.equal(ctx.call('lc_save_check_slot', 14), 1);
  assert.equal(ctx.live.size, 1, 'only save cache remains allocated');
  checks++;
}

// 1B. cb[6] direct bit-packing round-trip (8-bit squad supplies + 8-bit slots 0..39 + slots 40..79)
{
  const ctx = makeMachine(rt7.code, rt7.entries);
  const bagBuf = 0x80360000;
  const squadBase = 0x801971F0;
  const invBase = 0x80250200;
  ctx.m.ram.fill(0, ctx.m.phys(squadBase), ctx.m.phys(squadBase) + 30 * 25);
  ctx.m.ram.fill(0, ctx.m.phys(invBase), ctx.m.phys(invBase) + BAG_CAP * 4);

  const expectedSupplies = [];
  for (let s = 0; s < 30; ++s) {
    for (let j = 0; j < 10; ++j) {
      const id = ((s * 17 + j * 29) % 254) + 1; // exercises 1..254 (all 3 upper bits!)
      ctx.m.w8(squadBase + s * 25 + 13 + j, id);
      expectedSupplies.push(id);
    }
  }
  const expectedInv = [];
  for (let i = 0; i < BAG_CAP; ++i) {
    const id = i === 0 ? 45 : i === 1 ? 64 : i === 2 ? 192 : i === 39 ? 254 : ((i * 7) % 254) + 1;
    const cnt = (i % 99) + 1;
    ctx.m.w16(invBase + i * 4, id);
    ctx.m.w8(invBase + i * 4 + 2, 3);
    ctx.m.w8(invBase + i * 4 + 3, cnt);
    expectedInv.push({ id, cnt });
  }
  ctx.call('lc_consumable_bag_save', bagBuf);
  assert.equal(ctx.m.r8(bagBuf + 123), 1, 'cb[6] version byte must be 1');
  assert.equal(ctx.m.r8(bagBuf + 124), BAG_CAP, 'cb[6] capacity byte must match LC_BAG_CAPACITY');

  // Simulate retail codec truncating squad supplies to 5 bits and bag slots 0..39 to 6 bits,
  // and wiping extra slots 40..79.
  for (let s = 0; s < 30; ++s)
    for (let j = 0; j < 10; ++j)
      ctx.m.w8(squadBase + s * 25 + 13 + j, ctx.m.r8(squadBase + s * 25 + 13 + j) & 0x1F);
  for (let i = 0; i < 40; ++i)
    ctx.m.w16(invBase + i * 4, ctx.m.r16(invBase + i * 4) & 0x3F);
  for (let i = 40; i < BAG_CAP; ++i) {
    ctx.m.w16(invBase + i * 4, 0);
    ctx.m.w8(invBase + i * 4 + 2, 0xAA);
    ctx.m.w8(invBase + i * 4 + 3, 0);
  }
  ctx.resetRecount();
  ctx.call('lc_consumable_bag_load', bagBuf);
  assert.equal(ctx.getRecountCalls(), 1, 'lc_consumable_bag_load must invoke lc_inventory_recount_equipped()');
  for (let s = 0; s < 30; ++s)
    for (let j = 0; j < 10; ++j)
      assert.equal(ctx.m.r8(squadBase + s * 25 + 13 + j), expectedSupplies[s * 10 + j], `squad ${s} slot ${j}`);
  for (let i = 0; i < BAG_CAP; ++i) {
    assert.equal(ctx.m.r16(invBase + i * 4), expectedInv[i].id, `bag slot ${i} id`);
    assert.equal(ctx.m.r8(invBase + i * 4 + 3), expectedInv[i].cnt, `bag slot ${i} count`);
  }
  checks++;
}

// 1C. Full lc_save_game / lc_load_game / lc_save_suspend / lc_load_suspend + Controller Pak LZSS round-trip!
{
  const ctx = makeMachine(rt7.code, rt7.entries);
  ctx.cartridge.fill(0);
  for (const slot of [0, 1, 14, 15]) ctx.call('lc_save_initialize_slot', slot);
  // Seed discovery, custom flags, and extra bag slot 72
  const disc = Buffer.from({ length: 32 }, (_, i) => (i * 11 + 3) & 255);
  const cflags = Buffer.from({ length: 64 }, (_, i) => (i * 7 + 5) & 255);
  ctx.m.load(0x80250000, disc);
  ctx.m.load(0x80250040, cflags);
  ctx.m.w16(0x80250200 + 72 * 4, 211);
  ctx.m.w8(0x80250200 + 72 * 4 + 3, 19);
  ctx.m.w8(0x801971F0 + 13, 199);

  assert.equal(ctx.call('lc_save_game', 0), 1);
  assert.equal(ctx.call('lc_save_suspend'), 1);
  ctx.call(0x80074BF0, 0x37081383);
  assert.equal(ctx.cartridge.subarray(0x7FF0, 0x7FF8).toString('ascii'), 'LC10SRA5');
  assert.equal(ctx.cartridge.subarray(0x35D0, 0x35D8).toString('ascii'), 'LC06ZSV1', 'suspend must be LZSS-framed at 0x35D0');
  assert.equal(ctx.call('lc_save_check_slot', 15), 1);

  // Wipe RAM and reload from Slot 0
  ctx.m.ram.fill(0, ctx.m.phys(0x80250000), ctx.m.phys(0x80250000) + 0x500);
  ctx.m.w8(0x801971F0 + 13, 199 & 0x1F);
  ctx.call('lc_load_game', 0);
  assert.deepEqual(ctx.read(0x80250000, 32), disc);
  assert.deepEqual(ctx.read(0x80250040, 64), cflags);
  assert.equal(ctx.m.r16(0x80250200 + 72 * 4), 211);
  assert.equal(ctx.m.r8(0x80250200 + 72 * 4 + 3), 19);
  assert.equal(ctx.m.r8(0x801971F0 + 13), 199);

  // Controller Pak LZSS export (0x1900 note) & import into Slot 1
  const pakBuf = 0x80370000;
  const sentinel = Buffer.alloc(16, 0xA6);
  ctx.m.load(pakBuf - 16, Buffer.alloc(0x1920, 0xA6));
  assert.equal(ctx.call('lc_pak_export', 0, pakBuf, 0x1900), 1);
  assert.deepEqual(ctx.read(pakBuf - 16, 16), sentinel);
  assert.deepEqual(ctx.read(pakBuf + 0x1900, 16), sentinel);
  assert.deepEqual(ctx.read(pakBuf, 26), ctx.summaryBytes);
  assert.equal(ctx.read(pakBuf + 32, 8).toString('ascii'), 'LC06ZSV1', 'LC10 Pak note must be LZSS-framed at +32');

  const exportedPak = ctx.read(pakBuf, 0x1900);
  assert.equal(ctx.call('lc_pak_import', 1, pakBuf, 0x1900), 1);
  // Corrupt 1 byte inside compressed Pak payload and verify rejection leaves cartridge untouched
  const beforeCorrupt = Buffer.from(ctx.cartridge);
  ctx.m.w8(pakBuf + 48, ctx.m.r8(pakBuf + 48) ^ 1);
  assert.equal(ctx.call('lc_pak_import', 1, pakBuf, 0x1900), 0);
  assert.deepEqual(ctx.cartridge, beforeCorrupt);

  // Reload Slot 1 (imported from LZSS Pak) and verify cb[6] + custom flags + discovery survived!
  ctx.m.ram.fill(0, ctx.m.phys(0x80250000), ctx.m.phys(0x80250000) + 0x500);
  ctx.m.w8(0x801971F0 + 13, 199 & 0x1F);
  ctx.call('lc_load_game', 1);
  assert.deepEqual(ctx.read(0x80250000, 32), disc);
  assert.deepEqual(ctx.read(0x80250040, 64), cflags);
  assert.equal(ctx.m.r16(0x80250200 + 72 * 4), 211);
  assert.equal(ctx.m.r8(0x80250200 + 72 * 4 + 3), 19);
  assert.equal(ctx.m.r8(0x801971F0 + 13), 199);

  // Legacy uncompressed Pak imports (QuestOG3, LC05OG3!, LC07OG3!) upgrade cleanly to LC10!
  for (const [legacyFmt, legacySize] of [[0, 0x1850], [1, 0x1870], [4, 0x18B0]]) {
    const recBuf = 0x80368000;
    ctx.m.ram.fill(0, ctx.m.phys(recBuf), ctx.m.phys(recBuf) + 0x1B00);
    ctx.m.w32(recBuf + 12, 77 + legacyFmt);
    ctx.m.w8(recBuf + 0x100, 0x42 + legacyFmt);
    assert.equal(ctx.call('lc_save_record_seal', recBuf, legacySize, 0, legacyFmt), 1);
    if (legacyFmt === 0) {
      const sum = ctx.call(0x80075AC4, recBuf + 12, legacySize - 12) & 0xFFFF;
      const bits = ctx.call(0x80075B60, recBuf + 12, legacySize - 12) & 0xFFFF;
      ctx.m.w32(recBuf, ((sum << 16) | bits) >>> 0);
    } else {
      assert.equal(ctx.call('lc_save_pak_encode', recBuf, legacySize, 0), 1);
    }
    ctx.m.ram.fill(0, ctx.m.phys(pakBuf), ctx.m.phys(pakBuf) + 0x1900);
    ctx.m.load(pakBuf + 32, ctx.read(recBuf, legacySize));
    assert.equal(ctx.call('lc_pak_import', 1, pakBuf, 32 + legacySize), 1, `legacy pak fmt ${legacyFmt} must import`);
    assert.equal(ctx.call('lc_save_check_slot', 1), 1);
    const cache = ctx.m.r32(0x800A83B8);
    assert.equal(ctx.read(cache + 0x1AF0 + 4, 8).toString('ascii'), 'LC10OG3!');
    assert.equal(ctx.m.r8(cache + 0x1AF0 + 0x100), 0x42 + legacyFmt);
  }
  checks++;
}

// 1D. Lossless SRAM migration from v0 (retail), v1 (LC05), v3 (LC07), and v4 (LC08 compressed) -> v5 (LC10)!
{
  const ctx = makeMachine(rt7.code, rt7.entries);
  const imgBuf = 0x80330000;
  const scratchBuf = 0x80340000;
  const buildImage = (srcFmt, compressSuspend) => {
    const img = Buffer.alloc(0x8000, 0);
    const rec = 0x80320000;
    for (const slot of [0, 1, 14, 15]) {
      const off = ctx.call('lc_save_record_offset', slot, srcFmt);
      const sz = ctx.call('lc_save_record_size', slot, srcFmt);
      ctx.m.ram.fill(0, ctx.m.phys(rec), ctx.m.phys(rec) + sz);
      if (slot !== 14) {
        ctx.m.w32(rec + 12, slot + 10);
        ctx.m.w8(rec + 0x200, 0x30 + slot);
        if (srcFmt >= 1) ctx.m.w8(rec + 0x1850 + 15, 0x5A);
        if (srcFmt >= 4) ctx.m.w8(rec + 0x1870 + 20, 0xC3);
      }
      assert.equal(ctx.call('lc_save_record_seal', rec, sz, slot, srcFmt), 1);
      if (slot === 15 && compressSuspend) {
        // commit_compressed expects existing image to be expanded/custom already
        ctx.m.load(imgBuf, img);
        if (srcFmt === 1) {
          ctx.m.load(imgBuf + 0x7BF8, Buffer.from('LC05SRA1'));
          ctx.m.w32(imgBuf + 0x7C00, 0x00010020);
          ctx.m.w32(imgBuf + 0x7C04, ctx.call('lc_save_data_crc', imgBuf + 0x7BF8, 12));
        } else if (srcFmt === 4) {
          ctx.m.load(imgBuf + 0x7CB8, Buffer.from('LC07SRA3'));
          ctx.m.w32(imgBuf + 0x7CC0, 0x00030060);
          ctx.m.w32(imgBuf + 0x7CC4, ctx.call('lc_save_data_crc', imgBuf + 0x7CB8, 12));
        }
        assert.equal(ctx.call('lc_save_commit_compressed', imgBuf, 0x8000, rec, sz, scratchBuf, 0x40000), 1);
        ctx.read(imgBuf, 0x8000).copy(img);
      } else {
        ctx.read(rec, sz).copy(img, off);
      }
    }
    if (!compressSuspend && srcFmt === 1) {
      Buffer.from('LC05SRA1').copy(img, 0x7BF8);
      img.writeUInt32BE(0x00010020, 0x7C00);
      ctx.m.load(imgBuf, img);
      img.writeUInt32BE(ctx.call('lc_save_data_crc', imgBuf + 0x7BF8, 12), 0x7C04);
    } else if (!compressSuspend && srcFmt === 4) {
      Buffer.from('LC07SRA3').copy(img, 0x7CB8);
      img.writeUInt32BE(0x00030060, 0x7CC0);
      ctx.m.load(imgBuf, img);
      img.writeUInt32BE(ctx.call('lc_save_data_crc', imgBuf + 0x7CB8, 12), 0x7CC4);
    }
    return img;
  };
  for (const [label, srcFmt, comp] of [
    ['v0 retail', 0, false],
    ['v1 LC05', 1, false],
    ['v2 LC06', 1, true],
    ['v3 LC07', 4, false],
    ['v4 LC08', 4, true],
  ]) {
    const src = buildImage(srcFmt, comp);
    ctx.m.load(imgBuf, src);
    assert.equal(ctx.call('lc_save_upgrade_bag_image', imgBuf, 0x8000, scratchBuf, 0x40000), 1, `upgrade ${label}`);
    assert.equal(ctx.call('lc_save_image_version', imgBuf, 0x8000), 5, `upgraded ${label} must be v5`);
    assert.equal(ctx.call('lc_save_record_valid', imgBuf + 16, 0x1AE0, 0, 7), 1);
    assert.equal(ctx.call('lc_save_record_valid', imgBuf + 0x1AF0, 0x1AE0, 1, 7), 1);
    assert.equal(ctx.m.r8(imgBuf + 16 + 0x200), 0x30, `${label} slot 0 payload preserved`);
    if (srcFmt >= 1) assert.equal(ctx.m.r8(imgBuf + 16 + 0x1850 + 15), 0x5A, `${label} discovery preserved`);
    if (srcFmt >= 4) assert.equal(ctx.m.r8(imgBuf + 16 + 0x1870 + 20), 0xC3, `${label} custom flags preserved`);
    const decBuf = 0x80388000;
    const decSz = ctx.call('lc_save_read_compressed', imgBuf, 0x8000, decBuf, 0x8000);
    assert.equal(decSz, 0x4B08 + 64 + 560 + 128, `${label} suspend decoded to LC10 size (+128 B enemy squad bags)`);
    assert.equal(ctx.m.r8(decBuf + 0x200), 0x30 + 15, `${label} suspend payload preserved`);
    checks++;
  }
  // 1E. Enemy squad supply high-bits (IDs 1..254) round-trip in suspend (20 retail enemy squads;
  //     slots 50..59 past retail g_squad_records[50] MUST stay untouched across lc_load_suspend!)
  {
    ctx.resetCache();
    ctx.cartridge.fill(0);
    for (const slot of [0, 1, 14, 15]) ctx.call('lc_save_initialize_slot', slot);
    const enemyBase = 0x801971F0 + 30 * 25;
    const pastRetailBase = 0x801971F0 + 50 * 25;
    ctx.m.ram.fill(0, ctx.m.phys(enemyBase), ctx.m.phys(enemyBase) + 20 * 25);
    const expectedEnemy = [];
    for (let s = 0; s < 20; ++s) {
      for (let j = 0; j < 10; ++j) {
        const id = ((s * 23 + j * 37) % 254) + 1;
        ctx.m.w8(enemyBase + s * 25 + 13 + j, id);
        expectedEnemy.push(id);
      }
    }
    // Seed resident globals past g_squad_records[50] (e.g. g_character_roster_order at 0x80197710)
    // with one pattern before save and mutate them before load to prove zero OOB high-bit clobber!
    ctx.m.ram.fill(0xAA, ctx.m.phys(pastRetailBase), ctx.m.phys(pastRetailBase) + 10 * 25);
    assert.equal(ctx.call('lc_save_suspend'), 1);
    ctx.call(0x80074BF0, 0x37081383);
    for (let s = 0; s < 20; ++s)
      for (let j = 0; j < 10; ++j)
        ctx.m.w8(enemyBase + s * 25 + 13 + j, ctx.m.r8(enemyBase + s * 25 + 13 + j) & 0x1F);
    const sentinel = Buffer.alloc(10 * 25, 0x55);
    ctx.m.load(pastRetailBase, sentinel);
    ctx.call('lc_load_suspend');
    for (let s = 0; s < 20; ++s)
      for (let j = 0; j < 10; ++j)
        assert.equal(ctx.m.r8(enemyBase + s * 25 + 13 + j), expectedEnemy[s * 10 + j], `enemy squad ${s} slot ${j}`);
    assert.deepEqual(ctx.read(pastRetailBase, 10 * 25), sentinel, 'retail !expandedArmies lc_load_suspend must not clobber RAM past g_squad_records[50]');
    checks++;
  }
}

// ============================================================================
// PART 2: Format 8 (LC11 expanded armies + bagCapacity = 100)
// ============================================================================
{
  const rt8 = compileSaveRuntime(['-DLC_SAVE_RUNTIME_FORMAT=8'], 100);
  const ctx = makeMachine(rt8.code, rt8.entries);
  ctx.cartridge.fill(0);
  for (const slot of [0, 1, 14, 15]) ctx.call('lc_save_initialize_slot', slot);
  ctx.m.w16(0x80250200 + 99 * 4, 240);
  ctx.m.w8(0x80250200 + 99 * 4 + 3, 55);
  const expEnemyBase = 0x801971F0 + 30 * 25;
  ctx.m.ram.fill(0, ctx.m.phys(expEnemyBase), ctx.m.phys(expEnemyBase) + 30 * 25);
  const expectedExpEnemy = [];
  for (let s = 0; s < 30; ++s) {
    for (let j = 0; j < 10; ++j) {
      const id = ((s * 19 + j * 41) % 254) + 1;
      ctx.m.w8(expEnemyBase + s * 25 + 13 + j, id);
      expectedExpEnemy.push(id);
    }
  }
  assert.equal(ctx.call('lc_save_suspend'), 1, 'LC11 28,008 B suspend must compress into 18,976 B');
  ctx.call(0x80074BF0, 0x37081383);
  assert.equal(ctx.call('lc_save_check_slot', 15), 1);
  ctx.m.w16(0x80250200 + 99 * 4, 0);
  ctx.m.w8(0x80250200 + 99 * 4 + 3, 0);
  for (let s = 0; s < 30; ++s)
    for (let j = 0; j < 10; ++j)
      ctx.m.w8(expEnemyBase + s * 25 + 13 + j, ctx.m.r8(expEnemyBase + s * 25 + 13 + j) & 0x1F);
  ctx.call('lc_load_suspend');
  assert.equal(ctx.m.r16(0x80250200 + 99 * 4), 240);
  assert.equal(ctx.m.r8(0x80250200 + 99 * 4 + 3), 55);
  for (let s = 0; s < 30; ++s)
    for (let j = 0; j < 10; ++j)
      assert.equal(ctx.m.r8(expEnemyBase + s * 25 + 13 + j), expectedExpEnemy[s * 10 + j], `expanded enemy squad ${s} slot ${j}`);
  checks++;
}

console.log(JSON.stringify({ ok: true, checks, formats: ['v5/LC10', 'v5/LC11', 'LZSS-Pak'] }));
