#include "common/types.h"
#include "game/stage_map_selection.h"
#include "game/runtime_unit_source.h"

typedef struct {
    u32 flags;
    u8 padding[4];
    float point[3];
} MapUnitPoint;

extern MapUnitPoint *D_801F0CB0[];
extern s32 D_801F0DF8, D_801F0DE0, D_801F0DE8, D_801F0DF0, D_801F0DEC;
extern s32 D_801F3658, D_801F3A30, *D_801F0BB0;
extern s32 D_801F0BA8[];

extern u8 D_80213780, D_80213781, D_80213782, D_801F365D;
extern u8 D_801F0FE1, D_801F0FE0, D_801F0FDF;
extern void *D_8018F58C;
extern void func_0013109C(s32);
extern void os_inval_icache(void *, s32), os_inval_dcache(void *, s32);
extern void func_0002de50(u32, u8 *, u32), memset_00023780(void *, s32);
extern u8 overlay_a_icache_text_start[], overlay_a_icache_data_start[];
extern u8 overlay_a_dcache_data_start[], overlay_a_dcache_bss_start[];
extern u8 overlay_a_dma_rom_start[], overlay_a_dma_rom_end[], overlay_a_dma_text_start[];
extern u8 overlay_a_bss_start[], overlay_a_bss_end[];
extern u8 overlay_188b60_icache_text_start[], overlay_188b60_icache_data_start[];
extern u8 overlay_188b60_dcache_data_start[], overlay_188b60_dcache_bss_start[];
extern u8 overlay_188b60_dma_rom_start[], overlay_188b60_dma_rom_end[], overlay_188b60_dma_text_start[];
extern u8 overlay_188b60_bss_start[], overlay_188b60_bss_end[];

void func_0011B83C(void)
{
    float point[3];
    MapUnitPoint *unit;

    if (D_801F0DF8 >= 2) {
        if (D_80213780) {
            switch (D_80213781) {
            case 0xff:
                D_801F3658 = -1;
                D_801F0DE0 = 0;
                D_801F0DE8 = 0;
                D_801F365D &= ~1;
                break;
            case 1:
                D_801F3658 = -1;
                func_0012EA80(D_801F0BA8[0], point);
                func_0010D484(point[0], point[1], point[2], D_8018F58C, 2);
                D_801F3A30 = D_801F0BA8[0] + 100;
                break;
            case 0:
                D_801F3658 = D_80213782;
                unit = D_801F0CB0[D_801F3658];
                func_0010D484(unit->point[0], unit->point[1], unit->point[2], D_8018F58C, 2);
                D_801F3A30 = D_801F3658;
                break;
            case 2:
                break;
            }
        }
    } else if (D_801F0BA8[0] != -1) {
        os_inval_icache(overlay_a_icache_text_start, overlay_a_icache_data_start - overlay_a_icache_text_start);
        os_inval_dcache(overlay_a_dcache_data_start, overlay_a_dcache_bss_start - overlay_a_dcache_data_start);
        func_0002de50((u32)overlay_a_dma_rom_start, overlay_a_dma_text_start,
            (u32)overlay_a_dma_rom_end - (u32)overlay_a_dma_rom_start);
        if (overlay_a_bss_start != overlay_a_bss_end)
            memset_00023780(overlay_a_bss_start, overlay_a_bss_end - overlay_a_bss_start);
        func_0013109C((u16)D_801F0BA8[0]);
        D_801F0DF0 = 0;
        D_801F0DE0 = 10;
        D_801F365D |= 1;
    } else {
        D_801F3658 = *D_801F0BB0;
        if (D_801F3658 >= 30) {
            os_inval_icache(overlay_188b60_icache_text_start, overlay_188b60_icache_data_start - overlay_188b60_icache_text_start);
            os_inval_dcache(overlay_188b60_dcache_data_start, overlay_188b60_dcache_bss_start - overlay_188b60_dcache_data_start);
            func_0002de50((u32)overlay_188b60_dma_rom_start, overlay_188b60_dma_text_start,
                (u32)overlay_188b60_dma_rom_end - (u32)overlay_188b60_dma_rom_start);
            if (overlay_188b60_bss_start != overlay_188b60_bss_end)
                memset_00023780(overlay_188b60_bss_start, overlay_188b60_bss_end - overlay_188b60_bss_start);
            D_801F0DE0 = 20;
            D_801F365D |= 1;
        }
        {
            s32 index = D_801F3658;
            D_801F0DE0 = 4;
            /* Keep the state store ahead of the indexed lookup in KMC. */
            do {} while (0);
            D_801F0FE1 = func_0012F530(D_801F0CB0[index]);
        }
        D_801F0FE0 = 0;
        D_801F0FDF = 0;
        D_801F0DEC = 0;
        D_801F0DF0 = 0;
        D_801F365D |= 1;
    }
}
