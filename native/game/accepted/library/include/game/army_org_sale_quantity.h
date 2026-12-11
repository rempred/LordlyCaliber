#ifndef OB64_GAME_ARMY_ORG_SALE_QUANTITY_H
#define OB64_GAME_ARMY_ORG_SALE_QUANTITY_H

#include "common/types.h"

typedef struct {
    u16 min;
    u16 max;
    u16 pos;
    u16 speed;
} Spin5FC;

void func_000c905c(Spin5FC *quantity);

#endif
