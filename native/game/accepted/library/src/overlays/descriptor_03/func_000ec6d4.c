#include "game/ovl03_map_callbacks.h"
#include "common/types.h"
#include "game/boot_command_stream.h"

extern void func_00019e10(void);
extern void func_001BADD0(void);
extern void boot_resource_probe_dispatch_prepare(s32 id);
extern u8 D_801936E0;
extern u16 D_800E810E;
extern s32 D_801AB84C;
extern u8 D_8018F481;
extern u16 D_800C4C26;

static inline u16 select_command(void)
{
    if (!D_800E810E) {
        return 0xFFFE;
    } else {
        switch (D_801AB84C) {
        case -1:
            boot_resource_probe_dispatch_prepare(14);
            boot_resource_probe_dispatch_prepare(15);
            return 0xFFFD;
        case 1: return 1;
        case 2: return 6;
        case 3: return 2;
        case 4: return 0x8002;
        case 5: return 0x15;
        case -3:
            if ((u32)(D_8018F481 - 0x41) >= 2) return 0xFFFD;
            return 0xFFFE;
        default:
            return 0xFFFE;
        }
    }
}

void func_000ec6d4(int slot)
{
    func_00019e10();
    if (D_801936E0) {
        func_001BADD0();
    }
    D_800C4C26 = select_command();
    boot_command_stream_resource_node_dispatch(-17);
}
