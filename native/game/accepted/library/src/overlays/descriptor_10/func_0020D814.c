#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_roster_types.h"
#include "game/battle_record_flag.h"
#include "game/battle_scene.h"

static inline int battle_actor_is_side_zero_inline(void *record) {
    if (record == ((void *)0)) {
        return 0;
    }

    return ((((const BattleRosterRecord *)record)->battle_flags >> 8) ^ 1) & 1;
}
s32 func_0020D814(void *record) {
    if (battle_actor_is_side_zero_inline(record)) {
        return *(s32 *)((u8 *)g_battle_scene_context + 0x1C0);
    }
    return g_squad_records[(&g_battle_side0_source)[1].squad_index].field_17;
}
