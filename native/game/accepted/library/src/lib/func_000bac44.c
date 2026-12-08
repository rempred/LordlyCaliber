#include "game/army_org.h"
#include "game/army_records.h"

u8 func_000bac44(u8 id) {
    s32 i;
    for (i = 0; i < ARMY_ORG_WORKSPACE->squad_count; i++) {
        if (g_army_squad_order[i] == id) {
            return i;
        }
    }
    return 0xFF;
}
