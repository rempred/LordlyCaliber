#include "game/stage_map_display.h"
#include "game/chapter_card.h"
#include "game/boot_command_stream.h"

extern u8 D_801F105A, D_801EB2D4, D_801EB2D5, D_801EB2D6;
extern u8 D_801EB2C4[], D_801F365D;
extern s32 D_801F3608, D_801F360C, D_801EB2D8, D_801F0DE0;
extern u8 *D_801F3670;
void func_00019e10(void);
void func_0015DF10(u32);

#define EMIT(slot, hi, lo) { \
    gTitleCardDisplayListCursor = packet + (slot) + 1; \
    packet[slot].first = (hi); \
    packet[slot].second = (lo); \
}
#define COORD(v) (((u32)(v) * 4) & 0xFFF)
/* Each 64-by-16 strip consumes thirteen commands and advances the drawing position. */
#define STRIP(slot, offset) { \
    EMIT((slot) + 0, 0xFD180000, (u32)(D_801F3670 + (offset))) \
    EMIT((slot) + 1, 0xF5180000, 0x07014160) \
    EMIT((slot) + 2, 0xE6000000, 0) \
    EMIT((slot) + 3, 0xF3000000, 0x073FF040) \
    EMIT((slot) + 4, 0xE7000000, 0) \
    EMIT((slot) + 5, 0xF5182000, 0x00014160) \
    EMIT((slot) + 6, 0xF2000000, 0x000FC03C) \
    EMIT((slot) + 7, 0xE7000000, 0) \
    EMIT((slot) + 8, 0xE4000000 | (COORD(x + 64) << 12) | COORD(y + 16), (COORD(x) << 12) | COORD(y)) \
    EMIT((slot) + 9, 0xE1000000, 0) \
    EMIT((slot) + 10, 0xF1000000, 0x04000400) \
    EMIT((slot) + 11, 0xE7000000, 0) \
    EMIT((slot) + 12, 0xE7000000, 0) \
    y += 16; \
}
void func_00131CC4(void)
{
    s32 x, y;
    CombatDrawCommand *packet;
    if (D_801F105A == 0) {
        if (D_801F3670 != 0) {
            boot_command_stream_resource_node_dispatch(0x0218E9B4, D_801EB2D4, -17);
            D_801F3670 = 0;
            D_801EB2D4 = 255;
            D_801EB2D5 = 0;
        }
        D_801EB2D6 = 30;
        D_801EB2D8 = 0;
        return;
    }
    x = D_801F3608;
    y = D_801F360C - 16;
    if (D_801EB2D4 != D_801EB2D5) {
        if (D_801F3670 != 0) {
            func_00019e10();
            boot_command_stream_resource_node_dispatch(0x0218E9B4, D_801EB2D4, -17);
        }
        D_801F3670 = boot_command_stream_dispatch(0x0218E9B4, D_801EB2C4[D_801EB2D5], -10);
        D_801EB2D4 = D_801EB2C4[D_801EB2D5];
    }

    packet = gTitleCardDisplayListCursor;
    EMIT(0, 0xE7000000, 0)
    EMIT(1, 0xE200001C, 0x5041C8)
    EMIT(2, 0xFCFF9BFF, 0xFF34FE7F)
    EMIT(3, 0xE3001201, 0x2000)
    EMIT(4, 0xE3001001, 0)
    if (D_801EB2D5 < 14) {
        EMIT(5, 0xFB000000, 0xFF)
        STRIP(6, 0)
        STRIP(19, 0x1000)
        STRIP(32, 0x2000)
        STRIP(45, 0x3000)
    }
    if (++D_801EB2D8 >= 2) {
        D_801EB2D8 = 0;
        if (++D_801EB2D5 >= 16) D_801EB2D5 = 0;
        if (D_801EB2D5 == 8 && ((D_801F0DE0 != 99) & (D_801F0DE0 != 27)) && D_801F0DE0 != 28)
            func_0015DF10(0x2D4);
    }
    if (D_801F0DE0 == 0 && !(D_801F365D & 2) && --D_801EB2D6 == 0) {
        D_801EB2D6 = 30;
        --D_801F105A;
    }
}
