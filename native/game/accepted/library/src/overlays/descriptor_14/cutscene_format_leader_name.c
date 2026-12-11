#include "game/battle_clash.h"
#include "game/ovl14_names.h"
extern u8 D_801971F2[][0x19];
extern s8 D_8022AC40[];

s8 *cutscene_format_leader_name(void)
{
    int memberIndex = D_801971F2[g_battle_side0_source.squad_index][0];
    u8 classId = g_player_character_records[memberIndex][0x11];
    int index;

    if (classId == 0) {
        return 0;
    }
    memset_00023780(D_8022AC40, 0x40);
    strcpy_0002c950(D_8022AC40, g_player_character_records[memberIndex]);
    for (index = 0; D_8022A921[index][0] != 0xFF; index++) {
        if (D_8022A921[index][0] == classId) {
            strcat_0002ca20(D_8022AC40, D_8022A8C8[index]);
            break;
        }
    }
    return D_8022AC40;
}
