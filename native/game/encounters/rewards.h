#ifndef LC_REWARDS_H
#define LC_REWARDS_H
#include "common/types.h"

typedef struct {
    u16 item[3], weight[3];
    u32 reserved;
} RewardRow;
#endif
