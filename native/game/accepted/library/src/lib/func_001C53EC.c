#include "game/ovl18_table_script.h"
#include "game/unit_cleanup.h"

extern float D_8022CFF0[];
extern s16 D_801F1060[];
extern volatile u8 D_801F105E;
extern u8 D_80196AEC;
#include "game/character_record.h"

s32 func_001C53EC(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[*(u16 *)(script->cursor.fetched + 2)];

    if (table_script_unit_active(unit)) {
        func_0010746C(unit);
        unit->words_7c[2] = -1;
        unit->words_7c[1] = -1;
        unit->flags &= ~0x2000;
        unit->dest_pos[0] = unit->pos[0];
        unit->dest_pos[1] = unit->pos[1];
        unit->dest_pos[2] = unit->pos[2];
        unit->home_tile = unit->map_cell;
        {
            float angle = D_8022CFF0[script->cursor.fetched[1]];
            unit->flags |= 2;
            unit->field_20 = 0;
            unit->target_angle = angle;
        }
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C54D0(TableScript *script)
{
    u8 *command = script->cursor.fetched;

    D_801F1060[command[1]] = ((100 - *(u16 *)(command + 2)) * 168) / 100;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C5538(TableScript *script)
{
    u8 *command = script->cursor.fetched;
    u8 member = command[1];
    CharacterRecord *record = &g_player_character_records[member].record;
    s32 percent = *(u16 *)(command + 2);

    record->hp = (record->max_hp * percent) / 100;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C559C(TableScript *script)
{
    D_801F105E = *(u16 *)(script->cursor.fetched + 2);
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C55C0(TableScript *script)
{
    script->operand.halves[0] = (D_80196AEC >> 5) & 1;
    script->cursor.fetched += 4;
    return 0;
}
