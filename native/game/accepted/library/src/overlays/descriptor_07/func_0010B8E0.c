#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

extern void func_800900C0(void *, s32);
extern void func_80090010(void *, s32);
extern void func_8009DA50(u32, u8 *, u32);
extern void func_80093380(void *, s32);
extern u8 s102_a_icache_start[], s102_a_icache_end[], s102_a_dcache_start[], s102_a_dcache_end[], s102_a_dma_destination[], s102_a_bss_start[], s102_a_bss_end[];
extern u8 D_00171EA0[], D_00177ED0[];
extern u8 D_801F365D, D_80210219, D_801969BA[];
extern s32 D_801F3658;
extern s32 D_801F0DE0;
extern void func_0013109C(s32);

void func_0010B8E0(void)
{
    MapUnit *unit;
    s32 site, selected;

    func_800900C0(s102_a_icache_start, s102_a_icache_end - s102_a_icache_start);
    func_80090010(s102_a_dcache_start, s102_a_dcache_end - s102_a_dcache_start);
    func_8009DA50((u32)D_00171EA0, s102_a_dma_destination, (u32)D_00177ED0 - (u32)D_00171EA0);
    if (s102_a_bss_start != s102_a_bss_end)
        func_80093380(s102_a_bss_start, s102_a_bss_end - s102_a_bss_start);
    /* KMC barrier: preserves mode store scheduling ahead of unit lookup. */
    do {
        selected = D_801F3658;
        D_801F0DE0 = 0x26;
    } while (0);
    unit = g_map_unit_ptrs[selected];
    if (!(unit->flags & 0x40))
        site = unit->location;
    else
        site = g_map_unit_ptrs[D_801969BA[func_0012E968(unit) * 11]]->location;
    func_0013109C((u16)site);
    D_80210219 = (D_80210219 & 0xF0) | 2;
    D_80210219 = (D_80210219 & 0x0F) | 0x20;
    D_801F365D |= 1;
}
