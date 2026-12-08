#include "common/types.h"
#include "game/map_unit.h"

extern u8 bb2c_icache_start[], bb2c_icache_end[];
extern u8 bb2c_dcache_start[], bb2c_dcache_end[];
extern u8 bb2c_dma_destination[], bb2c_bss_start[], bb2c_bss_end[];
extern u8 D_001977E0[], D_0019C760[];
extern u8 D_801969BA[][11];
extern s32 D_801F3658, D_801F0DE0;
extern u8 D_801F365D;

void func_800900C0(void *, s32);
void func_80090010(void *, s32);
void func_8009DA50(u32 rom_address, u8 *destination, u32 bytes);
void func_80093380(void *, s32);
s32 func_801DA228(void *);
void func_802195E0(s32);

void func_0010BB2C(void)
{
    MapUnit *record;
    s32 value, selected;

    func_800900C0(bb2c_icache_start, bb2c_icache_end - bb2c_icache_start);
    func_80090010(bb2c_dcache_start, bb2c_dcache_end - bb2c_dcache_start);
    func_8009DA50((u32)D_001977E0, bb2c_dma_destination,
        (u32)D_0019C760 - (u32)D_001977E0);
    if (bb2c_bss_start != bb2c_bss_end) {
        func_80093380(bb2c_bss_start, bb2c_bss_end - bb2c_bss_start);
    }
    selected = D_801F3658;
    D_801F0DE0 = 0x24;
    record = *(MapUnit **)((u8 *)g_map_unit_ptrs + selected * sizeof(*g_map_unit_ptrs));
    if (!(*(u32 *)record & 0x40)) {
        value = record->location;
    } else {
        value = g_map_unit_ptrs[D_801969BA[func_801DA228(record)][0]]->location;
    }
    func_802195E0(value);
    D_801F365D |= 1;
}
