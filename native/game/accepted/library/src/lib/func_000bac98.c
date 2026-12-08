#include "game/army_org.h"
#include "game/army_records.h"

u8 func_000bac98(u8 id) {
    s32 i;
    for (i = 0; i < ARMY_ORG_WORKSPACE->legion_count; i++) {
        if (g_army_legion_order[i] == id) {
            return i;
        }
    }
    return 0xFF;
}
