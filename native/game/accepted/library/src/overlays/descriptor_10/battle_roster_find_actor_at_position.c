#include "game/battle_roster_types.h"
#include "game/battle_position_lookup.h"
#include "game/battle_scene.h"

static inline BattleRosterRecord *battle_roster_lookup_actor_inline(u32 actor_index) {
    u8 *scene_bytes = (u8 *)g_battle_scene_context;
    s32 roster_byte_offset;
    if (actor_index < 20) {
        roster_byte_offset = actor_index * 0xF8;
        if (((BattleRosterRecord *)(scene_bytes + roster_byte_offset + 0x1C4))->primary_class_id.word != 0) {
            return (BattleRosterRecord *)(scene_bytes + (roster_byte_offset + 0x1C4));
        }
    }
    return ((void *)0);
}
/* Return the first eligible actor at this formation position. */
void *battle_roster_find_actor_at_position(u32 formation_column, s32 formation_row) {
    s32 actor_index;
    BattleRosterRecord *actor;
    if (formation_column >= 3 || formation_row < 0) {
        return ((void *)0);
    }
    if (formation_row >= 9) {
        return ((void *)0);
    }
    for (actor_index = 0; actor_index < 20; actor_index++) {
        actor = battle_roster_lookup_actor_inline(actor_index);
        if (actor != ((void *)0) && !(actor->battle_flags & 1) && actor->formation_column == formation_column && actor->formation_row == formation_row) {
            return actor;
        }
    }
    return ((void *)0);
}
