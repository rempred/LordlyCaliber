#include "common/types.h"
#include "game/map_unit.h"

extern u8 ba0c_icache_start[], ba0c_icache_end[];
extern u8 ba0c_dcache_start[], ba0c_dcache_end[];
extern u8 ba0c_dma_destination[], ba0c_bss_start[], ba0c_bss_end[];
extern u8 D_0018F100[], D_00195410[];
extern u8 D_801969BA[][11];
extern s32 D_801F3658, D_801F0DE0;
extern u8 D_801F365D;

void func_800900C0(void *, s32);
void func_80090010(void *, s32);
void func_8009DA50(u32 rom_address, u8 *destination, u32 bytes);
void func_80093380(void *, s32);
s32 func_801DA228(void *);
void func_8021AF8C(s32);

void func_0010BA0C(void)
{
    MapUnit *record;
    s32 value, selected;

    func_800900C0(ba0c_icache_start, ba0c_icache_end - ba0c_icache_start);
    func_80090010(ba0c_dcache_start, ba0c_dcache_end - ba0c_dcache_start);
    func_8009DA50((u32)D_0018F100, ba0c_dma_destination,
        (u32)D_00195410 - (u32)D_0018F100);
    if (ba0c_bss_start != ba0c_bss_end) {
        func_80093380(ba0c_bss_start, ba0c_bss_end - ba0c_bss_start);
    }
    selected = D_801F3658;
    D_801F0DE0 = 0x25;
    record = *(MapUnit **)((u8 *)g_map_unit_ptrs + selected * sizeof(*g_map_unit_ptrs));
    if (!(*(u32 *)record & 0x40)) {
        value = record->location;
    } else {
        value = g_map_unit_ptrs[D_801969BA[func_801DA228(record)][0]]->location;
    }
    func_8021AF8C(value);
    D_801F365D |= 1;
}
