'use strict';
const fs = require('node:fs');
const zlib = require('node:zlib');

function readRom(file) {
    const b = fs.readFileSync(file);
    if (b.readUInt32BE(0) === 0x37804012) b.swap16();
    return b;
}

function readManifest(rom) {
    const off = 0x27c5c00;
    if (rom.length < off + 96 || rom.subarray(off, off + 8).toString() !== 'LCBF0001')
        return null;
    const payloadOffset = rom.readUInt32BE(off + 12);
    const payloadSize = rom.readUInt32BE(off + 16);
    const flags = rom.readUInt32BE(off + 20);
    const raw = rom.subarray(payloadOffset, payloadOffset + payloadSize);
    const jsonBytes = (flags & 1) ? zlib.inflateSync(raw.subarray(4)) : raw;
    return JSON.parse(jsonBytes.toString('utf8'));
}

function readLayout(romPath) {
    if (!romPath) return null;
    const layoutPath = romPath + '.layout.json';
    if (!fs.existsSync(layoutPath)) return null;
    return JSON.parse(fs.readFileSync(layoutPath, 'utf8'));
}

function symbolAddress(layout, name, fallback) {
    if (layout && Array.isArray(layout.symbols)) {
        for (const row of layout.symbols) {
            if (row[2] === name) return row[7] >>> 0;
        }
    }
    return fallback >>> 0;
}

function loadOverlay(m, rom, overlayId, defaultVram, defaultRomStart, defaultRomEnd) {
    const desc = 0x387c0 + overlayId * 40;
    if (rom.length >= desc + 40) {
        const vram = rom.readUInt32BE(desc);
        const romStart = rom.readUInt32BE(desc + 8);
        const romEnd = rom.readUInt32BE(desc + 12);
        if (vram >= 0x80000000 && romEnd > romStart && romEnd <= rom.length) {
            m.load(vram, rom.subarray(romStart, romEnd));
            return { vram, romStart, romEnd };
        }
    }
    m.load(defaultVram, rom.subarray(defaultRomStart, defaultRomEnd));
    return { vram: defaultVram, romStart: defaultRomStart, romEnd: defaultRomEnd };
}

function loadClassAndOverflow(m, rom, layout) {
    if (rom.subarray(0x5dc80, 0x5dc88).toString() === 'LC05CLAS') {
        const at = rom.readUInt32BE(0x5dc8c);
        const size = rom.readUInt32BE(0x5dc90);
        const ram = rom.readUInt32BE(0x5dc98);
        m.load(ram, rom.subarray(at, at + size));
    }
    if (layout && layout.overflow && layout.overflow.romStart) {
        const ov = layout.overflow;
        m.load(ov.ramBase >>> 0, rom.subarray(ov.romStart, ov.romEnd));
        if (ov.bssBytes > 0)
            m.load(ov.bssBase >>> 0, Buffer.alloc(ov.bssBytes));
    }
}

function findMovementData(rom) {
    if (rom.subarray(0x5dc80, 0x5dc88).toString() !== 'LC05CLAS')
        return null;
    const at = rom.readUInt32BE(0x5dc8c);
    const size = rom.readUInt32BE(0x5dc90);
    const ram = rom.readUInt32BE(0x5dc98);
    const slice = rom.subarray(at, at + size);
    const rel = slice.indexOf(Buffer.from('LCMOVD02'));
    if (rel < 0) return null;
    const base = ram + rel;
    const d = slice.subarray(rel);
    return {
        offset: at + rel,
        ram: base >>> 0,
        rules: (base + d.readUInt32BE(16)) >>> 0,
        initial: (base + d.readUInt32BE(24)) >>> 0,
        working: (base + d.readUInt32BE(28)) >>> 0,
        speeds: (base + d.readUInt32BE(32)) >>> 0,
        kinds: (base + d.readUInt32BE(36)) >>> 0,
        priority: (base + d.readUInt32BE(40)) >>> 0,
        rows: d.readUInt32BE(44),
        count: d.readUInt32BE(48),
        curve: (base + d.readUInt32BE(52)) >>> 0,
        setupEntry: d.readUInt32BE(56) >>> 0,
    };
}

module.exports = {
    readRom,
    readManifest,
    readLayout,
    symbolAddress,
    loadOverlay,
    loadClassAndOverflow,
    findMovementData,
};
