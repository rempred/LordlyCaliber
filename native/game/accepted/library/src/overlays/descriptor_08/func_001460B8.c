#include "game/ovl08_class_selection.h"
#include "game/character_record.h"

extern u8 D_80187C59[][0x48];
extern s32 func_00145210(s32 index, s32 mode);

s32 func_001460B8(DisplayUnit *unit, s32 mode)
{
    u8 group = unit->field_04[0];
    u8 member = D_801971F2[group].members[0];
    u8 primary, fallback, alternate;
    s32 selected;
    if (unit->flags & 8) {
        if (group >= 30)
            goto other;
        primary = g_player_character_records[member].record.primary_class_id;
        fallback = g_player_character_records[member].record.secondary_class_id;
    } else {
    other:
        primary = g_scenario_character_records[member].primary_class_id;
        fallback = g_scenario_character_records[member].secondary_class_id;
    }
    alternate = D_80187C59[primary][0];
    if (alternate == 0) {
        selected = primary;
        if (selected != fallback)
            selected = fallback;
    } else {
        selected = primary;
        if (alternate != fallback)
            selected = fallback;
    }
    if (selected >= 0xAA)
        selected = fallback;
    if (func_00145210(selected, mode) == -1)
        selected = fallback;
    return selected;
}
