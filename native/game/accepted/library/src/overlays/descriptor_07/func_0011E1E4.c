#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"
#include "game/unit_cleanup.h"
#include "game/stage_map_selection.h"
typedef struct { u32 words[0x2580 / 4]; } UnitBank;
typedef struct { u32 words[0x2e0 / 4]; } MapState;
typedef struct { u32 words[0x58 / 4]; } CameraState;
typedef struct { void *allocation; u8 pad04[0x20]; } MapRecord;

extern u8 D_801969B9[][11];
extern void *D_801F0BB0[];
extern s32 D_801F1070, D_801951A8, D_80186FF0;
extern MapRecord D_801951C8[];
extern UnitBank D_801910F0, g_map_unit_pool;
extern MapState D_801936E8, D_801F0D90;
extern CameraState D_80193B60, *D_8018F58C;
extern void func_00019e10(void), func_001495D4(void);
struct RuntimeUnit;
extern void func_00118D0C(struct RuntimeUnit *);
extern void *resource_free(void *);
extern void memset_00023780(void *, s32);
extern void func_0005c090(s32, s32);

void func_0011E1E4(void)
{
    s32 i;
    func_00019e10();
    for (i = 0; i < g_map_unit_active_count; i++) {
        MapUnit *unit = g_map_unit_ptrs[i];
        if (!(unit->flags & 0x10)) {
            unit->flags &= ~1;
            func_001072B8(unit);
        } else if ((unit->flags & 0x39) == 0x19) {
            func_00118D0C((void *)unit);
            unit->flags &= ~1;
            unit->flags |= 0x20;
            func_00129918(unit);
            unit->flags &= ~0x200000;
            if (unit->flags & 0x80)
                D_801969B9[func_0012E968(unit)][0] &= ~4;
        } else {
            func_001072B8(unit);
        }
        if (unit->runtime_a0[2]) {
            resource_free((void *)unit->runtime_a0[2]);
            unit->runtime_a0[2] = 0;
        }
        if (unit->flags & 0x04000000)
            unit->flags &= ~0x04000000;
    }
    if (D_801F0BB0[0]) {
        resource_free(D_801F0BB0[0]);
        D_801F0BB0[0] = 0;
    }
    for (i = 0; i < D_801F1070; i++) {
        if (D_801951C8[i].allocation) {
            resource_free(D_801951C8[i].allocation);
            D_801951C8[i].allocation = 0;
        }
    }
    func_001495D4();
    memset_00023780(&D_801910F0, sizeof(D_801910F0));
    memset_00023780(&D_801936E8, sizeof(D_801936E8));
    memset_00023780(&D_801951A8, sizeof(D_801951A8));
    memset_00023780(&D_80193B60, sizeof(D_80193B60));
    D_801910F0 = g_map_unit_pool;
    D_801936E8 = D_801F0D90;
    D_801951A8 = g_map_unit_active_count;
    D_80193B60 = *D_8018F58C;
    memset_00023780(&g_map_unit_pool, sizeof(g_map_unit_pool));
    memset_00023780(&D_801F0D90, sizeof(D_801F0D90));
    memset_00023780(&g_map_unit_active_count, sizeof(g_map_unit_active_count));
    memset_00023780(D_8018F58C, sizeof(*D_8018F58C));
    D_80186FF0 = 1;
    func_0005c090(0x24, 0);
}
