'use strict';
// Execute the linked roster builder through the first formation callback.
// Keep resource, drawing and downstream battle processing outside the fixture.
const assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');
module.exports = function battleMembers(f) {
    const m = new FloatMips();
    m.ram = new Uint8Array(0x400000);
    const s = f.symbols, scene = 0x80320000, stop = 0x80000100;
    const clash = 0x801976d8, playerPool = 0x80190f80;
    if (f.segments) {
        const want = new Set(['permanent', 'overflow', 'ovl_10']);
        for (const seg of f.segments) if (want.has(seg.scope)) m.load(seg.vram, Buffer.from(seg.hex, 'hex'));
    } else {
        m.load(f.codeAddress, Buffer.from(f.code, 'hex'));
    }
    const e = f.entries || {};
    const sceneCtx = e.g_battle_scene_context || 0x801ce8bc;
    const appendPrimary = e.battle_scene_append_primary_node || 0x801adadc;
    const initScenarioActor = e.battle_roster_init_actor_from_scenario_member || 0x801c9478;
    const setupFormation = e.battle_roster_setup_actor_at_formation_position || 0x801c974c;
    m.w32(sceneCtx, scene);
    m.trap(0x80093380, c => c.load(c.get('a0'), Buffer.alloc(c.get('a1'))));
    m.trap(appendPrimary, () => {});
    m.trap(initScenarioActor, c => {
        const actor = c.get('a0'), id = c.get('a1'), row = s.lc_enemy_characters + id * 52;
        c.w8(actor + 246, id);
        c.w16(actor + 32, c.r16(row + 24));
        c.w16(actor + 34, c.r16(row + 22));
    });
    let actor, checks = 0;
    m.trap(setupFormation, c => { actor = c.get('a0'); c.set('ra', stop); });
    for (const side of [0, 1]) for (const squad of [0, 29, 30, 59, 60]) {
        for (const id of [1, 7, 99, 100, 144, 219, 254]) for (const tag of [1, 2]) {
            if (squad < 30 && id >= 220) continue;
            const enemy = squad >= 30, soldier = enemy ? tag === 2 : id >= 100;
            m.load(scene, Buffer.alloc(0x6100));
            m.load(clash, Buffer.alloc(28));
            m.load(s.lc_capacity_sources, Buffer.alloc(61 * 25));
            m.w8(clash + 1, side);
            m.w8(clash + 4 + 12 * side, squad);
            m.w8(s.lc_capacity_sources + squad * 25 + 2, id);
            m.w8(s.lc_enemy_types + id, tag);
            if (enemy || id < 100) {
                const row = enemy ? s.lc_enemy_characters + id * 52 : 0x80193bc0 + id * 56;
                m.w16(row + 24, 71);
                m.w16(row + 22, 91);
            }
            m.w16(s.lc_enemy_soldier_hp + id * 2, 321);
            m.w8(s.lc_enemy_soldier_state + id, 5);
            m.w16(s.lc_enemy_soldier_max_hp, 777);
            if (!enemy && soldier) {
                m.w16(playerPool + 4 + (id - 100) * 2, 123);
                m.w16(playerPool + 2, 888);
                m.w8(playerPool + 244 + id - 100, 4);
            }
            actor = 0;
            m.set('a0', 0);
            m.set('sp', 0x80350000);
            m.call(f.entries.battle_roster_build_scene_actors, stop);
            assert.equal(actor, scene + 0x1c4);
            assert.deepEqual([m.r8(actor + 246), m.r16(actor + 32), m.r16(actor + 34), m.r32(actor + 64) & 2],
                [id, soldier ? (enemy ? 321 : 123) : 71, soldier ? (enemy ? 777 : 888) : 91, soldier ? 2 : 0],
                JSON.stringify({side, squad, id, tag}));
            checks++;
        }
    }
    return checks;
};
