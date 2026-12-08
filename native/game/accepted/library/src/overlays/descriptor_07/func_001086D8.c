#include "game/map_unit.h"

typedef float f32;
extern u8 *D_8018F58C;
extern f32 D_801F0DC8;
extern f32 D_801F0DD0;
extern struct {
    u8 pad[0x29];
    u8 b29;
    u8 pad2A[6];
    u8 b30;
    u8 b31;
    u8 b32;
    u8 b33;
    u8 b34;
    u8 b35;
} g_scenario_resource_containers;
f32 func_0002CB80(f32 x, f32 y);
void D_801A9DB0(void *camera, f32 *point, f32 *sx, f32 *sy);
s32 func_001086D8(f32 *px, f32 *py, s32 k, s32 near) {
    MapUnit *u = g_map_unit_ptrs[k];
    f32 sx;
    f32 sy;
    f32 d;
    s32 r = -1;
    func_0002CB80(*(f32 *)(D_8018F58C + 0x14) - D_801F0DC8, *(f32 *)(D_8018F58C + 0x1C) - D_801F0DD0);
    func_0002CB80(*(f32 *)(D_8018F58C + 0x14) - u->pos[0], *(f32 *)(D_8018F58C + 0x1C) - u->pos[2]);
    D_801A9DB0(((void **)&g_scenario_resource_containers)[g_scenario_resource_containers.b30 - 10], u->pos, &sx, &sy);
    d = func_0002CB80(sx - *px, sy - *py);
    if (d <= 25.0f) {
        if (near != 0) {
            r = k;
        } else if (d <= 12.0f) {
            r = k;
        }
    }
    return r;
}
