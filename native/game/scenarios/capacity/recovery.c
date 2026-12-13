#include "game/army_records.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/battle_clash.h"
#include "member.h"

static unsigned heal(unsigned hp, unsigned limit)
{
    unsigned next = hp + LC_REST_HEALING;
    return next < limit ? next : limit;
}

static unsigned recover_soldier(unsigned hp, unsigned maximum)
{
    unsigned third = maximum / 3;
    if (hp <= third) return heal(hp, third);
    if (hp <= 2 * third) return heal(hp, 2 * third);
    return heal(hp, maximum);
}

u8 stage_unit_recover_fatigue_and_hp(MapUnit *unit)
{
    unsigned slot, source = unit->squad_index;
    u8 highest = 0;
    for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {
        unsigned id = g_squad_records[source].members[slot];
        CharacterRecord *row;
        if (!id) continue;
        if (lc_member_is_soldier(source, id)) {
            u16 *hp;
            unsigned maximum;
            if (unit->flags & MAP_UNIT_FLAG_PLAYER) {
                if (g_player_soldier_pool.status_flags[id - 100] & CHARACTER_STATUS_PETRIFIED) continue;
                hp = &g_player_soldier_pool.hp[id - 100];
                maximum = g_player_soldier_pool.max_hp;
            } else {
                if (lc_enemy_soldier_state[id] & CHARACTER_STATUS_PETRIFIED) continue;
                hp = &lc_enemy_soldier_hp[id];
                maximum = lc_enemy_soldier_max_hp;
            }
            *hp = recover_soldier(*hp, maximum);
            continue;
        }
        row = source < SQUAD_RECORD_COUNT ? &g_player_character_records[id].record
                                          : &g_scenario_character_records[id];
        if (!row->secondary_class_id || !row->hp || (row->status_flags & CHARACTER_STATUS_PETRIFIED)) continue;
        row->fatigue = row->fatigue > 2 ? row->fatigue - 2 : 0;
        if (highest < row->fatigue) highest = row->fatigue;
        if (row->hp < row->max_hp) row->hp = heal(row->hp, row->max_hp);
    }
    return highest;
}
