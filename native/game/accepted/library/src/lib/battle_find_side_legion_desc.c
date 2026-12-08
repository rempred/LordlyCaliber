#include "game/army_records.h"
#include "game/battle_clash.h"

u8 *battle_find_side_legion_desc(s32 side)
{
    BattleSideSource *descriptor = &g_battle_side0_source + 1;
    s32 legion_index;
    u8 *first_squad;
    LegionRecord *legion;
    u8 *base;
    s32 offset;
    if (!side)
        descriptor--;

    legion_index = 0;
    base = g_legion_records[0].squads;
    legion = (LegionRecord *)(base - 2);
    first_squad = base;
    offset = 0;
    for (; legion_index < 10; legion_index++) {
        if (((u8 *)0x801969B9)[offset] & 1) {
            int group_index = descriptor->squad_index;
            LegionRecord *result = legion;
            u8 *slot = first_squad;
            do {
                if (*slot == group_index)
                    return (u8 *)result;
            } while (++slot < first_squad + 5);
        }
        legion++;
        first_squad += sizeof(LegionRecord);
        offset += sizeof(LegionRecord);
    }
    return 0;
}
