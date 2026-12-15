'use strict';
// Shared KMC source-to-block recipe. Placement changes ELF metadata only.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const execFile = require('node:util').promisify(require('node:child_process').execFile);
const {digest, sourcePath} = require('../decomp-evidence.cjs');

const recipeVersion = 2;
const projectionPolicy = 'absolute-bss-common-and-readonly-v1';
const assemblerFlags = ['-G','0','-mips3','-mabi=32','-force-n64align','-EB'];
function compilerFlags(profile = 'kmc-o2') {
  assert.ok(['kmc-o2', 'kmc-o0'].includes(profile), 'Unsupported KMC profile: ' + profile);
  return ['-quiet', profile === 'kmc-o0' ? '-O0' : '-O2', '-meb','-mips3','-mgp32','-mfp32','-G','0',
    '-fno-PIC','-mno-abicalls','-fno-builtin','-funsigned-char'];
}

function stringAt(bytes, start) {
  const end = bytes.indexOf(0, start);
  assert.ok(end >= start, 'Invalid ELF string');
  return bytes.toString('ascii', start, end);
}

function sections(data) {
  assert.equal(data.subarray(0, 7).toString('hex'), '7f454c46010201');
  assert.equal(data.readUInt16BE(18), 8);
  const at = data.readUInt32BE(32), count = data.readUInt16BE(48), stride = data.readUInt16BE(46);
  assert.ok(stride === 40 && at + count * stride <= data.length);
  const names = at + data.readUInt16BE(50) * stride;
  const start = data.readUInt32BE(names + 16);
  const strings = data.subarray(start, start + data.readUInt32BE(names + 20));
  const result = Object.create(null);
  for (let index = 1; index < count; index++) {
    const header = at + index * stride, field = n => data.readUInt32BE(header + n);
    const name = stringAt(strings, field(0)), type = field(4), offset = field(16), size = field(20);
    if (!type) continue;
    assert.ok(!(name in result) && (type === 8 || offset + size <= data.length), 'Invalid ELF section: ' + name);
    result[name] = {index, header, type, flags: field(8), address: field(12), size, align: field(32),
      link: field(24), info: field(28), entrySize: field(36),
      bytes: type === 8 ? Buffer.alloc(0) : data.subarray(offset, offset + size)};
  }
  return result;
}

function symbolRecords(raw) {
  const table = raw['.symtab'], strings = raw['.strtab'];
  assert.ok(table?.type === 2 && table.entrySize === 16 && table.size % 16 === 0 &&
    strings?.type === 3 && table.link === strings.index, 'Invalid ELF symbol table');
  const records = [];
  for (let i = 0; i < table.size; i += 16) {
    const record = table.bytes.subarray(i, i + 16);
    records.push({record, name: stringAt(strings.bytes, record.readUInt32BE()), value: record.readUInt32BE(4),
      size: record.readUInt32BE(8), info: record[12], visibility: record[13], index: record.readUInt16BE(14)});
  }
  return records;
}

