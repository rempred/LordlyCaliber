'use strict';
const {decodeLz} = require('./support/resources.cjs');
const {parseLayout, loadScope, loadOverflow, readShiftableManifest} = require('./support/linked-layout.cjs');
// Execute freshly exported Wave A event programs and mission runtime hooks.
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');
const assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');

const directory = process.argv[2];
if (!directory) throw Error('Supply the exported mission test directory');
const expected = JSON.parse(fs.readFileSync(path.join(directory, 'mission-fixture.json'), 'utf8'));
const files = fs.readdirSync(directory).filter(name => /\.(z64|v64)$/i.test(name));
const selected = process.argv[3] || expected.rom;
if (!selected) assert.equal(files.length, 1, 'select a ROM filename when the fixture has variants');
const romFile = path.resolve(directory, selected || files[0]);
const rom = fs.readFileSync(romFile);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
assert.equal(rom.readUInt32BE(0), 0x80371240);
assert([2, 3].includes(expected.event) || (expected.event >= 115 && expected.event < 179));
assert(expected.location >= 1 && expected.location <= 40);
assert(expected.battlefield >= 1 && expected.battlefield < 133);
assert(expected.completionFlag >= 256 && expected.completionFlag < 768);

const manifest = readShiftableManifest(rom);
assert.ok(manifest && manifest.missionRuntime === true, 'Wave A missionRuntime manifest required');
const layout = parseLayout(romFile + '.layout.json');
assert.ok(layout, 'Shiftable layout sidecar required');

const directoryBase = expected.event < 115 ? 0x9398e8 : 0x27c5800;
const key = rom.readUInt32BE(directoryBase + 4 + expected.event * 4);
assert(key, 'the custom event directory entry must be populated');
const start = 0x594280 + key;
const length = rom.readUInt32BE(start);
const program = Buffer.from(decodeLz(rom.subarray(start + 4, start + 4 + length)));
const descriptor = 0x5dc80;
assert.equal(rom.toString('ascii', descriptor, descriptor + 8), 'LC05CLAS');
const dataOffset = rom.readUInt32BE(descriptor + 12);
const dataSize = rom.readUInt32BE(descriptor + 16);
const dataAddress = rom.readUInt32BE(descriptor + 24);
const metadata = rom.subarray(dataOffset + dataSize - 32, dataOffset + dataSize);
assert.equal(metadata.toString('ascii', 0, 8), 'LCFLAGS1');
const bank = metadata.readUInt32BE(8);
const PROGRAM = 0x80700000, SP = 0x807ff000;
const SCOPE_40E80 = 'slab:cold-boot-loader-00040e80';
const SCOPE_OVL03 = 'ovl_03';
const SCOPE_OVL07 = 'ovl_07';
const SCOPE_171EA0 = 'slab:scenario-loader-00171ea0';
const sym40 = a => layout.sym(a, SCOPE_40E80);
const sym03 = a => layout.sym(a, SCOPE_OVL03);
const sym07 = a => layout.sym(a, SCOPE_OVL07);
const sym17 = a => layout.sym(a, SCOPE_171EA0);

