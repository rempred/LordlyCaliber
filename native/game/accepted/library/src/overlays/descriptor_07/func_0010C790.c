#include "common/types.h"
#include "game/unit_record_lookup.h"
#include "game/stage_map_selection.h"

typedef struct {
    u32 flags;
    u8 source_index, pad05[3];
    float point[3];
    u8 pad14[12], field20, pad21[0x4f];
    s32 field70;
} MapUnit;
typedef struct { u8 pad00[8]; float x, y; } ScreenPoint;
extern MapUnit *D_801F0CB0[];
extern ScreenPoint *D_801AB850;
extern s32 D_801F3658, D_801F1074, D_801F0DE0;
extern s8 D_801F1039[];
extern u8 D_801969BA[][11], D_801969C1[][11];
extern u8 D_801F3680, D_801F3674, D_801F0FE0, D_80210219, D_801F365D;
extern s16 D_801F36D0;
extern float D_801F39A4;
extern void *D_8018F58C;
extern int func_0012E950(int);
extern void func_0015DF10(u32);
extern void func_000f6b10(void *, float *, float *, float *);
struct RuntimeUnit;
extern void func_00109A48(struct RuntimeUnit *);
extern u8 b040_icache_start[], b040_icache_end[], b040_dcache_start[], b040_dcache_end[];
extern u8 b040_dma_destination[], b040_bss_start[], b040_bss_end[], D_00165FC0[], D_00171EA0[];
extern void os_inval_icache(void *, s32), os_inval_dcache(void *, s32);
extern void func_0002de50(u32, u8 *, u32), memset_00023780(void *, s32);

void func_0010C790(void)
{
    float projected[6];
    MapUnit *unit = D_801F0CB0[D_801F3658];
    s32 i;

    unit->flags &= ~0x400000;
    if (unit->flags & 0x40) {
        if (D_801969C1[func_0012E968(unit)][0] == 7) {
            D_801F1074 = D_801F3658;
            D_801F3658 = func_0012E950(D_801969BA[func_0012E968(unit)][0]);
            D_801F0DE0 = 9;
            D_801F3680 = 10;
            D_801F36D0 = 34;
            func_0015DF10(9);
            D_801F3674 = 1;
            return;
        }
        D_801F1074 = D_801F3658;
        D_801F3658 = func_0012E950(D_801969BA[func_0012E968(unit)][0]);
        unit = D_801F0CB0[D_801F3658];
        func_000f6b10(D_8018F58C, unit->point, &projected[0], &projected[1]);
        {
            ScreenPoint *screen = D_801AB850;
            float x = projected[0];
            float y = projected[1];
            screen->x = x;
            screen->y = y;
        }
    } else if (unit->field70 == 7) {
        D_801F0DE0 = 9;
        D_801F3680 = 10;
        D_801F36D0 = 24;
        func_0015DF10(9);
        D_801F3674 = 1;
        return;
    }
    for (i = 0; i < 8; ++i)
        if (D_801F1039[i] == unit->source_index) break;
    if (i != 8) {
        D_801F0DE0 = 9;
        D_801F36D0 = 45;
        D_801F3680 = 9;
        func_0015DF10(9);
        D_801F3674 = 1;
        D_801F0FE0 = 0;
        return;
    }
    D_80210219 = 34;
    os_inval_icache(b040_icache_start, b040_icache_end - b040_icache_start);
    os_inval_dcache(b040_dcache_start, b040_dcache_end - b040_dcache_start);
    func_0002de50((u32)D_00165FC0, b040_dma_destination, (u32)D_00171EA0 - (u32)D_00165FC0);
    if (b040_bss_start != b040_bss_end)
        memset_00023780(b040_bss_start, b040_bss_end - b040_bss_start);
    D_801F0DE0 = 1;
    D_801F365D &= ~1;
    func_00105C20(unit);
    func_00109A48((void *)D_801F0CB0[D_801F3658]);
    unit->field20 = 0;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    D_801F39A4 = 0.05f;
}
