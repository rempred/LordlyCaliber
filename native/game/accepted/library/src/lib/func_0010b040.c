#include "common/types.h"
#include "game/map_unit.h"

typedef struct {
    s8 field_0;
    s8 field_1;
    u8 field_2;
    u8 field_3;
    s8 field_4;
    s8 field_5;
} __attribute__((packed)) ScenarioB040Request;

extern u8 b040_icache_start[], b040_icache_end[];
extern u8 b040_dcache_start[], b040_dcache_end[];
extern u8 b040_dma_destination[], b040_bss_start[], b040_bss_end[];
extern u8 D_00165FC0[], D_00171EA0[];
extern s32 D_801F3658, D_801F0DE0;
extern u8 D_801F365D, D_80210219;

void func_800900C0(void *, s32);
void func_80090010(void *, s32);
void func_8009DA50(u32 rom_address, u8 *destination, u32 bytes);
void func_80093380(void *, s32);
void func_8021A270(ScenarioB040Request);

void func_0010B040(void)
{
    ScenarioB040Request request;
    MapUnit *record;

    func_800900C0(b040_icache_start, b040_icache_end - b040_icache_start);
    func_80090010(b040_dcache_start, b040_dcache_end - b040_dcache_start);
    func_8009DA50((u32)D_00165FC0, b040_dma_destination,
        (u32)D_00171EA0 - (u32)D_00165FC0);
    if (b040_bss_start != b040_bss_end) {
        func_80093380(b040_bss_start, b040_bss_end - b040_bss_start);
    }
    record = g_map_unit_ptrs[D_801F3658];
    D_801F0DE0 = 0x2B;
    /* Keep separate nibble writes: the pinned compiler folds the byte store
     * but retains two unused homes, reproducing the retail frame. */
    D_80210219 = (D_80210219 & 0xF0) | 2;
    D_80210219 = (D_80210219 & 0x0F) | 0x20;
    D_801F365D |= 1;
    /* Retail writes only bytes 2..5 of this six-byte argument. */
    if (record->flags & 0x2000) {
        request.field_2 = record->byte_98;
    } else {
        request.field_2 = record->bytes_90[1];
    }
    request.field_3 = record->bytes_90[2];
    request.field_4 = record->location != -1;
    if (record->flags & 0x2002) {
        request.field_5 = 1;
    } else {
        request.field_5 = 0;
    }
    func_8021A270(request);
}