function machine(row = expected.event) {
  const m = new FloatMips();
  m.load(0x80163910, rom.subarray(0x39810, 0x66e10));
  loadScope(m, rom, layout, SCOPE_40E80, 0x8016af80, 0x40e80, 0x66e10);
  loadOverflow(m, rom, layout);
  m.load(dataAddress, rom.subarray(dataOffset, dataOffset + dataSize));
  m.load(PROGRAM, program);
  m.w8(0x801936a8, row);
  m.w8(0x801936aa, expected.location);
  m.w8(0x80196a9a, expected.location);
  m.w32(0x80197b1c, PROGRAM);
  m.w32(0x80197b18, PROGRAM);
  m.set('sp', SP);
  return m;
}
const read = (m, address, length) => Buffer.from(m.ram.subarray(m.phys(address), m.phys(address) + length));
const flag = (m, id) => (m.r8(bank + ((id - 256) >> 3)) >> ((id - 256) & 7)) & 1;
const entries = group => {
  const output = [];
  for (let at = program.readUInt16BE(group * 2);; at += 2) {
    assert(at + 2 <= program.length, 'handler list exceeds event resource');
    const entry = program.readUInt16BE(at);
    if (entry === 65535) return output;
    assert(entry >= 12 && entry + 2 <= program.length && !(entry & 1));
    output.push(entry);
  }
};
const vmExec = sym40(0x80170954);
function execute(m, entry) {
  let pc = entry;
  const scenes = [];
  for (let count = 0; count < 1024; ++count) {
    assert(pc >= 12 && pc + 2 <= program.length && !(pc & 1));
    const op = program[pc];
    m.set('sp', SP);
    m.set('a0', PROGRAM);
    m.w16(0x80197b04, pc / 2);
    m.call(vmExec, 0x80000100, 50000);
    if (op === 0x10) {
      assert.equal(m.r16(0x8018f1a2), 0x8002);
      scenes.push(m.r16(0x8018f1a0) & 0x3fff);
    }
    if (op === 0x11 || op === 0x12 || op === 0x2f) return {scenes, op};
    pc = (m.r16(0x80197b04) + 1) * 2;
  }
  throw Error('The authored handler did not terminate');
}
assert.equal(entries(0).length, 1, 'one opening template handler');
assert.equal(entries(5).length, 1, 'one closing template handler');
let nativeCases = 0;
for (const pattern of [0, 0xa5, 255]) {
  const m = machine();
  m.load(bank, Buffer.alloc(64, pattern));
  const before = read(m, bank, 64);
  const opened = execute(m, entries(0)[0]);
  assert.equal(opened.op, 0x11);
  assert(opened.scenes.includes(1078));
  assert.equal(m.r8(0x801936a7), expected.battlefield);
  assert.equal(m.r16(0x8018f1a2), 0x8003);
  assert.deepEqual(read(m, bank, 64), before);
  m.load(0x80196a86, Buffer.alloc(10, 0xaa));
  m.load(0x80196a93, Buffer.alloc(5, 255));
  const closed = execute(m, entries(5)[0]);
  assert.equal(closed.op, 0x11);
  assert.equal(flag(m, expected.completionFlag), 1);
  assert.equal(m.r16(0x8018f1a2), 0x8005);
  assert.equal(m.r8(0x801936a8), 0);
  nativeCases += 2;
}
// Execute Wave A field release (ovl_03) with shifted D_801E7D62 (ovl_07).
const release = machine();
loadScope(release, rom, layout, SCOPE_OVL03, 0x8019ee50, 0xebbb0, 0xf9ff0);
for (const target of [0x80089a10, 0x80221cb8, 0x8007485c, 0x80079618])
  release.trap(target, () => {});
