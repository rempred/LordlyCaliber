#include "game/scenario_loader_171ea0.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

extern void *D_8021AFC8, *D_8021AFCC;
extern u8 D_8021AFE7, D_8021AFE8;
extern s32 D_8021AC1C;
extern CombatDrawCommand D_80186BD0[];

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define PALETTE(resource) { \
    SYNC(); \
    EMIT(0xE3001001, 0x8000); \
    EMIT(0xFD100000, (u32)(resource)); \
    EMIT(0xE8000000, 0); \
    EMIT(0xF5000100, 0x07000000); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF0000000, 0x073FC000); \
}
#define STRIP(resource, offset, load, tile, size) { \
    SYNC(); \
    EMIT(0xFD500000, (u32)(resource) + (offset)); \
    EMIT(0xF5500000, 0x07080200); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF3000000, load); \
    SYNC(); \
    EMIT(tile, 0x80200); \
    EMIT(0xF2000000, size); \
}
/* The optional draw can update the scroll offset. Reload it before placing the next strip. */
#define DRAW_ROW(top, bottom) { \
    if (D_8021AC1C < 96) { \
        func_00175134(0, top, 96 - D_8021AC1C, bottom, D_8021AC1C); \
        SYNC(); \
        x = 116 - D_8021AC1C; \
    } else { \
        x = 116 - D_8021AC1C; \
    } \
    func_00175134(x, top, x + 96, bottom, 0); \
    SYNC(); \
    x += 116; \
    func_00175134(x, top, x + 96, bottom, 0); \
    SYNC(); \
    x += 116; \
    func_00175134(x, top, x + 96, bottom, 0); \
}

void func_001752A8(void)
{
    s32 x, y;
    y = 190;
    EMIT(0xDE000000, (u32)D_80186BD0);
    EMIT(0xE200001C, 0x00504240);
    EMIT(0xFCFF9BFF, 0xFF34FE7F);
    EMIT(0xFB000000, 0xDFDFDF00 | D_8021AFE7);
    PALETTE(D_8021AFC8);
    STRIP(D_8021AFC8, 0x200, 0x071AF0AB, 0xF5481800, 0x17C020);
    DRAW_ROW(y, y + 9);
    STRIP(D_8021AFC8, 0x560, 0x071AF0AB, 0xF5481800, 0x17C020);
    y += 9;
    DRAW_ROW(y, y + 9);
    SYNC();
    EMIT(0xFCFF9BFF, 0xFF34FE7F);
    EMIT(0xFB000000, 0xDFDFDF00 | D_8021AFE8);
    PALETTE(D_8021AFCC);
    STRIP(D_8021AFCC, 0x200, 0x0727F080, 0xF5482000, 0x1FC024);
    func_00175134(D_8021AC1C, 108, D_8021AC1C + 128, 118, 0);
    STRIP(D_8021AFCC, 0x700, 0x0723F080, 0xF5482000, 0x1FC020);
    func_00175134(D_8021AC1C, 118, D_8021AC1C + 128, 128, 0);
    SYNC();
}
