#include "game/army_records.h"
#include "game/map_unit.h"
s32 stage_squad_get_movement_type(u8 *sq);
int D_8016B088(unsigned char, unsigned char, unsigned char, unsigned char, unsigned char);
s32 stage_squad_get_movement_type(u8 *sq);
void D_801B2D2C(u32 *o);
s32 func_0012E968(void *u);
s32 map_unit_find_legion_slot(void *unit);
s32 func_0012E8EC(void *u);
void func_0012A574(u32 *u) {
    u8 cls[5];
    s32 lg;
    s32 pos;
    s32 i;
    LegionRecord *l;
    if (!(*u & 0x40)) {
        return;
    }
    lg = func_0012E968(u);
    pos = map_unit_find_legion_slot(u);
    l = &g_legion_records[lg];
    if (*u & 0x80) {
        l->flags &= ~5;
        g_squad_records[((u8 *)u)[4]].flags &= ~2;
        for (i = 0; i < 5; i++) {
            if (((u8 *)l + i)[2] != 0xFF) {
                MapUnit *m = g_map_unit_ptrs[((u8 *)l + i)[2]];
                D_801B2D2C((u32 *)m);
                m->flags &= ~0x80;
                m->flags &= ~0x40;
                m->flags &= ~0x4000;
                m->flags &= ~0x8000;
                m->flags &= ~0x10000;
            }
        }
    } else {
        u8 t;
        switch (pos) {
            case 1:
                t = l->squads[3];
                l->squads[3] = 0xFF;
                l->squads[1] = t;
                break;
            case 2:
                t = l->squads[4];
                l->squads[4] = 0xFF;
                l->squads[2] = t;
                break;
            case 3:
                l->squads[3] = 0xFF;
                break;
            case 4:
                l->squads[4] = 0xFF;
                break;
        }
        D_801B2D2C(u);
        *u &= ~0x40;
        *u &= ~0x4000;
        *u &= ~0x8000;
        *u &= ~0x10000;
        for (i = 0; i < 5; i++) {
            if (((u8 *)l + i)[2] == 0xFF) {
                cls[i] = 0;
            } else {
                cls[i] = stage_squad_get_movement_type((u8 *)&g_squad_records[((u8 *)l + i)[2]]);
            }
        }
        l->move_type = (unsigned char)D_8016B088((unsigned char)(cls[0]),(unsigned char)(cls[1]),(unsigned char)(cls[2]),(unsigned char)(cls[3]),(unsigned char)(cls[4]));
    }
    l->field_0A = 11 - func_0012E8EC(g_map_unit_ptrs[l->squads[0]]);
}
