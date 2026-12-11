#include "game/scenario_188b60.h"
#include "game/unit_record_lookup.h"
#include "game/boot_command_stream.h"
#include "game/ovl14_names.h"
#include "game/character_display_records.h"

extern s32 D_801F3658;
extern u8 D_801969BA[][11];
extern s32 D_8021B5B4;
extern u8 D_8021B5C8[], D_8021B598[];
extern s16 D_8021B5EC, D_8021B5E8, D_8021B5E6;
extern s32 D_8021B5A4, D_8021B5A8, D_8021B5B0, D_8021B5AC;
extern void *D_8021B588, *D_8021B58C, *D_8021B590, *D_8021B594;
extern s32 D_8021B5A0;
extern u8 D_8021B59D, D_8021B59E, D_8021B5B8, D_8021B5B9, D_8021B5C0;
extern s32 D_801F0B94, D_801ED5B0, D_801F0B98, D_801F3618;
extern void *D_8021B5BC;
extern u8 D_80210219;

void func_0018C2E0(s32 *list)
{
    u8 frame_padding[16];
    u8 leader;
    s32 index = 0;

    while (*list >= 0) {
        D_8021B5C8[index] = *list;
        list++;
        index++;
    }
    while (index < 30) {
        D_8021B5C8[index] = 255;
        index++;
    }
    D_8021B5EC = -1;
    D_8021B5E8 = 0;
    D_8021B5E6 = 0;
    D_8021B5B4 = func_0012E968(*(MapUnit **)((u32)g_map_unit_ptrs + D_801F3658 * 4));
    memset_00023780(D_8021B598, 5);
    for (index = 0; index < 5; index++) {
        D_8021B598[index] = D_801969BA[D_8021B5B4][index];
    }
    /* KMC barrier: prevents D_8021B5B4 load and call args hoisting ahead of store. */
    do {
        D_8021B59E = 0;
    } while (0);
    D_8021B5A4 = -1;
    D_8021B5A8 = -1;
    D_8021B5B0 = -1;
    D_8021B5AC = -1;
    D_8021B588 = 0;
    D_8021B58C = 0;
    D_8021B590 = 0;
    D_8021B594 = 0;
    D_8021B5A0 = 0;
    D_8021B59D = 1;
    D_8021B5B8 = 0;
    D_8021B5B9 = 0;
    D_8021B5C0 = 0;
    leader = D_801969BA[D_8021B5B4][0];
    D_801ED5B0 = -1;
    D_801F0B94 = 178;
    D_801F0B98 = 122;
    D_801F3618 = leader;
    D_8021B5BC = boot_command_stream_dispatch(0x0218E9B4, 4, -3, 2);
    D_80210219 = 0x22;
}
