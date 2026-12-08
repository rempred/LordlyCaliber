#include "game/scenario_loader_1a4c10.h"
#include "game/scenario_item_views.h"
#include "game/dialog134.h"
#include "game/map_unit.h"

extern s32 D_801ED5B0, D_801F3658, D_80219658, D_801F3618;
extern u8 D_80219621[9], D_80219620, D_80219649, D_80210219;
extern Panel *D_80219650;
void func_001A8318(void);
s32 func_00147F1C(s32 id);
void func_0015DF10(u32 value);
void func_00052284(Panel *panel);
s32 func_001A8C70(u8 primary, u8 secondary);
u8 class_get_leadership(s32 primary, s32 secondary);

void func_001A7D74(void)
{
    /* Preserve the four unused words in the retail stack frame. */
    s32 frame_space[4];
    u8 member, primary, secondary;
    MapUnit *unit;
    func_001A8318();
    if (func_00147F1C((s32)g_map_unit_ptrs[D_801F3658])) {
        D_80219658 = 0;
        return;
    }
    if (D_80219658 == 0)
        return;
    if (D_80219649) {
        if (func_00134830(D_80219620, 0, 0, 0, 1, 120) != 2) {
            D_80219649 = 0;
            D_80219658 = 0;
        }
    } else if (D_80219658 > 0) {
        member = D_80219621[D_801ED5B0];
        if (member != 0) {
            if (D_801971F2[D_801F3658].positions[0] == D_801ED5B0) {
                D_80219658 = 0;
                func_0015DF10(9);
                return;
            }
            if (member >= 100) {
                primary = secondary = 1;
            } else {
                primary = g_player_character_records[member].primary_class_id;
                secondary = g_player_character_records[member].secondary_class_id;
            }
            unit = g_map_unit_ptrs[D_801F3658];
            if (D_801F3658 == 0 && D_801971F2[0].positions[0] != D_801ED5B0) {
                D_80219620 = 0x4A;
                D_80219649 = 1;
                func_0015DF10(9);
            } else if (unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR) {
                if ((u8)func_001A8C70(primary, secondary) && g_player_character_records[member].hp &&
                    !(g_player_character_records[member].status_flags & 4)) {
                    func_001A80EC();
                    func_0015DF10(0);
                    D_80219658 = 0;
                    return;
                }
                D_80219620 =
                    member >= 100 || (g_player_character_records[member].hp && !(g_player_character_records[member].status_flags & 4)) ? 0x49
                                                                                                       : 0x77;
                D_80219649 = 1;
                func_0015DF10(9);
            } else {
                if (class_get_leadership(primary, secondary) && g_player_character_records[member].hp &&
                    !(g_player_character_records[member].status_flags & 4)) {
                    func_001A80EC();
                    func_0015DF10(0);
                    D_80219658 = 0;
                    return;
                }
                D_80219620 =
                    member >= 100 || (g_player_character_records[member].hp && !(g_player_character_records[member].status_flags & 4)) ? 0x48
                                                                                                       : 0x77;
                D_80219649 = 1;
                func_0015DF10(9);
            }
        } else {
            D_80219658 = 0;
            func_0015DF10(9);
        }
    } else {
        if (D_80219650)
            func_00052284(D_80219650);
        D_80210219 = 0x11;
        D_80219658 = -100;
        D_801F3618 = -1;
        func_0015DF10(1);
    }
}
