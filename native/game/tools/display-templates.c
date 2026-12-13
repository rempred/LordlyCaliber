/* Shared F3DEX2 texture setup and label/digit rectangles. */
#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "artwork.h"

#define SYNC {0xe7000000, 0}
#define TEXTURE_SETUP \
    SYNC, {0xfd100000, (u32)display.palette}, {0xe8000000, 0}, \
    {0xf5000100, 0x07000000}, {0xe6000000, 0}, {0xf0000000, 0x0703c000}, \
    SYNC, {0xfd500000, (u32)display.texture}, {0xf5500000, 0x07000000}, \
    {0xe6000000, 0}, {0xf3000000, 0x070ff200}, SYNC, {0xf5400800, 0}, \
    {0xf2000000, 0x000fc03c}, SYNC
#define RECT(x, y, w, h, uv) \
    {0xe4000000U | (((x) + (w)) << 14) | (((y) + (h)) << 2), ((x) << 14) | ((y) << 2)}, \
    {0xe1000000, uv}, {0xf1000000, 0x04000400}, SYNC
#define DIGIT(x, y) RECT(x, y, 6, 8, 0x03000000)
#define ALIGNMENT(y, label) \
    {TEXTURE_SETUP, RECT(136, 20, 18, 8, label), DIGIT(135, y), DIGIT(141, y), DIGIT(147, y)}

#ifdef LC_LUCK
#define ROWS 1
#else
#define ROWS 6
#endif

struct DisplayModule {
    u32 signature, version, length, entry, palette_offset, texture_offset, list_offset, list_bytes;
    u16 x, y;
    u8 header[0x100 - 36];
    u8 code[0x400];
    u16 palette[16];
    u8 texture[512];
    CombatDrawCommand commands[ROWS][31];
    u8 padding[LC_BYTES - 0x720 - ROWS * 248];
};

struct DisplayModule display = {
    LC_SIGNATURE, LC_VERSION, LC_BYTES, 0x100, 0x500, 0x520, 0x720, ROWS * 248,
#ifdef LC_LUCK
    110, 31,
#else
    136, 20,
#endif
    {0}, {0}, {0, 0x2907, 0xf7b5, 0x94d3}, LC_TEXTURE,
    {
#ifdef LC_LUCK
        {TEXTURE_SETUP, RECT(110, 31, 18, 8, 0), DIGIT(131, 31), DIGIT(138, 31), DIGIT(145, 31)}
#else
        ALIGNMENT(31, 0), ALIGNMENT(47, 0x03000000), ALIGNMENT(63, 0x03000000),
        ALIGNMENT(79, 0x03000000), ALIGNMENT(95, 0x03000000), ALIGNMENT(111, 0x03000000)
#endif
    }, {0}
};
