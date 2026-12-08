#include "game/scenario_loader_1a4c10.h"
#include "game/scenario_item_views.h"
#include "game/map_unit.h"

extern u8 D_80219621[9];
extern s32 D_801F3658, D_801ED5B0;
void memset_00023780(void *buffer, s32 bytes);
void func_00147E94(s32 id);

void func_001A80EC(void)
{
    s32 slot;
    u8 saved;
    g_player_character_records[D_801971F2[D_801F3658].members[0]].status_flags &= ~2;
    g_player_character_records[D_80219621[D_801ED5B0]].status_flags |= 2;
    for (slot = 1; slot < 5; slot++) {
        if (D_801971F2[D_801F3658].members[slot] == D_80219621[D_801ED5B0]) {
            saved = D_801971F2[D_801F3658].members[0];
            D_801971F2[D_801F3658].members[0] = D_801971F2[D_801F3658].members[slot];
            D_801971F2[D_801F3658].members[slot] = saved;
            saved = D_801971F2[D_801F3658].positions[0];
            D_801971F2[D_801F3658].positions[0] = D_801971F2[D_801F3658].positions[slot];
            D_801971F2[D_801F3658].positions[slot] = saved;
            break;
        }
    }
    memset_00023780(D_80219621, 9);
    for (slot = 0; slot < 5; slot++) {
        u8 member = D_801971F2[D_801F3658].members[slot];
        if (member)
            D_80219621[D_801971F2[D_801F3658].positions[slot]] = member;
    }
    func_00147E94((s32)g_map_unit_ptrs[D_801F3658]);
}
