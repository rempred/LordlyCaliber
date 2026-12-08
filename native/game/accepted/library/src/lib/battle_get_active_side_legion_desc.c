#include "game/army_records.h"
#include "game/battle_clash.h"

u8 *battle_find_side_legion_desc(s32 enemy);

inline u8 *battle_get_active_side_legion_desc(s32 side) {
    BattleSideSource *p = &g_battle_side1_source;
    if (!side) {
        p--;
    }
    if (p->flags & 1) {
        return (u8 *)(LegionRecord *)battle_find_side_legion_desc(side);
    }
    return ((void *)0);
}
