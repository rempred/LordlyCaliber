#include "common/types.h"
#include "game/map_unit.h"

extern u8 b6a4_icache_start[], b6a4_icache_end[];
extern u8 b6a4_dcache_start[], b6a4_dcache_end[];
extern u8 b6a4_dma_destination[], b6a4_bss_start[], b6a4_bss_end[];
extern u8 D_00188B60[], D_0018F100[];
extern u8 D_801969BA[][11];
extern s32 D_801F3658, D_801F0DE0;
extern u8 D_801F365D;

void func_800900C0(void *, s32);
void func_80090010(void *, s32);
void func_8009DA50(u32 rom_address, u8 *destination, u32 bytes);
void func_80093380(void *, s32);
s32 func_801DA228(void *);
void *func_80070F30(u32);
void *func_800712C4(void *);
void func_80218700(s32 *);

void func_0010B6A4(void)
{
    MapUnit *record;
    MapUnit *other;
    s32 value, count, i, selected;
    u32 flags;
    s32 *list;

    func_800900C0(b6a4_icache_start, b6a4_icache_end - b6a4_icache_start);
    func_80090010(b6a4_dcache_start, b6a4_dcache_end - b6a4_dcache_start);
    func_8009DA50((u32)D_00188B60, b6a4_dma_destination,
        (u32)D_0018F100 - (u32)D_00188B60);
    if (b6a4_bss_start != b6a4_bss_end) {
        func_80093380(b6a4_bss_start, b6a4_bss_end - b6a4_bss_start);
    }
    selected = D_801F3658;
    D_801F0DE0 = 0x27;
    record = *(MapUnit **)((u8 *)g_map_unit_ptrs + selected * sizeof(*g_map_unit_ptrs));
    if (!(*(u32 *)record & 0x40)) {
        value = record->location;
    } else {
        value = g_map_unit_ptrs[D_801969BA[func_801DA228(record)][0]]->location;
    }
    for (i = 0, count = 0; i < 30; i++) {
        other = g_map_unit_ptrs[i];
        if (record->squad_index != i) {
            flags = *(u32 *)other;
            if (flags & 1) {
                if ((flags & 0x50) == 0x10) {
                    if (!(flags & 2)) {
                        count += other->location == value;
                    }
                }
            }
        }
    }
    list = func_80070F30((count + 1) * sizeof(*list));
    for (i = 0, count = 0; i < 30; i++) {
        other = g_map_unit_ptrs[i];
        if (record->squad_index != i) {
            flags = *(u32 *)other;
            if (flags & 1) {
                if ((flags & 0x50) == 0x10) {
                    if (!(flags & 2)) {
                        if (other->location == value) {
                            list[count++] = other->squad_index;
                        }
                    }
                }
            }
        }
    }
    list[count] = -1;
    func_80218700(list);
    func_800712C4(list);
    D_801F365D |= 1;
}
