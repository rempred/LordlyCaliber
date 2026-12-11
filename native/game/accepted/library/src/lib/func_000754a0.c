#include "game/cold_boot_071280.h"
#include "common/types.h"
#include "common/bcopy.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"

extern u8 *D_801951AC, *D_8019780C;
typedef struct {
    u8 pad[0x10];
    u8 *vertices;
} VertexBuffer;
extern VertexBuffer *g_active_frame_buffers;
extern u16 D_800E79E0;
extern const u8 D_801A1930[];

void func_000754a0(s32 source)
{
    u32 texture;
    if (source == 0) {
        texture = *(u32 *)(D_801951AC + 0x24);
    } else {
        texture = *(u32 *)(D_8019780C + 0x1C);
    }

    COMBAT_DRAW_PAIR(0xDA380007, (u32)g_panel_list + 0x80000008);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)g_panel_list + 0x80000048);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_panel_list + 0x80000088);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD9000000, 0);
    COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x200404);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
    COMBAT_DRAW_PAIR(0xFC121824, 0xFF33FFFF);
    COMBAT_DRAW_PAIR(0xE3000C00, 0x80000);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD100000, texture + 0x80);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, texture + 0x4A0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07018060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0x18060);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC0FC);
    bcopy(D_801A1930, g_active_frame_buffers->vertices + D_800E79E0 * 16, 64);
    COMBAT_DRAW_PAIR(0x01004008, (u32)(g_active_frame_buffers->vertices + D_800E79E0 * 16));
    COMBAT_DRAW_PAIR(0x06000204, 0x406);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    D_800E79E0 += 4;
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