// Static storage and COMMON do not necessarily share a contiguous allocation.
// Preserve each relocation's symbol index and addend, including the .bss anchor.
function projectBss(object, raw, symbols, contract) {
  const bss = raw['.bss'], base = contract?.staticBaseNumber;
  const intervals = [];
  function reserve(address, bytes, alignment) {
    assert.ok(Number.isInteger(address) && address >= 0x80000000 && Number.isInteger(bytes) && bytes > 0 &&
      address + bytes <= 0x100000000 && Number.isInteger(alignment) && alignment > 0 &&
      (alignment & (alignment - 1)) === 0 && address % alignment === 0 &&
      intervals.every(([lo, hi]) => address + bytes <= lo || address >= hi), 'Invalid BSS/COMMON placement');
    intervals.push([address, address + bytes]);
  }
  function absolute(sym, value) {
    sym.record.writeUInt32BE(value, 4);
    sym.record.writeUInt16BE(0xfff1, 14);
  }
  if (base != null) {
    assert.ok(Number(contract.staticBase) === base && bss?.type === 8 && bss.flags === 3 && bss.align === 16 &&
      bss.address === 0 && bss.size === contract.staticBytes && bss.size % 16 === 0 &&
      contract.staticSymbols.length > 0, 'Invalid .bss section');
    reserve(base, bss.size, 16);
    const objects = symbols.filter(s => s.index === bss.index);
    const anchors = objects.filter(s => s.info === 3);
    assert.ok(anchors.length === 1 && !anchors[0].name && !anchors[0].value && !anchors[0].size &&
      !anchors[0].visibility && objects.length === contract.staticSymbols.length + 1, 'Invalid .bss symbol census');
    absolute(anchors[0], base);
    anchors[0].record[12] = 0;
    const specs = new Map(contract.staticSymbols.map(s => [s.symbol, s]));
    for (const sym of objects) {
      if (sym === anchors[0]) continue;
      const spec = specs.get(sym.name);
      assert.ok(spec && specs.delete(sym.name) && sym.info === 1 && !sym.visibility && sym.value === spec.offset && sym.size > 0 &&
        sym.size === spec.bytes && sym.value + sym.size <= bss.size, 'Invalid static symbol: ' + sym.name);
      absolute(sym, base + sym.value);
    }
    object.fill(0, bss.header, bss.header + 40);
  } else {
    assert.ok(!bss?.size && !contract?.staticBytes && !contract?.staticSymbols?.length, 'Uncontracted .bss');
  }
  const common = contract?.commonSymbols || [];
  assert.equal(symbols.filter(s => s.index === 0xfff2).length, common.length, 'COMMON census differs');
  for (const spec of common) {
    const matches = symbols.filter(s => s.name === spec.symbol), sym = matches[0];
    assert.ok(matches.length === 1 && sym.index === 0xfff2 && sym.info === 0x11 && !sym.visibility &&
      sym.value === spec.align && sym.size === spec.bytes && Number(spec.vram) === spec.vramNumber,
    'Invalid COMMON symbol: ' + spec.symbol);
    reserve(spec.vramNumber, spec.bytes, spec.align);
    absolute(sym, spec.vramNumber);
  }
  for (const sym of symbols)
    assert.ok(![0xfff2, 0xff00, 0xff03].includes(sym.record.readUInt16BE(14)), 'Unresolved COMMON: ' + sym.name);
}

function validateAllocated(raw, allowed) {
  for (const [name, section] of Object.entries(raw)) {
    if (!section.size || !(section.flags & 3)) continue;
    if (name === '.reginfo' && section.type === 0x70000006 && section.size === 24) continue;
    assert.ok(allowed.has(name), 'Unexpected allocated section: ' + name);
  }
}

function zeroTail(bytes, length, label) {
  assert.ok(Number.isInteger(length) && length >= 0 && length <= bytes.length &&
    bytes.subarray(bytes.length - length).every(byte => byte === 0), 'Nonzero or invalid tail: ' + label);
}

function projectReadonly(object, projections, textSection = '.text') {
  if (!projections.length) return object;
  const raw = sections(object), symbols = raw['.symtab'], rels = raw['.rel' + textSection];
  assert.ok(symbols && rels);
  const entries = [symbols.bytes];
  const anchors = new Map();
  let count = symbols.size / 16;
  for (const p of projections) {
    let found = false;
    for (let i = 0; i < rels.size; i += 8) if (rels.bytes.readUInt32BE(i) === p.offset) {
      assert.equal(rels.bytes.readUInt32BE(i + 4), p.info);
      if (!anchors.has(p.value)) {
        const symbol = Buffer.alloc(16);
        symbol.writeUInt32BE(p.value >>> 0, 4);
        symbol[12] = 0x10; // Global absolute symbol; no instruction or addend changes.
        symbol.writeUInt16BE(0xfff1, 14);
        entries.push(symbol); anchors.set(p.value, count++);
      }
      rels.bytes.writeUInt32BE((anchors.get(p.value) << 8) | (p.info & 255), i + 4);
      found = true; break;
    }
    assert.ok(found, 'Missing qualified read-only relocation');
  }
  const start = (object.length + 3) & ~3;
  object.writeUInt32BE(start, symbols.header + 16);
  object.writeUInt32BE(count * 16, symbols.header + 20);
  return Buffer.concat([object, Buffer.alloc(start - object.length), ...entries]);
}

// Keep assembler-native text alignment only when it owns the terminal bytes.
// Explicit read-only data and compiler switch blocks both start with .rodata.
function assignSections(assembly, g, text) {
  const directives = /^[ \t]*(\.text|\.data|\.section[ \t]+\.rodata)[ \t]*(\r?)$/gm;
  const tables = (g.switchTables || []).flatMap(t => Array(t.occurrences).fill(t));
  let index = 0;
  const result = assembly.replace(directives, (line, directive, cr, offset) => {
    if (directive === '.text') return text === '.text' ? line : '.section ' + text + ',"ax",@progbits' + cr;
    if (!g.tuId) return line;
    const prefix = '.ob64.tu.' + g.tuId;
    if (directive === '.data') {
      assert.ok('.data' in g.sections, 'Uncontracted .data');
      return '.section ' + prefix + '.data,"aw",@progbits' + cr;
    }
    const block = assembly.slice(offset + line.length).split(/^[ \t]*\.(?:text|data|section)\b/m, 1)[0];
    const isTable = /^[ \t]*\.word[ \t]+\.L\d+[ \t]*\r?$/m.test(block);
    const table = isTable ? tables[index++] : null;
    const section = isTable ? table?.section : prefix + '.rodata';
    // An implicit li.s/li.d pool and its switch tables must share one input.
    if (table?.mixed) return line;
    assert.ok(isTable ? section && section in g.sections : '.rodata' in g.sections, 'Uncontracted .rodata block');
    return '.section ' + section + ',"a",@progbits' + cr;
  });
  assert.equal(index, tables.length, 'Missing switch table');
  return result;
}

