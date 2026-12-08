#include "game/scenario_19c760.h"
#include "common/types.h"
#include "game/map_unit.h"

extern u8 b598_icache_start[], b598_icache_end[];
extern u8 b598_dcache_start[], b598_dcache_end[];
extern u8 b598_dma_destination[], b598_bss_start[], b598_bss_end[];
extern u8 D_0019C760[], D_001A2C20[];
extern u8 D_801969BA[][11];
extern s32 D_801F3658, D_801F0DE0;

void func_800900C0(void *, s32);
void func_80090010(void *, s32);
void func_8009DA50(u32 rom_address, u8 *destination, u32 bytes);
void func_80093380(void *, s32);
s32 func_801DA228(void *);

void func_0010B598(void)
{
    MapUnit *record;
    s32 value;

    func_800900C0(b598_icache_start, b598_icache_end - b598_icache_start);
    func_80090010(b598_dcache_start, b598_dcache_end - b598_dcache_start);
    func_8009DA50((u32)D_0019C760, b598_dma_destination,
        (u32)D_001A2C20 - (u32)D_0019C760);
    if (b598_bss_start != b598_bss_end) {
        func_80093380(b598_bss_start, b598_bss_end - b598_bss_start);
    }
    record = g_map_unit_ptrs[D_801F3658];
    D_801F0DE0 = 0x28;
    if (!(*(u32 *)record & 0x40)) {
        value = record->location;
    } else {
        value = g_map_unit_ptrs[D_801969BA[func_801DA228(record)][0]]->location;
    }
    func_8021B1B0(value);
}
