#include "game/ovl18_table_script.h"
#include "game/character_record.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_dialog_calls.h"
#include "game/runtime_unit_source.h"

extern void *D_8018F58C, *volatile D_8018F500;
extern s32 D_801F0DF8, D_801F0DE0;
extern u8 D_801971F2[][25];
extern u16 D_8022A830, D_8022A822;

s32 func_001C3864(TableScript *script)
{
    s32 waiting = 1;
    MapUnit *unit;
    u16 first, second;
    u8 class_id;
    switch (script->state) {
    case 0: {
        MapUnit *unit = g_map_unit_ptrs[script->cursor.fetched[1]];
        func_0010D484(unit->pos[0], unit->pos[1], unit->pos[2], D_8018F58C, 48);
        D_801F0DF8 = 0;
        script->state++;
        break;
    }
    case 1:
        if (D_801F0DE0 == 44)
            script->state++;
        break;
    case 4:
        unit = g_map_unit_ptrs[script->cursor.fetched[1]];
        class_id = g_player_character_records[D_801971F2[unit->squad_index][0]].record.primary_class_id;
        if (!class_id) {
            for (;;) {
            }
        }
        D_8018F500 = func_0012E7E8(unit);
        func_000ec838(99, *(u16 *)(script->cursor.fetched + 4), 160, 120, 160, 50, class_id,
                      script->cursor.fetched[2], script->cursor.fetched[3]);
        first = D_8022A830;
        second = D_8022A822;
        D_8022A830 &= 0x30EF;
        D_8022A822 &= 0x30EF;
        script->operand.halves[0] = first;
        script->operand.halves[1] = second;
        script->state++;
        break;
    case 5:
        if (func_000ec9ec(99) & 1) {
            D_8022A830 = script->operand.halves[0];
            D_8022A822 = script->operand.halves[1];
            script->state++;
        }
        break;
    case 2:
    case 3:
    case 6:
        script->state++;
        break;
    case 7:
        waiting = 0;
        script->state = 0;
        script->cursor.fetched += 8;
        break;
    }
    return waiting;
}