function validateMembers(g) {
  if (!g.tuId) return;
  assert.match(g.tuId, /^[a-z][a-z0-9_]+$/);
  assert.equal(g.textSection, g.trailingZeroBytes ? '.text' : '.ob64.tu.' + g.tuId);
  assert.ok(g.memberCount > 0 && g.members?.length === g.memberCount &&
    g.targets?.length === g.memberCount, 'Missing TU member');
  const code = g.parts.filter(p => p.code).sort((a, b) => a.offset - b.offset);
  let cursor = 0, part = 0;
  for (const [index, m] of g.members.entries()) {
    assert.ok(m.memberIndex === index && m.tuOffset === cursor && g.targets[index] === m.symbol, 'Invalid TU member order');
    const ranges = g.targetRanges[m.symbol];
    assert.ok(ranges?.length, 'Missing TU member owner');
    for (const range of ranges) {
      const p = code[part++];
      assert.ok(p?.symbol === m.symbol && p.offset === cursor && p.start === g.romBase + cursor && p.address === g.address + cursor &&
        p.size === range.size && p.start === range.start && p.address === range.address, 'Invalid TU owner placement');
      cursor += p.size;
    }
  }
  assert.ok(cursor === g.textBytes && part === code.length, 'Incomplete TU text');
}

// MIPS REL stores the addend in the relocated word. Use the same checks for
// the authenticated unsplit object at intake and the Editor's fresh object.
function dataRelocations(g, raw, symbols, records) {
  const input = name => name === '.text' ? g.textSection : '.ob64.tu.' + g.tuId + name;
  const result = [];
  for (const section of ['.data', '.rodata']) {
    const name = input(section), data = raw[name], rel = raw['.rel' + name];
    const expected = records.filter(r => r.section === section);
    assert.equal(rel?.size || 0, expected.length * 8, 'TU data relocation census: ' + name);
    if (!rel) continue;
    assert.ok(data?.type === 1 && data.flags === (section === '.data' ? 3 : 2) &&
      rel.type === 9 && rel.entrySize === 8 && rel.info === data.index && rel.link === raw['.symtab'].index,
    'Invalid ELF relocation section: ' + name);
    const seen = new Set();
    for (const [i, {offset, symbol}] of expected.entries()) {
      const info = rel.bytes.readUInt32BE(i * 8 + 4), symbolIndex = info >>> 8, target = symbols[symbolIndex];
      assert.ok(rel.bytes.readUInt32BE(i * 8) === offset && offset % 4 === 0 && offset + 4 <= data.size &&
        !seen.has(offset) && (info & 255) === 2 && symbolIndex > 0 && target &&
        (symbol.startsWith('.') ? target.info === 3 && !target.name && target.index === raw[input(symbol)]?.index :
          target.name === symbol && target.info === 0x10 && target.index === 0),
      'Invalid R_MIPS_32: ' + name + '+' + offset + ' ' + symbol);
      seen.add(offset);
      result.push({section, offset, symbol, symbolIndex, addend: data.bytes.readUInt32BE(offset)});
    }
  }
  assert.equal(result.length, records.length, 'Unexpected TU data relocation section');
  return result;
}

function recoverDataRelocations(g, object, records) {
  const raw = sections(object);
  return dataRelocations(g, raw, symbolRecords(raw), records);
}

