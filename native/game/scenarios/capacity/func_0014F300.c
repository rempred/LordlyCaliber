#include "enemy-capacity.h"
#include "game/army_records.h"
#include "game/character_record.h"

extern u8 class_get_item_capacity(int primary_class, int alternate_class);

u32 func_0014F300(s32 source_word)
{
    unsigned source = (u8)source_word;
    const SquadRecord *squad = &g_squad_records[source];
    unsigned slot, total = 0;
    for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {
        unsigned member = squad->members[slot];
        if (!member) continue;
        if (lc_member_is_soldier(source, member)) ++total;
        else {
            const CharacterRecord *row = source < SQUAD_RECORD_COUNT
                ? &g_player_character_records[member].record : &g_scenario_character_records[member];
            total += class_get_item_capacity(row->primary_class_id, row->secondary_class_id);
        }
    }
    return (u16)total;
}
