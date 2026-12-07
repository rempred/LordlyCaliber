#include "game/ovl14_names.h"
#include "game/battle_roster_types.h"

typedef struct {
    u8 reserved_00[0x18];
    u8 *actors[0x38];
} SceneActors;

extern SceneActors *D_8022A974;
extern u8 *D_801CE8BC;
extern s8 D_8022AC00[];

s8 *func_00283B6C(int slot)
{
    u8 *actor = D_8022A974->actors[slot];
    BattleRosterRecord *record;
    int index;

    if (actor == 0) {
        return 0;
    }
    if (actor[0x147] >= 20) {
        return 0;
    }
    record = (BattleRosterRecord *)(D_801CE8BC + (0x1C4 + actor[0x147] * sizeof(*record)));
    if (record->primary_class_id.word == 0) {
        return 0;
    }
    memset_00023780(D_8022AC00, 0x40);
    strcpy_0002c950(D_8022AC00, D_80193BC0[record->member_index]);
    for (index = 0; D_8022A921[index][0] != 0xFF; index++) {
        if (D_8022A921[index][0] == record->primary_class_id.word) {
            strcat_0002ca20(D_8022AC00, D_8022A8C8[index]);
        }
    }
    return D_8022AC00;
}