function validateTuObject(g, raw, symbols, inputName) {
  const text = raw[g.textSection];
  assert.ok(text?.type === 1 && text.flags === 6 && text.size === g.textBytes, 'Invalid TU text section');
  zeroTail(text.bytes, g.trailingZeroBytes, g.tuId);
  for (const table of g.switchTables) {
    const section = raw[inputName(table.section)], part = g.parts.find(p => p.section === table.section);
    assert.equal(section?.size, part.size + table.discarded, 'Invalid switch table extent');
    zeroTail(section.bytes, table.discarded, table.section);
  }
  const functions = symbols.filter(s => s.index === text.index && (s.info & 15) === 2);
  const expected = g.members.flatMap(m => m.functions.map(f => ({...f, offset: m.tuOffset + f.offset})));
  assert.equal(functions.length, expected.length, 'Missing TU function');
  for (const fn of expected) {
    const sym = functions.find(s => s.name === fn.symbol);
    assert.ok(sym && sym.value === fn.offset && sym.size === fn.bytes && sym.info >> 4 === fn.binding,
      'Invalid TU function: ' + fn.symbol);
  }
  for (const name of ['.data', '.rodata']) {
    if (!(name in g.sections)) continue;
    const section = raw[inputName(name)];
    const parts = g.parts.filter(p => p.section === name);
    assert.ok(section?.type === 1 && section.flags === (name === '.data' ? 3 : 2) &&
      section.size === parts.reduce((sum, p) => sum + p.size, 0), 'Invalid TU section: ' + name);
    const objects = symbols.filter(s => s.index === section.index && (s.info & 15) !== 3);
    const specs = g.dataSymbols[name];
    assert.equal(objects.length, specs.length, 'TU data symbol census: ' + name);
    for (const spec of specs) {
      const sym = objects.find(s => s.name === spec.symbol);
      assert.ok(sym && sym.info === (spec.local ? 1 : 0x11) && sym.value === spec.offset &&
        sym.size === spec.bytes && !sym.visibility && sym.value + sym.size <= section.size,
      'Invalid TU data symbol: ' + spec.symbol);
    }
  }
  assert.deepEqual(dataRelocations(g, raw, symbols, g.dataRelocations), g.dataRelocations,
    'TU relocation symbol index or addend differs: ' + g.tuId);
}

function prepareObject(object, g, text) {
  const raw = sections(object), symbols = symbolRecords(raw);
  const inputName = name => {
    if (name === '.text') return text;
    if (g.switchTables?.some(t => t.section === name && t.mixed)) return '.rodata';
    if (g.tuId && ['.data', '.rodata'].includes(name)) return '.ob64.tu.' + g.tuId + name;
    return name;
  };
  const names = Object.keys(g.sections);
  for (const name of names) assert.match(name, /^\.[A-Za-z0-9_.]+$/);
  validateAllocated(raw, new Set([...names.map(inputName), '.bss']));
  if (g.tuId) validateTuObject(g, raw, symbols, inputName);
  projectBss(object, raw, symbols, g.bssContract);
  for (const name of names) {
    const section = raw[inputName(name)];
    assert.equal(section?.type, 1, 'Missing compiled section: ' + name);
    object.writeUInt32BE(4, section.header + 32);
    // GNU 2.6 may mark an implicit li.d literal pool non-allocatable.
    if (inputName(name) === '.rodata') object.writeUInt32BE(2, section.header + 8);
  }
  const projected = projectReadonly(object, g.projections || [], text);
  // Only assign undefined references. In particular never hide a local, TU
  // function or a projected absolute definition behind a linker-script symbol.
  const undefinedNames = new Set(symbols.filter(s => !s.index).map(s => s.name));
  for (const s of symbols) if (s.index) undefinedNames.delete(s.name);
  const assignments = Object.entries(g.bindings).filter(([name]) => undefinedNames.has(name)).map(([name, value]) => {
    assert.match(name, /^[A-Za-z_][A-Za-z0-9_]*$/);
    return name + ' = 0x' + value.toString(16) + ';';
  });
  const placements = names.map(name => name + ' 0x' + g.sections[name].toString(16) + ' : { *(' + inputName(name) + ') }');
  return {object: projected, script: [...assignments, 'SECTIONS {', ...placements, '}', ''].join('\n')};
}

function extractBlocks(linked, g) {
  validateAllocated(linked, new Set(Object.keys(g.sections)));
  return g.parts.map(part => {
    const section = linked[part.section], pad = part.trailingZeroPadding || 0;
    const end = part.offset + part.size + pad;
    assert.ok(section && part.offset >= 0 && part.size > 0 && end <= section.size);
    if (part.code || g.tuId) assert.equal(section.address + part.offset, part.address);
    const payload = section.bytes.subarray(part.offset, end);
    if (pad) zeroTail(payload, pad, part.section);
    assert.equal(digest(payload), part.sha256, 'Compiled C differs at ROM ' + part.start.toString(16));
    return {start: part.start, address: part.address, code: part.code, size: part.size,
      bytes: Buffer.from(payload.subarray(0, part.size))};
  });
}

