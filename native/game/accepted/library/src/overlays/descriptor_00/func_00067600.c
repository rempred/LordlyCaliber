#include "game/battle_clash.h"
#include "game/ovl00_image.h"

extern u8 D_801936A7, D_8018F481;
extern u8 D_8019A328[];
extern u8 D_8019A2C0[][4];
extern u16 g_stage_site_records[][18];
s32 rand(void);

s32 func_00067600(u32 selector)
{
    u8 area = D_801936A7;
    u8 mode = g_battle_side1_source.squad_index;
    s32 result = -1;
    u16 flags;

    switch (area) {
    case 2:
        if (mode == 0x23) result = 1;
        break;
    case 3:
    case 0xC:
        if (mode == 0x1F) result = 2;
        break;
    case 0x27:
        if (mode == 0x1F) result = 0x37;
        break;
    case 0x2D:
    case 0x2E:
        if (mode == 0x1F) result = 0x33;
        break;
    case 0x2F:
    case 0x3C:
        if (mode == 0x1F) result = 0x39;
        break;
    case 1:
    case 8:
    case 0x34:
        if (mode == 0x1F) result = 1;
        break;
    }
    if (mode == 0x1E) {
        if (area < 0x3E) {
            result = D_8019A328[area];
        }
    }
    if (result != -1) return result;
    if (selector == 0x64) return 0x18;
    if (!(selector & 0x80)) {
        if ((selector != 0xF) & (selector != 0x13)) {
            u32 row = (selector - 1) % 26;
            return D_8019A2C0[row][rand() % 4];
        }
        return 0x1E;
    }
    flags = g_stage_site_records[selector & 0x7F][0];
    if (flags & 0x80) return 0x18;
    if (flags & 0x20) return 0x15;
    if (flags & 0x40) return 0x16;
    if (flags & 0x800) return 0x28;
    switch (D_8018F481) {
    case 0x27:
    case 0x2F:
    case 0x30:
    case 0x33:
    case 0x3C:
    case 0x3D:
        return 0x3B;
    }
    return rand() % 2 + 0x15;
}
