#include "game/army_records.h"
#include "game/runtime_unit_source.h"
typedef struct { u8 bytes[52]; } Record52;
typedef struct { u8 bytes[56]; } Record56;

extern Record52 g_scenario_character_records[];
extern Record56 g_player_character_records[];

/* Return the first member with status bit 1 set, falling back to member slot zero. */
void *func_0012E7E8(void *unitView)
{
    RuntimeUnitSource *unit = unitView;
    s32 slot;
    SquadRecord *source = &g_squad_records[unit->source_index];
    /* Keep base + slot before the two-byte field displacement; folding the
       field into the row base reverses KMC address-add operands. */
    for (slot = 0; slot < 5; slot++) {
        u32 member_index = *(u8 *)((u32)source + slot + 2);
        u8 *character_bytes;
        if (member_index >= 100) {
            continue;
        }
        if (unit->source_index < 30) {
            character_bytes = g_player_character_records[member_index].bytes;
        } else {
            character_bytes = g_scenario_character_records[member_index].bytes;
        }
        if (character_bytes[0x33] & 2) {
            break;
        }
    }
    slot = slot < 5 ? slot : 0;
    if (unit->source_index >= 30) {
        return g_scenario_character_records[*(u8 *)((u32)source + slot + 2)].bytes;
    }
    return g_player_character_records[*(u8 *)((u32)source + slot + 2)].bytes;
}