const victoryAddr = sym07(0x801e7d62);
const releaseEntry = sym03(0x8019f974);
function checkRelease(key, result, mode, victory, event, scene, vmMode, parentMode, expectedMode) {
  const frame = 0x80710000, parent = frame + 8;
  release.w32(0x800c4bbc, frame);
  release.w32(frame, parentMode === null ? 0 : parent);
  release.w16(frame + 4, 3);
  release.w16(parent + 4, parentMode ?? 0);
  release.w16(0x800e810e, mode);
  release.w32(0x801ab84c, result >>> 0);
  release.w8(0x8018f481, key);
  release.w32(sym07(0x801f0de0), 0);
  release.w16(victoryAddr, victory);
  release.w8(0x801936a8, event);
  release.w16(0x8018f1a0, scene);
  release.w16(0x8018f1a2, vmMode);
  release.w16(0x800c4c26, 0xffff);
  release.set('sp', SP);
  release.call(releaseEntry, 0x80000100, 10000);
  assert.equal(release.r16(0x800c4c26), expectedMode);
  assert.equal(release.get('sp'), SP);
  nativeCases++;
}
const originalModes = [0xfffe, 0xfffd, 0xfffe, 0xfffd, 0xfffe, 1, 6, 2, 0x8002, 0x15, 0xfffe];
for (const key of [1, 65, 66, expected.battlefield]) {
  for (const mode of [0, 3]) {
    for (let result = -4; result <= 6; ++result) {
      const native = !mode || ([65, 66].includes(key) && result === -3) ? 0xfffe : originalModes[result + 4];
      checkRelease(key, result, mode, 0, expected.event, 0, 0xfffe, null, native);
    }
  }
}
for (const key of [1, expected.battlefield]) {
  checkRelease(key, -2, 3, 0x301, 0, 0, 0x8005, null, 0x8005);
  checkRelease(key, -2, 3, 0x302, 0, 0, 0x8005, null, 0x8005);
  checkRelease(key, -2, 3, 0x302, 0, 0, 0x8005, 5, 0xfffe);
  checkRelease(key, -2, 3, 0x302, 0, 0, 0x8005, 2, 0x8005);
  checkRelease(key, -2, 3, 0x401, 0, 0, 0x8005, null, 0xfffe);
  checkRelease(key, -2, 3, 0x302, expected.event, 0, 0x8005, null, 0xfffe);
  checkRelease(key, -2, 3, 0x302, 0, 1078, 0x8005, null, 0xfffe);
  checkRelease(key, -2, 3, 0x302, 0, 0, 0xfffe, null, 0xfffe);
  checkRelease(key, 4, 3, 0x302, expected.event, 1078, 0x8005, null, 0x8002);
}
const authoredAt = rom.indexOf('LC08MSSN', 0x2800000);
if (authoredAt >= 0) {
  const packedSize = rom.readUInt32BE(authoredAt + 20);
  const authored = JSON.parse(zlib.inflateSync(rom.subarray(authoredAt + 68, authoredAt + 64 + packedSize)).toString());
  const fnVictory = layout.byName.get('lc_authored_mission_victory');
  const fnBriefing = layout.byName.get('lc_authored_mission_briefing_site');
  assert.ok(fnVictory && fnBriefing, 'Wave A victory and briefing helpers must be linked');
  const m = machine();
  loadScope(m, rom, layout, SCOPE_OVL07, 0x801acbb0, 0x101300, 0x143090);
  loadScope(m, rom, layout, SCOPE_171EA0, 0x80200b00, 0x171ea0, 0x17a260);
  m.trap(0x801a63fc, c => c.setSingle(0, 0));
  const points = 0x80710000, opposing = 0x801f2700;
  m.w32(0x800e7a90, points);
  m.w8(0x800e7ac5, 0);
  m.w32(sym07(0x801f0d28), opposing);
  for (const row of authored) {
    const fallback = Math.max(0, row.snapshot.units.objective - 1);
    const count = Math.max(2, fallback + 1);
    m.w8(0x8018f481, row.key);
    m.w32(sym07(0x801f1070), count);
    m.w32(opposing, 0);
    m.set('sp', SP);
    m.call(fnBriefing, 0x80000100, 10000);
    assert.equal(m.r[2] | 0, fallback);
    if (row.mode !== 'exact') {
      const objective = row.snapshot.units.objective;
      m.w32(sym07(0x801f1070), objective);
      const site = 0x801951cc + (objective - 1) * 36;
      for (const [flags, res] of [[4, 0], [0, 0], [6, 0], [2, 1], [0x2012, 1]]) {
        m.w16(site, flags);
        m.set('sp', SP);
        m.call(fnVictory, 0x80000100, 10000);
        assert.equal(m.r[2] >>> 0, res);
        nativeCases++;
      }
    }
  }
}
console.log(`PASS ${nativeCases} exported Wave A native mission cases (row ${expected.event}, release switch, authored victory & briefing).`);
