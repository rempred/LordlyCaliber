#ifndef GAME_ARMY_ORG_MENU_LIST_H
#define GAME_ARMY_ORG_MENU_LIST_H

#include "common/types.h"

typedef struct MenuList {
    u8 values[6];
    u8 flags[6];
    u8 last;
} MenuList;

extern MenuList D_801939E9[], D_80193A51[];

#endif
