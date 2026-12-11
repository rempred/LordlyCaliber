#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/unit_cleanup.h"

typedef struct { u8 bytes[52]; } MemberRecord52;

extern MemberRecord52 g_scenario_character_records[];
extern u16 D_8019532C[];
extern u8 D_80195480[];
extern void func_80093380(void *destination, s32 bytes);

/* Clear a source's 0x34-byte characters and reset its runtime unit. */
void stage_clear_scenario_squad(s32 source_index)
{
    SquadRecord *source_record = &g_squad_records[source_index];
    MapUnit *unit = g_map_unit_ptrs[source_index];
    s32 slot;

    if (source_record->flags & 1) {
        for (slot = 0; slot < 5; slot++) {
            s32 member_index = source_record->members[slot];
            if (member_index != 0) {
                if (member_index >= 100) {
                    D_8019532C[member_index] = 0;
                    D_80195480[member_index] = 0;
                } else {
                    func_80093380(&g_scenario_character_records[member_index], 52);
                }
            }
        }
        func_80093380(source_record, 25);
    }
    source_record->flags = 0x80;
    func_0010746C(unit);
    unit->flags &= ~1;
    unit->flags &= ~0x10;
    unit->flags &= ~8;
}
