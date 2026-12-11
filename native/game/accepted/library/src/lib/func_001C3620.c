#include "game/ovl18_table_script.h"
#include "game/stage_map_site.h"

extern s32 D_801F0DE0;
extern float D_801F3A38;
extern const double D_802304D0;
extern u8 D_80197AE7[];

static inline s32 unit_at_site(MapUnit *unit, s16 site)
{
    float position[3];
    float dx, dz;
    double radius;
    s32 reached;

    if (site == -1 || D_801F0DE0 || (unit->flags & 2))
        return 0;
    func_0012EA80(site, position);
    radius = D_801F3A38 * D_802304D0;
    dx = unit->pos[0] - position[0];
    dz = unit->pos[2] - position[2];
    reached = 0;
    if (dx * dx + dz * dz < radius * radius) {
        unit->location = site;
        reached = 1;
    }
    return reached;
}

s32 func_001C3620(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[script->operand.words[0]];
    s32 waiting = 1;

    if (!table_script_unit_active(unit) ||
        unit_at_site(unit, *(s16 *)(script->cursor.fetched + 2))) {
        script->cursor.fetched += 4;
        waiting = 0;
    }
    return waiting;
}

static s32 func_001C3754(TableScript *script)
{
    u8 *command = script->cursor.fetched;
    s8 *list = *(s8 **)(command + 4);
    switch (command[1]) {
    case 0: {
        if (*list != -1) {
            u32 index = 0;
            do {
                s32 bit = list[index];
                D_80197AE7[bit / 8] |= 1u << (bit % 8);
                index++;
            } while (list[index] != -1);
        }
        break;
    }
    case 1: {
        if (*list != -1) {
            u32 index = 0;
            do {
                s32 bit = list[index];
                D_80197AE7[bit / 8] &= ~(1u << (bit % 8));
                index++;
            } while (list[index] != -1);
        }
        break;
    }
    }
    script->cursor.fetched += 8;
    return 0;
}
