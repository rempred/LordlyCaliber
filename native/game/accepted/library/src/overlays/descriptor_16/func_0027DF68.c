#include "game/member_sprite_count.h"
#include "game/ovl16_rectangle.h"

extern u8 *D_8022D118;
extern u8 *D_8022D114;
extern u8 *D_8022D110;
extern u8 *D_8022D10C;
extern struct { u8 bytes[0x48]; } D_80187C58[];
extern u8 D_80187C59[];
extern struct { u8 flags; u8 rest[5]; } D_8018ECE4[];
int func_00043e18(int primary, int secondary);

#define LOAD_ICON(bank, index, stride, load, tile, mask, size) { \
    OVL16_GFX(0xFD100000, (u32)(bank + 0x200)); \
    OVL16_GFX(0xE8000000, 0); \
    OVL16_GFX(0xF5000100, 0x07000000); \
    OVL16_GFX(0xE6000000, 0); \
    OVL16_GFX(0xF0000000, 0x073FC000); \
    OVL16_GFX(0xE7000000, 0); \
    OVL16_GFX(0xFD500000, (u32)(bank + ((u8)(index) * (stride) + 0x400))); \
    OVL16_GFX(0xF5500000, 0x07000000 | mask); \
    OVL16_GFX(0xE6000000, 0); \
    OVL16_GFX(0xF3000000, load); \
    OVL16_GFX(0xE7000000, 0); \
    OVL16_GFX(tile, mask); \
    OVL16_GFX(0xF2000000, size); \
    OVL16_GFX(0xE7000000, 0); \
}

void func_0027DF68(Ovl16ListEntry *entry, s32 x, s32 y, s16 mark)
{

    u8 primary, secondary;
    s32 firstClass, secondClass;
    u8 kind;
    s32 icon;
    u8 *bank;

    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xE200001C, 0x504240);
    OVL16_GFX(0xE3001001, 0);
    OVL16_GFX(0xFD180000, (u32)D_8022D118);
    OVL16_GFX(0xF5180000, 0x07054150);
    OVL16_GFX(0xE6000000, 0);
    OVL16_GFX(0xF3000000, 0x073FF080);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xF5181000, 0x54150);
    OVL16_GFX(0xF2000000, 0x7C07C);
    OVL16_GFX(0xE7000000, 0);
    OVL16_RECT(x + 2, y - 3, x + 22, y + 29, 0, 0, 3072, 2048);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xDE000000, (u32)D_8022CAB8);

    firstClass = entry->primary_class_id.word;
    primary = firstClass;
    secondClass = entry->secondary_class_id.word;
    secondary = secondClass;
    if (D_80187C59[(u8)primary * 72] == (u8)secondary) {
        secondary = primary;
    }
    kind = class_get_unit_size((u8)firstClass, (u8)secondClass);
    icon = func_00043e18((u8)primary, (u8)secondary);
    switch ((u8)kind) {
    case 0:
        /* The texture index wraps to one byte after adding the sprite count minus one. */
        icon = (func_00040FF4(0, entry->member_index) + 255) + icon;
        /* Fall through to the 16-pixel icon. */
    case 1:
        bank = (D_8018ECE4[(u8)secondary].flags & 0x80) ? D_8022D114 : D_8022D10C;
        LOAD_ICON(bank, icon, 0x180, 0x070BF400, 0xF5480400, 0x80200, 0x3C05C);
        OVL16_RECT(x + 6, y, x + 22, y + 24, 0, 0, 1024, 1024);
        OVL16_GFX(0xE7000000, 0);
        break;
    case 2:
        LOAD_ICON(D_8022D110, icon, 0x380, 0x071BF200, 0xF5480800, 0, 0x7C06C);
        OVL16_RECT(x, y, x + 32, y + 28, 0, 0, 1024, 1024);
        OVL16_GFX(0xE7000000, 0);
        break;
    }
}
