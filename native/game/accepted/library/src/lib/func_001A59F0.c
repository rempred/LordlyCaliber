#include "game/scenario_loader_1a4c10.h"
#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"
#include "game/boot_command_stream.h"

extern void *D_80219678[2], *D_8021967C, *D_80219680, *D_80219614;
extern s32 D_801F3658, D_8021964C, D_80219684, D_80219630, D_80219664, D_80219660, D_80219644;
extern s32 D_8021966C, D_801F0B94, D_801ED5B0, D_801F0B98, D_801F3618;
extern u8 D_801969BA[][11], D_80219670[5], D_8021965D, D_8021965C, D_80219648, D_80219668, D_80219618,
    D_80210219;
void memset_00023780(void *buffer, s32 bytes);

void func_001A59F0(void)
{
    /* Preserve the four unused words in the retail stack frame. */
    s32 frame_space[4];
    s32 slot;
    D_8021964C = func_0012E968(g_map_unit_ptrs[D_801F3658]);
    memset_00023780(D_80219670, 5);
    slot = 0;
    while (1) {
        D_80219670[slot] = D_801969BA[D_8021964C][slot];
        if (++slot < 5)
            continue;
        D_8021965D = 0;
        break;
    }
    D_80219684 = -1;
    D_80219630 = -1;
    D_80219664 = -1;
    D_80219660 = -1;
    D_80219644 = -1;
    D_80219678[0] = 0;
    D_8021967C = 0;
    D_80219680 = 0;
    D_8021966C = 0;
    D_8021965C = 1;
    D_80219648 = 0;
    D_80219668 = 0;
    D_80219618 = 0;
    D_801F3618 = D_801969BA[D_8021964C][0];
    D_801ED5B0 = -1;
    D_801F0B94 = 178;
    D_801F0B98 = 122;
    D_80219614 = boot_command_stream_dispatch(0x0218E9B4, 4, -3, 2);
    D_80210219 = 0x22;
}
