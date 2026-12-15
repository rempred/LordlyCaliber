/*
 * Push nearby units away from slot 30 during the stage 0x36 sequence.
 * Step their displacement and start camera action 0x31 at timer expiry.
 */
#include "common/types.h"
#include "game/stage_map_camera_pointer.h"
#include "game/map_unit.h"
#include "game/stage_map_camera.h"

typedef struct RuntimeUnit RuntimeUnit;
extern float D_801F0D98, D_801F0D9C, D_801F0DA0, D_801F0DA4;
extern s32 D_801F0CA8, D_801F0E00;
extern const double D_80216F60;
void func_00127154(s32 first, s32 second, s32 mode);
float func_0002d3e0(float z, float x);
void map_unit_step_displacement(RuntimeUnit *unit);

void func_001A4270(void)
{
    float radius = ((D_801F0DA0 - D_801F0D98) + (D_801F0DA4 - D_801F0D9C)) / 2.0f;
    MapUnit *unit;
    int index;
    radius = radius * 75.0f / 256.0f;
    for (index = 0; index < 30; index++) {
        MapUnit *target;
        unit = g_map_unit_ptrs[index];
        target = g_map_unit_ptrs[30];
        if ((unit->flags & 0x1011) == 0x11) {
            float dx = unit->pos[0] - target->pos[0];
            float dz = unit->pos[2] - target->pos[2];
            if (dx * dx + dz * dz < radius * radius) {
                func_00127154(30, index, 0);
                unit->floats_ac[0] = func_0002d3e0(target->pos[2] - unit->pos[2],
                    unit->pos[0] - target->pos[0]) / D_80216F60;
                if (unit->floats_ac[0] < 0.0f)
                    unit->floats_ac[0] += 1.0f;
                else if (unit->floats_ac[0] >= 1.0f)
                    unit->floats_ac[0] -= 1.0f;
            }
        } else if (unit->flags & MAP_UNIT_FLAG_NO_DORMANT) {
            map_unit_step_displacement((RuntimeUnit *)unit);
        }
    }
    if (--D_801F0CA8 == 0) {
        unit = g_map_unit_ptrs[D_801F0E00];
        stage_map_begin_camera_action(unit->pos[0], unit->pos[1],
                      unit->pos[2], D_8018F58C, 0x31);
    }
}
