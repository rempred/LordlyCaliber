/*
 * Resolve a timed region slot to a camera target on the stage map.
 * Read X and Z from D_801ED6D0 and sample the terrain for Y.
 */
#include "game/ovl03_terrain_height.h"
#include "game/stage_map_events.h"
#include "common/types.h"

extern u8 D_8018F481;
extern u8 D_800E7AB9[];
extern const float D_801ED6D0[][2];

void func_00139DC0(u32 index, float *position)
{
    float *point = 0;
    u8 stage = D_8018F481;

    if (stage == 0x27) {
        point = (float *)D_801ED6D0[index];
    } else if (stage == 0x2F || stage == 0x30) {
        point = (float *)((u32)D_801ED6D0 + (index + 3) * 8);
    } else if (stage == 0x3C || stage == 0x3D) {
        point = (float *)((u32)D_801ED6D0 + (index + 3) * 8);
    } else if (stage == 0x33) {
        point = (float *)((u32)D_801ED6D0 + (index + 10) * 8);
    }
    position[0] = point[0];
    position[2] = point[1];
    position[1] = func_000F315C(D_800E7AB9[0], position[0], position[2]);
}
