/*
 * Dispatch the stage map selection ring draw through func_00113C8C.
 * Check the waypoint camera action in mode 2 and call the separate
 * clash transition draw routine in mode 0x13.
 */
#include "game/combat_draw_commands.h"
#include "game/stage_map_ring.h"
typedef signed int s32;
typedef unsigned int u32;
extern s32 D_801F0DE0;
extern s32 D_801F3658;
s32 stage_map_get_waypoint_camera_action(void);
void stage_map_draw_clash_transition(void);
void func_00104D74(void *camera) {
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
        stage_map_draw_clash_transition();
    }
}
