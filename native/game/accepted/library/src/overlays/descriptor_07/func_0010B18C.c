#include "common/types.h"
#include "game/unit_record_lookup.h"

typedef struct {
    u32 flags;
    u8 pad04[0x1C];
    u8 field20;
    u8 pad21[0x53];
    s32 site;
} MapUnit;

extern void func_800900C0(void *, s32);
extern void func_80090010(void *, s32);
extern void func_8009DA50(u32, u8 *, u32);
extern void func_80093380(void *, s32);
extern u8 b040_icache_start[], b040_icache_end[], b040_dcache_start[], b040_dcache_end[], b040_dma_destination[], b040_bss_start[], b040_bss_end[];
extern u8 D_00165FC0[], D_00171EA0[];
extern u8 D_801F365D, D_80210219, D_801969BA[];
extern s32 D_801F3658, D_801F0DE0;
extern MapUnit *D_801F0CB0[];
extern s32 D_801F1074, D_801F0DE8, D_801F0BAC;
extern u8 D_801F3680, D_801F3674;
extern s16 D_801F36D0;
extern s32 func_0012E950(s32);
extern void func_0015DF10(u32);

void func_0010B18C(void)
{
    MapUnit *unit = D_801F0CB0[D_801F3658];
    if (unit->flags & 0x40) {
        s32 member;
        D_801F1074 = D_801F3658;
        member = func_0012E950(D_801969BA[func_0012E968(unit) * 11]);
        unit = D_801F0CB0[member];
        D_801F3658 = member;
    }
    if (!unit->field20) {
        if (unit->flags & 0x40)
            D_801F3658 = D_801F1074;
        D_801F0DE0 = 9;
        D_801F3680 = 15;
        D_801F36D0 = 108;
        D_801F3674 = 1;
        func_0015DF10(9);
        return;
    }
    func_800900C0(b040_icache_start, b040_icache_end - b040_icache_start);
    func_80090010(b040_dcache_start, b040_dcache_end - b040_dcache_start);
    func_8009DA50((u32)D_00165FC0, b040_dma_destination, (u32)D_00171EA0 - (u32)D_00165FC0);
    if (b040_bss_start != b040_bss_end)
        func_80093380(b040_bss_start, b040_bss_end - b040_bss_start);
    D_801F0DE0 = 0x2A;
    D_801F0DE8 = 0;
    D_801F0BAC = 0;
    D_80210219 = (D_80210219 & 0xF0) | 2;
    D_80210219 = (D_80210219 & 0x0F) | 0x20;
    D_801F365D &= ~1;
}
