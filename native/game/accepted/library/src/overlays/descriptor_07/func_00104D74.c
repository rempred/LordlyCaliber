#include "game/combat_draw_commands.h"
#include "game/stage_map_ring.h"
typedef signed int s32;
typedef unsigned int u32;
extern s32 D_801F0DE0;
extern s32 D_801F3658;
s32 stage_map_get_waypoint_camera_action(void);
void D_80217640(void);
void func_00104D74(void) {
    switch (D_801F0DE0) {
        case 2:
            if (stage_map_get_waypoint_camera_action() == 0) {
                break;
            }
        case 1:
        case 8:
        case 13:
            if (D_801F3658 != -1) {
                func_00113C8C();
            }
            break;
    }
    if (D_801F0DE0 == 0x13) {
        CombatDrawCommand *g = g_display_list_cursor++;
        g->first = 0xE7000000;
        g->second = 0;
        D_80217640();
    }
}
