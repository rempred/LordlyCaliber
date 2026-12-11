#ifndef OB64_GAME_ARMY_ORG_LIST_CURSOR_H
#define OB64_GAME_ARMY_ORG_LIST_CURSOR_H

#include "common/types.h"

typedef struct ArmyOrgListCursor {
    s16 position;
    u16 first_visible;
    u16 visible_count;
    u16 last_index;
} ArmyOrgListCursor;

extern u16 D_800E8100;
extern u16 D_800E8700;
extern u16 D_800E79B0;
void army_org_play_sound_effect(s32 effect);

#endif
