#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/cutscene_scene.h"
#include "game/ovl14_names.h"

extern s8 D_8022AC00[];

s8 *cutscene_actor_format_name(int slot)
{
    u8 *actor = (u8 *)g_cutscene_scene_manager->actors[slot];
    BattleRosterRecord *record;
    int index;

    if (actor == 0) {
        return 0;
    }
    if (actor[0x147] >= 20) {
        return 0;
    }
    record = &g_battle_scene_context->roster[actor[0x147]];
    if (record->primary_class_id.word == 0) {
        return 0;
    }
    memset_00023780(D_8022AC00, 0x40);
    strcpy_0002c950(D_8022AC00, g_player_character_records[record->member_index]);
    for (index = 0; D_8022A921[index][0] != 0xFF; index++) {
        if (D_8022A921[index][0] == record->primary_class_id.word) {
            strcat_0002ca20(D_8022AC00, D_8022A8C8[index]);
        }
    }
    return D_8022AC00;
}
