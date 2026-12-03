#include "game/battle_roster_types.h"
#include "game/battle_record_flag.h"

typedef struct {
    unsigned char mode;
    unsigned char unk1[3];
    unsigned char flags;
} BattleMode;

extern BattleMode D_801976D9;
extern unsigned char D_801976E9;

int func_002349D0(BattleRosterRecord *actor)
{
    unsigned char mode = (D_801976D9.mode & 0x80) ? 15 : D_801976D9.mode;

    if (mode != 15 && mode != 19)
        return 0;
    if (battle_actor_is_side_zero(actor) && (D_801976D9.flags & 8))
        return 3;
    if (battle_actor_is_side_one(actor) && (D_801976E9 & 8))
        return 3;
    return 0;
}
