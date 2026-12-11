#include "game/ovl18_table_script.h"
#include "game/unit_cleanup.h"

struct RuntimeUnit;
extern void func_00118D0C(struct RuntimeUnit *);
extern void map_unit_defeat_and_cleanup(struct RuntimeUnit *);
#include "game/ovl18_map_lookup.h"
extern u8 D_801976E8, D_80213780, D_80213783;
extern s32 D_801F0DE0, D_8022D000[];

s32 func_001C3A5C(TableScript *script)
{
    s32 waiting = 1;
    MapUnit *unit;

    switch (script->state) {
    case 0: {
        MapUnit *unit;
        script->operand.words[0] = D_801976E8;
        unit = g_map_unit_ptrs[script->operand.words[0]];
        unit->flags |= 0x40000000;
        if ((unit->flags & 0x11) != 0x11) {
            script->operand.halves[0] = 0;
            script->state = 10;
            break;
        }
        script->state++;
    }
        /* fall through */
    case 1:
        if (!D_801F0DE0) {
            unit = g_map_unit_ptrs[script->operand.words[0]];
            if ((unit->flags & 0x11) != 0x11) {
                script->operand.halves[0] = 0;
                script->state = 10;
                break;
            }
            func_0010746C(unit);
            func_00118D0C((struct RuntimeUnit *)unit);
            map_unit_defeat_and_cleanup((struct RuntimeUnit *)unit);
            unit->eset_node_id = 0;
            unit->word_78 &= ~0x10;
            unit->flags &= ~0x20;
            script->state++;
        }
        break;
    case 2:
        unit = g_map_unit_ptrs[script->operand.words[0]];
        if (!func_00147D44((s32)unit) && !(unit->flags & 0x1000)) {
            unit->flags &= ~0x10;
            unit->flags &= ~1;
            script->operand.halves[0] = 1;
            script->state = 10;
        }
        break;
    case 10:
        waiting = 0;
        script->state = 0;
        script->cursor.value += 4;
        break;
    }
    return waiting;
}

static inline s16 state_selected(void)
{
    u32 index;
    if (D_80213783 || !D_80213780) {
        return 1;
    }
    for (index = 0; index < 4; index++) {
        if (D_801F0DE0 == D_8022D000[index]) {
            return 1;
        }
    }
    return 0;
}

static s32 func_001C3C10(TableScript *script)
{
    s32 waiting = 1;
    s32 advance = 0;

    switch (script->cursor.fetched[1]) {
    case 0:
        if (state_selected())
            advance = 1;
        break;
    case 1:
        if (!state_selected())
            advance = 1;
        break;
    }
    if (advance) {
        waiting = 0;
        script->cursor.fetched += 4;
    }
    return waiting;
}
