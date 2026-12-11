#include "game/cutscene_panels.h"
#include "game/cutscene_sprite_rect.h"
#include "game/title_image_header.h"

extern u8 D_8023DF48[];
extern s32 D_8023DE40;
extern s32 D_8023DE44;

#define PAIR COMBAT_DRAW_PAIR
#define PIPE_SYNC() PAIR(0xE7000000, 0)

#define LOAD_PALETTE(address) { \
    PAIR(0xFD100000, (u32)(address)); \
    PAIR(0xE8000000, 0); \
    PAIR(palette_tile, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF0000000, 0x0703C000); \
    PIPE_SYNC(); \
}

/* The CI4 load count and the DXT fraction occupy separate 12-bit fields. */
#define LOAD_BLOCK(count, width) { \
    CombatDrawCommand *packet = g_display_list_cursor++; \
    s32 last_texel, numerator; \
    u32 fields; \
    packet->first = 0xF3000000; \
    numerator = (width) / 16 > 0 ? (width) / 16 + 2047 : 2048; \
    last_texel = (count); \
    fields = 0x07000000 | COMBAT_DRAW_FIELD(last_texel < 2047 ? last_texel : 2047, 12, 12); \
    if ((width) / 16 > 0) { \
        packet->second = fields | COMBAT_DRAW_FIELD(numerator / ((width) / 16), 0, 12); \
    } else { \
        packet->second = fields | COMBAT_DRAW_FIELD(numerator, 0, 12); \
    } \
}

#define SET_LINE(w) (0xF5400000 | COMBAT_DRAW_FIELD((((w) >> 1) + 7) >> 3, 9, 9))
#define STRIP_SIZE(w) (COMBAT_DRAW_FIELD(((w) - 1) * 4, 12, 12) | 28)
#define TOP_LEFT(x, y) (COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x)), 12, 12) | \
                        COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y)), 0, 12))

#define DRAW_STRIP(left, top, right, bottom_field, texture_s, origin_t) { \
    PIPE_SYNC(); \
    PAIR((CUTSCENE_RECT_FIELD((right) * 4, 12) | 0xE4000000) | (bottom_field), TOP_LEFT(left, top)); \
    PAIR(0xE1000000, COMBAT_DRAW_FIELD(((texture_s) << 5) - PANEL_CLIP(left, PANEL_QUARTER(left), 512), 16, 16) | \
                     COMBAT_DRAW_FIELD(-(origin_t), 0, 16)); \
    PAIR(0xF1000000, 0x02000200); \
    PIPE_SYNC(); \
}

void func_0028F18C(void) {
    u32 render_opcode, render_mode, palette_tile;
    PanelPositionState *state = g_cutscene_panel_position_state;
    TitleImageHeader *image = (TitleImageHeader *)state->subjects[131];
    PanelPositionState *position;
    s32 cell_x, world_x, world_y, scroll_x;
    u32 columns, height, groups;
    u8 *palette, *base, *pixels;
    u32 row_bytes;
    s32 width, x, y;
    s16 frame;
    s32 texture_s;
    u16 strip_y;

    if (((u8 *)state)[0x23B] == 1) {
        return;
    }
    render_opcode = 0xE200001C;
    render_mode = 0x00504240;
    palette_tile = 0xF5000100;

    PAIR(0xDE000000, (u32)D_8023DF48);
    PAIR(render_opcode, render_mode);
    PIPE_SYNC();

    columns = image->width;
    height = image->height;
    groups = (columns + 15U) >> 4;
    row_bytes = groups * 8;
    width = groups << 4;
    base = (u8 *)state->subjects[131];
    PAIR(0xFA000000, 0xFFFFFFFF);
    PIPE_SYNC();
    palette = base + (row_bytes * height + 8);
    pixels = base + sizeof(TitleImageHeader);
    LOAD_PALETTE(palette);

    PAIR(0xFD500000, (u32)pixels);
    PAIR(0xF5500000, 0x07000000);
    PAIR(0xE6000000, 0);
    LOAD_BLOCK((s32)(groups * 32) - 1, width);
    PIPE_SYNC();
    PAIR(SET_LINE(width), 0);
    PAIR(0xF2000000, STRIP_SIZE(width));

    position = g_cutscene_panel_position_state;
    world_x = *(s32 *)((u8 *)position + 0x1B8);
    cell_x = ((u8 *)position)[0x244];
    world_y = *(s32 *)((u8 *)position + 0x1E0);
    scroll_x = D_8023DE40;
    x = world_x - cell_x * 60 + scroll_x - 52;
    y = world_y - ((u8 *)position)[0x245] * 72 + D_8023DE44 - 54;
    frame = ((u8 *)position)[0x239] >> 2;
    /* Both strips use the low halfword of Y for the texture-origin test. */
    strip_y = (u16)y;
    texture_s = frame * 16;
    DRAW_STRIP(x, y, x + 32, CUTSCENE_RECT_FIELD((y + 16) * 4, 0), frame * 16,
               CUTSCENE_RECT_ORIGIN(strip_y * 4, (s16)strip_y, 512));

    PAIR(0xFD500000, (u32)(pixels + 8 * row_bytes));
    PAIR(0xF5500000, 0x07000000);
    PAIR(0xE6000000, 0);
    LOAD_BLOCK(width * 2 - 1, width);
    PIPE_SYNC();
    PAIR(SET_LINE(width), 0);
    PAIR(0xF2000000, STRIP_SIZE(width));
    DRAW_STRIP(x, strip_y + 16, x + 32, COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(strip_y + 32)), 0, 12),
               texture_s, PANEL_CLIP(strip_y + 16, ((s16)strip_y + 16) * 4, 512));
    PIPE_SYNC();
}
