#include "game/scenario_loader_171ea0.h"
#include "game/scenario_panel_rect.h"
#include "game/cutscene_panels.h"
#include "game/icon_coordinate.h"
#include "game/texture_load_calls.h"

typedef struct {
    u8 prefix[0x1c];
    u16 flags;
    u8 byte1E, pad1F;
    u16 value, pad22;
} SiteRecord;
typedef struct {
    u8 prefix[0x5c];
    u16 site;
    u8 pad5e[0x12];
    u8 *strips70, *unused74, *strips78, *image7C;
} PanelImages;
extern SiteRecord D_801951B0[];
extern PanelImages *D_8021AA70;
extern s8 D_8021AFB3;
extern s32 D_801F0DE0;
extern u8 D_8018F480;
extern u8 D_80219010[], D_80219690[], D_80219890[], D_80219F10[], D_8021A590[], D_8021A730[];
void func_000523b4(s32 fade);
s32 func_801DD244(void);

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define LOAD_IMAGE(image, format, tile_flags, block, tile, wrap, size) { \
    EMIT(format, (u32)(image)); \
    EMIT((format) == 0xfd100000 ? 0xf5100000 : 0xf5500000, tile_flags); \
    EMIT(0xe6000000, 0); \
    EMIT(0xf3000000, block); \
    SYNC(); \
    EMIT(tile, wrap); \
    EMIT(0xf2000000, size); \
}
#define RECT(x0,y0,x1,y1,s) PANEL_RECT(x0,y0,x1,y1,s,0)

void func_001726A0(Panel *panel, s32 index)
{
    s16 *slot = (s16 *)((u32)index * 2 + (u32)panel);
    SiteRecord *site = D_801951B0;
    s32 field_index;
    s32 strip, x, y;
    u8 *image;
    if (!slot[12]) {
        return;
    }
    x = 114;
    y = 72;
    site += D_8021AA70->site;
    SYNC();
    func_000523b4(slot[12]);
    SYNC();
    EMIT(0xe200001c, 0x00504240);
    EMIT(0xfcff9bff, 0xff34fe7f);
    EMIT(0xe3001201, 0x2000);
    EMIT(0xe3001001, 0);
    EMIT(0xfb000000, ((u8 *)slot)[0x19]);
    image = D_8021AA70->strips70;
    for (strip = 0; strip < 19; ++strip) {
        LOAD_IMAGE(image + strip * 0x2e0, 0xfd100000, 0x07014070, 0x0716f05a, 0xf5102e00, 0x14070, 0x16c00c);
        func_00151F40(x, y + strip * 4, 114);
        SYNC();
    }
    image = D_8021AA70->strips78;
    for (strip = 0; strip < 2; ++strip) {
        LOAD_IMAGE(image + strip * 0xfc0, 0xfd100000, 0x07014070, 0x077df062, 0xf5102a00, 0x14070, 0x14c05c);
        func_00151F40(x, y + strip * 24, 115);
        SYNC();
    }
    LOAD_IMAGE(image + strip * 0xfc0, 0xfd100000, 0x07014070, 0x0763b062, 0xf5102a00, 0x14070, 0x14c048);
    func_00151F40(x, y + strip * 24, 116);
    SYNC();
    if (D_8021AFB3 >= 0) {
        LOAD_IMAGE(D_8021AA70->image7C, 0xfd100000, 0x07000000, 0x0718f19a, 0xf5100a00, 0, 0x4c04c);
        func_00151F40(x + 68, y, 117);
        SYNC();
    }
    if (D_801F0DE0 != 26 && !func_801DD244()) {
        if (site->flags & 0x300) {
            func_000E4FE4(0x0218e9b4, 1, 2, site->flags & 0x100 ? 20 : 21, 16);
            RECT(x + 5, y + 54, x + 21, y + 70, 0);
            SYNC();
            LOAD_IMAGE(D_80219010, 0xfd100000, 0x07000000, 0x0733f100, 0xf5101000, 0, 0x7c064);
            RECT(x, y + 50, x + 32, y + 76, 0);
            SYNC();
        }
        {
            u8 saved_mode;

            SYNC();
            saved_mode = D_8018F480;
            D_8018F480 = 2;
            EMIT(0xed000000, 0x4fc3bc);
            SYNC();
            EMIT(0xe3001001, 0x8000);
            EMIT(0xfd100000, (u32)D_80219690);
            EMIT(0xe8000000, 0);
            EMIT(0xf5000100, 0x07000000);
            EMIT(0xe6000000, 0);
            EMIT(0xf0000000, 0x073fc000);
            SYNC();
            LOAD_IMAGE(D_80219890, 0xfd500000, 0x07000070, 0x0733f09e, 0xf5481a00, 0x70, 0x19c03c);
            RECT(x - 20, y + 105, x + 84, y + 121, 0);
            SYNC();
            LOAD_IMAGE(D_80219F10, 0xfd500000, 0x07000070, 0x0733f09e, 0xf5481a00, 0x70, 0x19c03c);
            RECT(x - 20, y + 121, x + 84, y + 137, 0);
            SYNC();
            LOAD_IMAGE(D_8021A590, 0xfd500000, 0x07000060, 0x070cf09e, 0xf5481a00, 0x60, 0x19c00c);
            RECT(x + 84, y + 119, x + 119, y + 123, 0);
            RECT(x + 84, y + 133, x + 119, y + 137, 0);
            SYNC();
            for (field_index = 0; field_index < 2; ++field_index) {
                u32 row = field_index == 0 ? 5 : 19;
                u8 value = site->byte1E;
                u32 hundreds, tens, ones;
                value = (u8)value != 255 ? ((value & 128) ? (value & 127) : value) : 50;
                LOAD_IMAGE(D_8021A730, 0xfd500000, 0x07000070, 0x0719f09e, 0xf5481a00, 0x70, 0x19c01c);
                hundreds = field_index == 0 ? (u16)(site->value / 100) : (u8)((u8)value / 100);
                if (hundreds) {
                    RECT(x + 84, (s16)(y + (row + 105)), x + 92, (s16)(y + (row + 105)) + 8, hundreds * 8);
                }
                tens = field_index == 0 ? (u16)(site->value % 100) / 10 : (u8)((u8)value % 100) / 10;
                if ((hundreds != 0) | (tens != 0)) {
                    RECT(x + 92, (s16)(y + (row + 105)), x + 100, (s16)(y + (row + 105)) + 8, tens * 8);
                }
                ones = field_index == 0 ? site->value % 10 : (u8)value % 10;
                RECT(x + 100, (s16)(y + (row + 105)), x + 108, (s16)(y + (row + 105)) + 8, ones * 8);
                SYNC();
            }
            D_8018F480 = saved_mode;
        }
    }
}
