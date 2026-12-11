#include "game/army_org.h"

extern s16 D_801EF7C0[][2];

s32 func_000b246c(void);
void army_org_play_sound_effect(s32 effect);
u8 func_000c1578(u16 squad, u16 slot);
u8 army_org_validate_member_move(void);
void func_000b4650(s32 x, s32 y, s32 enabled);

#define ACTIVE_SLOT (*(u16 *)(g_army_org_workspace + 0x19A))
#define ACTIVE_SQUAD (*(u16 *)(g_army_org_workspace + 0x18C))

void func_000c850c(s32 squad)
{
    u16 previous = ACTIVE_SLOT;
    s32 direction = func_000b246c();
    s32 x, y;
    u16 slot;

    if (direction >= 0) {
        switch (direction) {
        case 0:
            if (ACTIVE_SLOT >= 9) {
                squad = ACTIVE_SQUAD = ACTIVE_SLOT < 11 ? 30 : 31;
                ACTIVE_SLOT = (ACTIVE_SLOT & 1) ? 8 : 6;
            } else if (ACTIVE_SLOT >= 3) {
                ACTIVE_SLOT -= 3;
            }
            break;
        case 1:
            if (ACTIVE_SLOT < 6) {
                ACTIVE_SLOT += 3;
            } else if (ACTIVE_SLOT < 9) {
                if (squad == 30) {
                    s32 next = 10;
                    if (ACTIVE_SLOT >= 7) {
                        next = 9;
                    }
                    ACTIVE_SLOT = next;
                } else {
                    s32 next = 12;
                    if (ACTIVE_SLOT >= 7) {
                        next = 11;
                    }
                    ACTIVE_SLOT = next;
                }
            }
            break;
        case 2:
            if (ACTIVE_SLOT >= 9) {
                if (ACTIVE_SLOT >= 10) {
                    ACTIVE_SLOT--;
                }
            } else if ((u16)(ACTIVE_SLOT % 3) != direction) {
                ACTIVE_SLOT++;
            } else if (squad == 31) {
                ACTIVE_SLOT -= 2;
                ACTIVE_SQUAD = squad = 30;
            }
            break;
        case 3:
            if (ACTIVE_SLOT >= 9) {
                if (ACTIVE_SLOT < 12) {
                    ACTIVE_SLOT++;
                }
            } else if ((u16)(ACTIVE_SLOT % 3) != 0) {
                ACTIVE_SLOT--;
            } else if (squad == 30) {
                ACTIVE_SLOT += 2;
                ACTIVE_SQUAD = squad = 31;
            }
            break;
        }
        if (ACTIVE_SLOT != previous) {
            army_org_play_sound_effect(2);
        }
    }

    slot = ACTIVE_SLOT;
    if (slot < 9) {
        s16 *offset = D_801EF7C0[slot];
        if (squad == 30) {
            x = offset[0] + 116;
            y = offset[1] + 92;
        } else {
            x = offset[0] + 188;
            y = offset[1] + 72;
        }
    } else {
        x = 116 + (slot - 9) * 36;
        y = 167 - (slot - 9) * 10;
    }
    {
        u8 allowed;
        if (g_army_org_workspace[0x9A] == 0 && func_000c1578(ACTIVE_SQUAD, ACTIVE_SLOT) == ARMY_ORG_EMPTY_SLOT) {
            allowed = 1;
        } else if (g_army_org_workspace[0x9A] != 1) {
            allowed = 0;
        } else {
            allowed = army_org_validate_member_move() != 0;
        }
        g_army_org_workspace[0x10B8] = allowed;
    }
    func_000b4650(x, y, 1);
}
