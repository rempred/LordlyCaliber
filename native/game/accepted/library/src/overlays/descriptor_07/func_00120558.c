#include "game/map_unit.h"

typedef float f32;
extern s32 D_801F0DE0;
extern u8 D_801F365D;
void D_801B2B78(void *unit);
extern struct {
    f32 x0;
    f32 z0;
    f32 x1;
    f32 z1;
} D_801F0D98;
extern struct {
    u8 pad[0x33];
    u8 b33;
} g_scenario_resource_containers;
extern u8 D_8018F481_check1;
extern s32 D_801EACC8;
typedef struct {
    u16 v;
    u8 pad[0x3E];
} Slot11B;
extern Slot11B D_801F3706[];
void func_00120558(void) {
    s32 moved = 0;
    s32 i;
    u8 *map = (u8 *)((s32 *)&g_scenario_resource_containers)[g_scenario_resource_containers.b33];
    for (i = 0; i < 50; i++) {
        MapUnit *o = g_map_unit_ptrs[i];
        u32 f;
        s32 c;
        D_801B2B78(o);
        if ((o->flags & 0x11) != 0x11) {
            continue;
        }
        if (o->unit_kind == 1) {
            continue;
        }
        if (map[o->map_cell] != 0x17) {
            continue;
        }
        if (D_8018F481_check1 == 0xD) {
            o->pos[2] -= 0.15625f;
        } else {
            o->pos[0] -= 0.15625f;
        }
        moved = 1;
        c = ((s32)((o->pos[2] - D_801F0D98.z0) * 64.0f /
                                     (D_801F0D98.z1 - D_801F0D98.z0))
                               << 6) +
                              (s32)((o->pos[0] - D_801F0D98.x0) * 64.0f /
                                    (D_801F0D98.x1 - D_801F0D98.x0));
        f = o->flags;
        o->flags = f & ~MAP_UNIT_FLAG_HAS_DEST;
        o->map_cell = c;
        if (!(f & 2)) {
            o->dest_pos[0] = o->pos[0];
            o->dest_pos[1] = o->pos[1];
            o->dest_pos[2] = o->pos[2];
            o->home_tile = o->map_cell;
        }
    }
    if (--D_801EACC8 == 0) {
        D_801EACC8++;
        if (!moved) {
            D_801EACC8 = 60;
            D_801F0DE0 = 0;
            D_801F365D &= 0xFE;
            for (i = 0; i < 8; i++) {
                D_801F3706[i].v = 0xFFFF;
            }
            D_801F0DE0 = 0x31;
            D_801F365D |= 1;
        }
    }
}
