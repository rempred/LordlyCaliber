#include "game/ovl03_terrain_height.h"
#include "game/stage_map_site.h"
#include "common/types.h"
extern s32 D_801F1070;
extern u16 g_stage_site_records[][18];
extern u8 D_800E7AC5, D_8018F481, D_800E7AB9;
extern float *D_801F0D28;

void func_0012EA80(s32 site, float *out)
{
    s32 index;
    float *coordinates;
    float x, z;
    s32 stage;
    u8 *context;
    u32 displacement;
    if (site == -1) {
        for (index = 0; index < D_801F1070; ++index)
            if (g_stage_site_records[index][0] & 0x10)
                break;
    } else {
        index = site;
    }
    /* Keep the descriptor base acquisition after the optional site search. */
    do { context = &D_800E7AC5; } while (0);
    displacement = -((u32)*context << 2);
    context = (u8 *)((u32)context - displacement);
    coordinates = *(float **)((u32)context - 0x35) + 7;
    x = coordinates[index * 2];
    z = coordinates[index * 2 + 1];
    stage = D_8018F481;
    if ((stage & 0xFF) == 0x27 && site == 0)
        goto use_unit;
    if (((stage >= 0x2F && stage <= 0x30) || (stage >= 0x3C && stage <= 0x3D))
            ? site == 0 : ((stage & 0xFF) == 0x33 && site == 0)) {
    use_unit:
        x = D_801F0D28[2];
        z = D_801F0D28[4];
    }
    *out++ = x;
    *out++ = func_000F315C(D_800E7AB9, x, z);
    *out = z;
}
