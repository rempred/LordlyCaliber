#include "game/ovl_17_records.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

extern CombatDrawCommand D_8019C420[];
extern u8 D_8019C4C0[];
extern void *D_8019C8D0[];
void func_000225d0(void *matrix, float left, float right, float bottom, float top, float near_plane, float far_plane, float scale);
void guTranslate(void *matrix, float x, float y, float z);

Rec699 *func_0006cae0(Rec699 *matrix)
{
    u8 *image;
    u8 *palette;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8019C420);
    func_000225d0(matrix, -160.0f, 160.0f, -120.0f, 120.0f, -1000.0f, 1000.0f, 1.0f);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)matrix++);
    /* The two resource reads precede the texture commands. */
    palette = (u8 *)*(void *volatile *)D_8019C8D0 + 0x20;
    image = (u8 *)*(void *volatile *)D_8019C8D0 + 0x840;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)image);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07018060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0x00018060);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    guTranslate(matrix, 0.0f, 0.0f, 0.0f);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)matrix++);
    COMBAT_DRAW_PAIR(0x01004008, (u32)D_8019C4C0);
    COMBAT_DRAW_PAIR(0x06000204, 0x406);
    return matrix;
}
