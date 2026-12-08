#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/image_1f_view.h"
#include "game/indexed_record_lookup.h"
#include "game/dialogue_text.h"

extern void *func_001F0A9C(s32);
extern s32 func_00201E08(s32, s32, s32);
extern s32 event_flag_test(s16);
struct Opt1F {
    u8 unk0[4];
    s16 flag;
};
extern struct Opt1F *func_001F21A4(s32);
extern void func_001F913C(Size1F *, s32, s32);
extern void func_0004ef34(void *, s32, s32);
extern void func_000577a0(s32, s32);
extern u8 *g_battle_scene_context;
extern struct Opt1F D_801CE900[];
extern u16 D_801939B8[];
extern u8 D_801939CC, D_801E66C0[], D_801E66C8[];
#define PAIR COMBAT_DRAW_PAIR
#define ACTIVE(slot) event_flag_test(D_801CE900[slot].flag)
#define SELECTED g_battle_scene_context[0x57DC]
#define XY(x,y) (COMBAT_DRAW_FIELD((x)*4,12,12) | COMBAT_DRAW_FIELD((y)*4,0,12))
#define RECT(x,y) (0xE4000000 | COMBAT_DRAW_FIELD((x)*4,12,12) | COMBAT_DRAW_FIELD((y)*4,0,12))
#define PAL(image) ((u8 *)(image) + (func_00201E08((image)->unk0[3], (image)->w, (image)->h) + 8))
#define LOAD_PAL(address, count) { \
    PAIR(0xFD100000, (u32)(address)); \
    PAIR(0xE8000000, 0); PAIR(0xF5000100, 0x07000000); \
    PAIR(0xE6000000, 0); PAIR(0xF0000000, count); PAIR(0xE7000000, 0); \
}

void func_00216A38(void)
{
    s32 widths[6];
    s32 count = 0;
    s32 slot, x, y, top;
    Size1F *bar, *frame, *icons, *marker;
    u8 *tiles;
    s32 tile_offset;

    if (!*(s32 *)(g_battle_scene_context + 0x57D8))
        return;
    bar = func_001F0A9C(0x3A53A0);
    frame = func_001F0A9C(0x3A3DD8);
    icons = func_001F0A9C(0x3A3B42);
    tiles = func_001F0A9C(0x1DF7BF8);
    marker = func_001F0A9C(0x3A55CE);
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            count++;
            widths[slot] = (168 - D_801939B8[slot]) * bar->w / 168;
            if (!((D_801939CC >> slot) & 1) && widths[slot] == bar->w)
                widths[slot] = 0;
        } else {
            widths[slot] = -1;
        }
    }
    x = (320 - frame->w) / 2;
    top = (209 - count * 17) / 2;
    y = top;
    PAIR(0xE7000000, 0);
    LOAD_PAL(PAL(frame), 0x073FC000);
    func_001F8DDC(frame, 0, 0, frame->w, 24, x, y);
    y += 24;
    for (slot = 0; slot < count; slot++, y += 17) {
        func_001F8DDC(frame, 0, 25, frame->w, 17, x, y);
    }
    PAIR(0xE7000000, 0);
    PAIR(0xE200001C, 0x0F0A4000);
    func_001F8DDC(frame, 0, 43, frame->w, 7, x, y);
    PAIR(0xE200001C, 0x00504240);
    PAIR(0xE7000000, 0);

    y = top + 24;
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            if (SELECTED == slot) {
                PAIR(0xFA000000, 0x2020FF80);
                PAIR(0xFCFFFFFF, 0xFFFDF6FB);
                PAIR(0xE7000000, 0);
                PAIR(RECT(x + 96, y + 16), XY(x + 6, y));
                PAIR(0xE1000000, 0);
                PAIR(0xF1000000, 0);
                PAIR(0xE7000000, 0);
                PAIR(0xE7000000, 0);
                PAIR(0xFC119623, 0xFF2FFFFF);
                PAIR(0xFA000000, 0xFFFFFFFF);
                break;
            }
            y += 17;
        }
    }
    slot = 0;

    y = top + 24;
    for (; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            tile_offset = (slot + 40) * 256;
            if (func_001F21A4(slot)) {
                LOAD_PAL(tiles, 0x073FC000);
                PAIR(0xFD500000, (u32)(tiles + tile_offset));
                PAIR(0xF5500000, 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF3000000, 0x0707F400);
                PAIR(0xE7000000, 0);
                PAIR(0xF5480400, 0);
                PAIR(0xF2000000, 0x0003C03C);
                PAIR(0xE7000000, 0);
                PAIR(RECT(x + 23, y + 16), XY(x + 7, y));
                PAIR(0xE1000000, 0);
                PAIR(0xF1000000, 0x04000400);
                PAIR(0xE7000000, 0);
            } else {
                LOAD_PAL(PAL(icons), 0x0703C000);
                func_001F8DDC(icons, 0, slot * 16, 16, 16, x + 7, y);
            }
            y += 17;
        }
    }

    y = top + 24;
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            func_0004fe04(SELECTED == slot ? D_801E66C0 : D_801E66C8);
            func_0004ef34(item_get_name((u16)(slot + 39)), x + 26, y + 1);
            y += 17;
        }
    }

    y = top + 24;
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            LOAD_PAL(PAL(bar) + slot * 64, 0x073FC000);
            func_001F8DDC(bar, 0, 0, widths[slot], bar->h, x + 104, y + 5);
            y += 17;
        }
    }
    if (*(s32 *)(g_battle_scene_context + 0x6080) & 0x20) {
        y = top + 24;
        for (slot = 0; (u32)slot < 6; slot++) {
            if (ACTIVE(slot)) {
                if (func_001F21A4(slot)) {
                    LOAD_PAL(PAL(marker), 0x0703C000);
                    func_001F913C(marker, x + 110, y + 4);
                }
                y += 17;
            }
        }
    }

    y = top + 24;
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            if (SELECTED == slot) {
                func_000577a0(x - 10, y + 3);
                break;
            }
            y += 17;
        }
    }
}
