/*
 * Draw the selected unit's waypoint segments and cursor preview.
 * Use the map mode to select HUD elements, formation panels, editors
 * and scenario effects.
 */
#include "game/scenario_loader_165fc0.h"
#include "game/stage_map_camera_pointer.h"
#include "game/scenario_1a9290.h"
#include "game/scenario_loader_1a4c10.h"
#include "game/scenario_loader_171ea0.h"
#include "game/stage_map_draw.h"
#include "game/stage_map_clock.h"
#include "common/types.h"
#include "game/map_unit.h"

typedef struct { float x, y, z; } MapPoint;
typedef struct {
    u8 prefix[8];
    MapPoint position;
    u8 pad14[12];
    u8 count;
    u8 pad21[3];
    s32 first;
    MapPoint points[3];
} MapUnitPathView;

extern s32 D_801F0DE0[1];
typedef struct { u8 prefix[8]; float x, y, height; } Ovl03CursorPosition;
extern void *D_801AB850;
#define D_801AB850 ((Ovl03CursorPosition *)D_801AB850)
extern MapPoint D_801F3664, D_801F0DC8;
extern s32 D_801F0DE8, D_801F3658, D_80214F64;
extern s32 D_801F3618, D_801F3660;
extern void *D_801EB2AC[6], *D_801EB290[7];
extern u8 D_800E7AB9, D_801F3600, D_801F365D, D_80214A68, D_80214F68, D_801EACC0;

int stage_map_get_waypoint_camera_action(void);
void func_00112650(int, float);
void func_00110160(float, float);
void func_00114CE4(void);
void func_001151E4(void);
void stage_map_draw_site_legion_editor(void);
void func_0017FF4C(void);
void stage_map_draw_squad_formations(int, int);
void func_0015D964(void);
void stage_map_update_and_draw_timed_indicator(void);
void scenario_update_and_draw_recruitment(void);
void stage_map_draw_bobbing_marker(int, int);

/* The cursor vector begins 24 bytes before the mode word. */
#define CURSOR_POINT ((MapPoint *)((u32)D_801F0DE0 - 0x18))

#define DRAW_SEGMENT(from, to, index) \
    func_0016A56C((from).x, (from).z, (from).y, (to).x, (to).z, (to).y, index)

void func_00104E34(void) {
    int status = 0;
    int first;
    float x, y, z;
    MapUnitPathView *unit;

    if (D_801F0DE0[0] == 19)
        return;
    if (D_80214F64)
        stage_map_draw_site_overview_strips();
    switch (D_801F0DE0[0]) {
    case 2:
        status = stage_map_get_waypoint_camera_action();
        if (!status)
            break;
        /* fall through */
    case 1: case 8: case 13: case 42:
        unit = (MapUnitPathView *)g_map_unit_ptrs[D_801F3658];
        if (unit->count == 0) {
            x = unit->position.x;
            z = unit->position.z;
            y = unit->position.y;
        } else {
            x = unit->points[unit->count - 1].x;
            z = unit->points[unit->count - 1].z;
            y = unit->points[unit->count - 1].y;
        }
        if (D_801F0DE0[0] != 42 && unit->count != 3 &&
            ((D_801F0DE8 != 3) & (D_801F0DE8 != -1)) && status != 25) {
            func_000f7604(D_800E7AB9, D_8018F58C, D_801AB850->x, D_801AB850->y, (float *)CURSOR_POINT);
            func_0016A56C(x, z, y, CURSOR_POINT->x, D_801F0DC8.z, D_801F0DC8.y, unit->count);
            func_00167DE0(unit->count);
        }
        if (D_801F0DE0[0] != 42) {
            switch (unit->count) {
            case 3:
                if (D_801F3600)
                    DRAW_SEGMENT(unit->points[1], D_801F3664, 2);
                else
                    DRAW_SEGMENT(unit->points[1], unit->points[2], 2);
                func_00167DE0(2);
                /* fall through */
            case 2:
                if (D_801F3600 && unit->count == 2)
                    DRAW_SEGMENT(unit->points[0], D_801F3664, 1);
                else
                    DRAW_SEGMENT(unit->points[0], unit->points[1], 1);
                func_00167DE0(1);
                /* fall through */
            case 1:
                if (D_801F3600 && unit->count == 1)
                    DRAW_SEGMENT(unit->position, D_801F3664, 0);
                else
                    DRAW_SEGMENT(unit->position, unit->points[0], 0);
                func_00167DE0(0);
            }
        } else {
            first = unit->first;
            switch (unit->count - first + 1) {
            case 3:
                DRAW_SEGMENT(unit->points[first], unit->points[first + 1], 2);
                func_00167DE0(2);
                /* fall through */
            case 2:
                DRAW_SEGMENT(unit->points[first - 1], unit->points[first], 1);
                func_00167DE0(1);
                /* fall through */
            case 1:
                DRAW_SEGMENT(unit->position, unit->points[first - 1], 0);
                func_00167DE0(0);
            }
        }
    }
    switch (D_801F0DE0[0]) {
    case 2:
        if (!stage_map_get_waypoint_camera_action())
            break;
        /* fall through */
    case 1: case 8: case 13: case 42:
        func_00112650(D_800E7AB9, D_801AB850->height);
    }
    func_00110160(D_801AB850->x, D_801AB850->y);
    func_00114CE4();
    switch (D_801F0DE0[0]) {
    case 2:
        if (!stage_map_get_waypoint_camera_action())
            break;
        /* fall through */
    case 1: case 8: case 13: case 42:
        func_0016ECA0();
    }
    if (D_801F365D & 2) func_001151E4();
    if (D_801F0DE0[0] == 25) scenario_draw_legion_slot_order();
    if (D_801F0DE0[0] == 39) stage_map_draw_site_legion_editor();
    if (D_80214A68) func_0017FF4C();
    stage_map_draw_squad_formations(D_801F3618, D_801F3660);
    if (D_801F0DE0[0] == 12) func_0015D964();
    stage_map_draw_clock_hud();
    stage_map_update_and_draw_timed_indicator();
    if (D_801EB2AC[0]) scenario_update_and_draw_map_pickup();
    if (D_801EB290[0]) scenario_update_and_draw_recruitment();
    if (D_80214F68) scenario_draw_item_effects();
    if (D_801EACC0 & 8) stage_map_draw_bobbing_marker(156, 62);
}
