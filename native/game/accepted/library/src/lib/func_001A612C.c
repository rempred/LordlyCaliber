#include "game/scenario_loader_1a4c10.h"
#include "common/types.h"

extern u8 D_801969BA[][11], D_80219670[5], D_8021965D;
extern s32 D_8021964C, D_80219664;

void func_001A612C(void)
{
    s32 first = D_80219664;
    s32 second = D_8021965D;
    u8 *row = D_801969BA[D_8021964C];
    u8 saved = row[first];
    row[first] = row[second];
    D_801969BA[D_8021964C][second] = saved;
    D_80219670[first] = D_801969BA[D_8021964C][first];
    D_80219670[second] = D_801969BA[D_8021964C][second];
}
