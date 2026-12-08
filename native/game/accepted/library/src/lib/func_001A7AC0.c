#include "game/scenario_loader_1a4c10.h"
#include "game/scenario_item_views.h"

extern u8 D_80219621[9], D_8021962B, D_8021962C, D_80219649, D_8021962A, D_80210219;
extern s32 D_801F3658, D_80219654, D_80219658, D_801ED5B0;
extern void *D_80219650, *D_80214E80;
void memset_00023780(void *buffer, s32 bytes);
void *resource_load_decompressed(u32 key);

void func_001A7AC0(void)
{
    s32 slot;
    D_8021962B = 0;
    D_8021962C = 0;
    memset_00023780(D_80219621, 9);
    for (slot = 0; slot < 5; slot++) {
        s32 member = D_801971F2[D_801F3658].members[slot];
        if (member) {
            D_80219621[D_801971F2[D_801F3658].positions[slot]] = member;
            if (slot == 0) {
                if (!g_player_character_records[member].hp)
                    D_8021962B = 1;
                else if (g_player_character_records[member].status_flags & 4)
                    D_8021962C = 1;
            }
        }
    }
    D_80219650 = 0;
    D_80219654 = 0;
    D_80219658 = 0;
    D_80219649 = 0;
    D_8021962A = 0;
    D_801ED5B0 = D_801971F2[D_801F3658].positions[0];
    D_80214E80 = resource_load_decompressed(0x01DC2D10);
    D_80210219 = (D_80210219 & 15) | 0x20;
}
