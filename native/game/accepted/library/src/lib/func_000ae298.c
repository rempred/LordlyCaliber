#include "game/army_org.h"

typedef struct {
    u8 reserved_000[0xA6];
    u16 depth;
    u16 saved[20][3];
    u16 current[3];
} ArmyOrgCursorStack;

void func_000AE2A0(void)
{
    ArmyOrgCursorStack *cursor = (ArmyOrgCursorStack *)g_army_org_workspace;

    cursor->saved[cursor->depth][0] = cursor->current[0];
    cursor->saved[cursor->depth][1] = cursor->current[1];
    cursor->saved[cursor->depth][2] = cursor->current[2];
    cursor->depth++;
}