function sourceVerifier(native) {
  const hashes = new Map();
  function verifyFile(relative, file, hash) {
    assert.equal(file, 'game/accepted/library/' + sourcePath(relative));
    if (!hashes.has(file)) hashes.set(file, digest(fs.readFileSync(path.join(native, file))));
    assert.equal(hashes.get(file), hash, 'Changed accepted source: ' + file);
  }
  function verify(g) {
    verifyFile(g.sourcePath, g.source, g.sourceSha256);
    for (const h of g.headers) verifyFile(h.path, h.file, h.sha256);
    validateMembers(g);
    compilerFlags(g.compilerProfile);
  }
  return verify;
}

function createCompiler(native, tools) {
  const pins = require('../../rebuild/toolchain.json').tools;
  for (const [name, hash] of Object.entries(pins))
    assert.equal(digest(fs.readFileSync(path.join(tools, name))).toLowerCase(), hash);
  const env = {...process.env};
  for (const key of ['C_INCLUDE_PATH','CPLUS_INCLUDE_PATH','OBJC_INCLUDE_PATH','DEPENDENCIES_OUTPUT','SUNPRO_DEPENDENCIES'])
    delete env[key];
  const library = path.join(native, 'game/accepted/library');
  const verify = sourceVerifier(native);
  async function compile(g, dir, plan) {
    verify(g);
    const run = (tool, args) => execFile(path.join(tools, tool), args,
      {cwd: dir, env, windowsHide: true, timeout: 60000, maxBuffer: 16 * 1024 * 1024});
    await run('cpp.exe', ['-P','-undef','-nostdinc','-D__mips=3','-D__mips__','-D_MIPSEB','-D__MIPSEB__',
      '-I', path.join(library, 'include'), '-I', library, path.join(native, g.source), 'source.i']);
    const cc1 = [...compilerFlags(g.compilerProfile), 'source.i','-o','source.s'];
    await run('cc1.exe', cc1);
    const text = g.textSection || (g.sectionAssigned ? '.ob64.text' : '.text');
    const file = path.join(dir, 'source.s');
    const assembly = fs.readFileSync(file, 'utf8');
    const assigned = g.tuId || g.sectionAssigned ? assignSections(assembly, g, text) : assembly;
    if (assembly !== assigned) fs.writeFileSync(file, assigned);
    const assemble = [...assemblerFlags,'-o','source.o','source.s'];
    await run('mips-kmc-elf-as.exe', assemble);
    const raw = fs.readFileSync(path.join(dir, 'source.o'));
    const {object, script} = prepareObject(plan ? Buffer.from(raw) : raw, g, text);
    if (plan) {
      // A packaged editor has no Node runtime. Carry only section directives,
      // linker assignments and ELF metadata, bound to the exact compiler output.
      const lines = assembly.split('\n'), directives = [];
      assigned.split('\n').forEach((line, i) => {
        if (line !== lines[i]) {
          assert.match(line, /^\.section /);
          directives.push([i, line]);
        }
      });
      const metadata = [];
      const sectionsAt = raw.readUInt32BE(32);
      const allowed = [[sectionsAt, sectionsAt + 40 * raw.readUInt16BE(48)]];
      for (const section of Object.values(sections(raw))) {
        if (section.type !== 2 && section.type !== 9) continue;
        const offset = raw.readUInt32BE(section.header + 16);
        allowed.push([offset, offset + section.size]);
      }
      for (let i = 0; i < raw.length;) {
        if (raw[i] === object[i]) { i++; continue; }
        const start = i++;
        while (i < raw.length && raw[i] !== object[i]) ++i;
        assert.ok(allowed.some(([lo, hi]) => start >= lo && i <= hi), 'Only ELF metadata may change');
        metadata.push([start, object.subarray(start, i).toString('hex')]);
      }
      if (object.length > raw.length)
        metadata.push([raw.length, object.subarray(raw.length).toString('hex')]);
      Object.assign(plan, {recipeVersion, projectionPolicy, cc1, assemble, text, directives,
        objectSha256: digest(raw), metadata, script});
    }
    fs.writeFileSync(path.join(dir, 'source-link.o'), object);
    fs.writeFileSync(path.join(dir, 'source.ld'), script);
    await run('mips-kmc-elf-ld.exe', ['-EB','-m','elf32bmip','-T','source.ld','-o','source.elf','source-link.o']);
    return extractBlocks(sections(fs.readFileSync(path.join(dir, 'source.elf'))), g);
  }
  return {pins, verify, compile};
}

module.exports = {sections, symbolRecords, prepareObject, createCompiler, sourceVerifier, recipeVersion, projectionPolicy, compilerFlags, assemblerFlags,
  validateMembers, validateAllocated, projectBss, extractBlocks, recoverDataRelocations};
