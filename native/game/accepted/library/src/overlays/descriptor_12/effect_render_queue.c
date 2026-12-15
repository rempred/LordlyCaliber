/*
 * Collect active E03RenderRecord entries for the requested draw pass.
 * Sort them by their floating-point key before calling each draw routine.
 */
#include "game/combat_draw_commands.h"
#include "game/dispatch_view.h"
#include "game/effect_runtime_e03_internal.h"
#include "game/resource_dispatcher_types.h"

u16 D_80220DA0;
E03RenderRecord *D_80220DA8;
E03RenderRecord **D_80220DAC;

extern void func_000225d0(void *matrix, float left, float right, float bottom,
                          float top, float near, float far, float scale);
extern void guMtxIdent(void *matrix);
extern void func_001F8A54(void);

void func_00262CC0(void)
{
    s32 index;

    D_80220DA4 = 256;
    D_80220DA8 = resource_alloc(256 * sizeof(*D_80220DA8));
    for (index = 0; index < D_80220DA4; index++) {
        D_80220DA8[index].callback_04 = 0;
        D_80220DA8[index].field_0C = 0;
    }
    D_80220DAC = resource_alloc(D_80220DA4 * sizeof(*D_80220DAC));
    D_80220DA0 = 0;
    for (index = 0; index < D_80220DA4 - 1; index++) {
        D_80220DA8[index].next_free_00 = index + 1;
    }
    D_80220DA8[index].next_free_00 = 0xFFFF;
}

void func_00262DA4(void)
{
    resource_free(D_80220DA8);
    resource_free(D_80220DAC);
}

void func_00262DD4(u16 value)
{
    E03RenderRecord *temporary;
    s32 used;
    s32 index;
    s32 scan;
    s32 right;

    /* This initialization order retains the KMC save/init scheduling. */
    index = 0;
    used = 0;
    for (; index < D_80220DA4; index++) {
        if (D_80220DA8[index].callback_04 != 0 &&
            D_80220DA8[index].field_0C == 1 &&
            D_80220DA8[index].field_10 == value) {
            D_80220DAC[used] = &D_80220DA8[index];
            used++;
        }
    }
    if (used > 0) {
        for (index = 0, right = used - 1; index < right; index++, right--) {
            for (scan = index; scan <= right; scan++) {
                if (D_80220DAC[scan]->field_08 <
                    D_80220DAC[index]->field_08) {
                    temporary = D_80220DAC[index];
                    D_80220DAC[index] = D_80220DAC[scan];
                    D_80220DAC[scan] = temporary;
                }
                if (D_80220DAC[scan]->field_08 >
                    D_80220DAC[right]->field_08) {
                    temporary = D_80220DAC[right];
                    D_80220DAC[right] = D_80220DAC[scan];
                    D_80220DAC[scan] = temporary;
                }
            }
        }
        for (index = 0; index < used; index++) {
            D_80220DAC[index]->callback_04(D_80220DAC[index]);
        }
    }
}

void func_00262F50(u16 value)
{

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f,
                 -500.0f, 2000.0f, 1.0f);
    guMtxIdent(D_801969B0 + 1);

    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
    func_00262DD4(value);
}

void func_00263050(void)
{
    func_001F8A54();
    func_00262DD4(0);
}

void *func_00263074(void)
{
    E03RenderRecord *record;

    if (D_80220DA0 != 0xFFFF) {
        record = &D_80220DA8[D_80220DA0];
        D_80220DA0 = record->next_free_00;
    } else {
        for (;;) {
        }
    }
    record->field_10 = 2;
    record->field_0C = 0;
    record->field_08 = 0;
    return record;
}

void func_002630CC(void *recordView)
{
    E03RenderRecord *record = recordView;
    if (record != 0) {
        record->callback_04 = 0;
        record->next_free_00 = D_80220DA0;
        D_80220DA0 = record - D_80220DA8;
    }
}

void *func_00263120(void *callback, s32 value)
{
    E03RenderRecord *record;

    if (D_80220DA0 != 0xFFFF) {
        record = &D_80220DA8[D_80220DA0];
        D_80220DA0 = record->next_free_00;
    } else {
        for (;;) {
        }
    }
    record->field_0C = 0;
    record->field_10 = 2;
    record->field_08 = 0;
    if (record != 0) {
        record->callback_04 = (E03RenderCallback)callback;
        record->field_0C = 1;
        record->field_10 = value;
    }
    return record;
}
