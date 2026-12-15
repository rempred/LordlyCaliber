/*
 * Draw the campaign main menu labels, cursor and header artwork.
 * Fade a clipped rectangle over the panel as the submenu opens or closes.
 */
#include "game/ovl_17_menus.h"
#include "game/combat_draw_commands.h"

extern s32 *D_8019C908;
extern u8 *D_8019C8E0;
extern u16 D_8019C906;
extern s8 D_8019C90C;
extern s16 D_8019C914;
extern volatile u8 D_8019C915;
typedef struct {
    u32 palette;
    u32 texture;
} MenuArt;
extern MenuArt D_8019C8D8;
extern CombatDrawCommand D_8019C1F0[];

void func_000523b4(s32 fade);
void func_0004ef34(void *text, s32 x, s32 y);
void panel_draw_selection_cursor(s32 x, s32 y);

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define QUARTER(pixel) ((s32)((u32)(pixel) * 4u))
#define SCREEN(pixel) ((u32)QUARTER(pixel) & (u32)(~(s32)(s16)QUARTER(pixel) >> 31) & 0xFFCu)
#define SCISSOR_COORD(pixel) ((u32)(s32)((s16)(pixel) * 4.0f) & 0xFFFu)
#define TEX_MIN(pixel) ((s16)QUARTER(pixel) * 8 < 0 ? (s16)QUARTER(pixel) * 8 : 0)
#define RECTANGLE(left, top, right, bottom) { \
    CombatDrawCommand *offset; \
    SYNC(); \
    EMIT((SCREEN(right) << 12) | ((0xE4000000 | SCREEN(bottom)) & 0xFF000FFFu), (SCREEN(left) << 12) | SCREEN(top)); \
    offset = g_display_list_cursor++; \
    offset->first = 0xE1000000; \
    offset->second = ((u32)((s16)QUARTER(left) < 0 ? -TEX_MIN(left) : 0) << 16) | (u16)(QUARTER(top) < 0 ? -TEX_MIN(top) : 0); \
    EMIT(0xF1000000, 0x04000400); \
    SYNC(); \
}

/* The scissor path narrows the left edge before packing the quarter-pixel field. */
#define CLIPPED_RECTANGLE(left, top, right, bottom) { \
    CombatDrawCommand *offset; \
    u16 packed_x = (left); \
    s16 quarter_x = (s16)((left) * 4); \
    packed_x <<= 2; \
    SYNC(); \
    packed_x &= ~(s32)quarter_x >> 31; \
    packed_x &= 0xffc; \
    EMIT((SCREEN(right) << 12) | ((0xE4000000 | SCREEN(bottom)) & 0xFF000FFFu), (((u32)(u16)packed_x) << 12) | SCREEN(top)); \
    offset = g_display_list_cursor++; \
    offset->first = 0xE1000000; \
    offset->second = ((u32)(quarter_x < 0 ? -(quarter_x * 8 < 0 ? quarter_x * 8 : 0) : 0) << 16) | (u16)((s16)(top) < 0 ? -TEX_MIN(top) : 0); \
    EMIT(0xF1000000, 0x04000400); \
    SYNC(); \
}

typedef struct {
    u8 panel_prefix[0x7C];
    s32 left, top, right, bottom;
} MenuPanelBounds;

static inline s32 nonnegative_edge(s32 value)
{
    return value & (~(s32)(s16)value >> 31);
}

void func_0006a628(Panel *panel, s32 index)
{
    s32 row;
    s16 text_x, text_y;
    s32 x, y;
    SYNC();
    func_000523b4(panel->field18);
    text_x = panel->field2C + 20;
    text_y = panel->field30 + 5;
    for (row = 0; row < D_8019C906; row++) {
        func_0004ef34(D_8019C8E0 + ((s32 *)D_8019C8E0)[D_8019C908[row]], text_x, text_y);
        text_y += 20;
    }
    if (panel->field26 != 0) {
        return;
    }
    {
        s32 origin_x = panel->field2C;
        s32 offset = D_8019C90C * 20 + 6;
        s32 origin_y = panel->field30;
        panel_draw_selection_cursor(origin_x, origin_y + offset);
    }
    SYNC();
    EMIT(0xED000000, 0x004FC3BC);
    SYNC();
    x = panel->field2C + 6;
    y = panel->field30 - 3;
    EMIT(0xFD100000, (u32)D_8019C8D8.palette);
    EMIT(0xE8000000, 0);
    EMIT(0xF5000100, 0x07000000);
    EMIT(0xE6000000, 0);
    EMIT(0xF0000000, 0x0703C000);
    SYNC();
    EMIT(0xFD500000, (u32)D_8019C8D8.texture);
    EMIT(0xF5500000, 0x07000000);
    EMIT(0xE6000000, 0);
    EMIT(0xF3000000, 0x0707F200);
    SYNC();
    EMIT(0xF5400800, 0);
    EMIT(0xF2000000, 0x000FC01C);
    RECTANGLE(x, y, x + 51, y + 8);
    {
        u16 *flags = &D_8019C900.list.flags;
        if (D_8019C900.list.flags & 1) {
            s32 left;
            s32 top;
            s32 right;
            s32 bottom;
            CombatDrawCommand *scissor;
            s32 panel_left;
            u32 first_word;
            s16 clip_left;
            {
                CombatDrawCommand *call = g_display_list_cursor;
                call->first = 0xDE000000;
                call->second = (u32)D_8019C1F0;
                g_display_list_cursor = call + 1;
            }
            if (*flags & 2) {
                D_8019C914 -= 26;
                if (D_8019C914 < 0) {
                    D_8019C914 = 0;
                    *flags &= ~1;
                }
            } else {
                D_8019C914 += 26;
                if (D_8019C914 > 160) {
                    D_8019C914 = 160;
                }
            }
            {
                CombatDrawCommand *color = g_display_list_cursor++;
                u32 opacity;
                ((volatile CombatDrawCommand *)color)->first = 0xFA000000;
                opacity = D_8019C915;
                color->second = opacity;
            }
            panel_left = ((MenuPanelBounds *)panel)->left;
            top = nonnegative_edge(((MenuPanelBounds *)panel)->top - 3);
            right = ((MenuPanelBounds *)panel)->right + 5;
            left = nonnegative_edge(panel_left - 5);
            clip_left = left;
            bottom = ((MenuPanelBounds *)panel)->bottom + 3;
            SYNC();
            scissor = g_display_list_cursor++;
            first_word = 0xED000000 | ((s16)left >= 0 ? SCISSOR_COORD(left) << 12 : 0);
            scissor->first = first_word;
            if ((s16)top >= 0) {
                scissor->first = first_word | SCISSOR_COORD(top);
            }
            scissor->second = ((s16)right == 320 ? 0x004FC000 : SCISSOR_COORD(right) << 12) |
                              ((s16)bottom == 240 ? 0x3BC : SCISSOR_COORD(bottom));
            SYNC();
            CLIPPED_RECTANGLE(clip_left, top, right, bottom);
        }
    }
}
