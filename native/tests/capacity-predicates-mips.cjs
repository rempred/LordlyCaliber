'use strict';
// Check both character banks and row-zero fallback in the actual C consumers.
const assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');
function predicates(f) {
    const m = new FloatMips(), s = f.symbols;
    m.ram = new Uint8Array(0x400000);
    if (f.segments) {
        const want = new Set(['permanent', 'overflow', 'slab:loader-dma-00087200', 'ovl_09']);
        for (const seg of f.segments) if (want.has(seg.scope)) m.load(seg.vram, Buffer.from(seg.hex, 'hex'));
    } else {
        m.load(f.codeAddress, Buffer.from(f.code, 'hex'));
    }
    let checks = 0;
    for (const name of ['army_org_get_character_class_ids', 'stage_map_get_character_class_ids']) {
        for (const pool of [0, 1]) for (const id of [1, 99, 100, 128, 219, 254]) for (const tag of [1, 2]) {
            const base = pool ? s.lc_enemy_characters : 0x80193bc0;
            const row = base + id * (pool ? 52 : 56);
            const out = 0x80358000;
            m.w8(s.lc_enemy_types + id, tag);
            m.w8(base + 17, 1); m.w8(base + 18, 2);
            if (pool || id < 100) { m.w8(row + 17, 42); m.w8(row + 18, 50); }
            m.w16(out, 0);
            m.set('sp', 0x80350000);
            [pool, id, out, out + 1].forEach((x, i) => m.set('a' + i, x));
            m.call(f.entries[name]);
            assert.equal(m.r16(out), (pool ? tag === 2 : id >= 100) ? 0x0102 : 0x2a32, name);
            checks++;
        }
    }
    return checks;
}
module.exports = predicates;
if (require.main === module) {
    const f = JSON.parse(require('node:fs').readFileSync(process.argv[2]));
    console.log({predicates: predicates(f), battle: require('./capacity-extra-mips.cjs')(f)});
}
