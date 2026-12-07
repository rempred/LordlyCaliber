#include "game/formation_panel.h"
#include "common/bcopy.h"

void *resource_alloc(u32 bytes);
void *func_001F0A9C(s32 id);

#define SELECT_PALETTE(slot, id) { \
    if (!D_801CFA70->icon_palettes[slot]) { \
        D_801CFA70->icon_palettes[slot] = resource_alloc(0x400); \
        memcpy(func_001F0A9C(id), (void *)D_801CFA70->icon_palettes[slot], 0x400); \
    } \
    palette = D_801CFA70->icon_palettes[slot]; \
}

void *func_002094F8(int size, int variant, int style)
{
    const u8 *palette;
    switch (size) {
    case 0:
        if (variant) SELECT_PALETTE(3, 0x1DBB2AC)
        else SELECT_PALETTE(0, 0x1DBEF10)
        break;
    case 1:
        if (variant) SELECT_PALETTE(4, 0x1DC3320)
        else SELECT_PALETTE(1, 0x1DC5E6C)
        break;
    default:
        if (variant) SELECT_PALETTE(5, 0x1DB47A0)
        else SELECT_PALETTE(2, 0x1DB7F5C)
        break;
    }
    if (!style)
        palette += 0x200;
    return (void *)palette;
}
