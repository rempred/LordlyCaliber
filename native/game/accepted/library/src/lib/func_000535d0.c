#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 pad[0xc8];
    u8 *image;
    u8 *palette;
} PanelSheet;

extern u8 g_high_res_mode;
void func_00051a50(void *, u16, u16, s32, s32, s32, s32);

#define SHEET ((PanelSheet *)g_panel_list)
#define SYNC() COMBAT_DRAW_PAIR(0xE7000000, 0)

static __inline__ void loadPalette(u8 *palette)
{
    COMBAT_DRAW_PAIR(0xfd100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xe8000000, 0);
    COMBAT_DRAW_PAIR(0xf5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xe6000000, 0);
    COMBAT_DRAW_PAIR(0xf0000000, 0x0703c000);
    SYNC();
}

#define SHORT_POS(n) ((u32)((s16)(n) > 0 ? (s16)(n) : 0) & 0xfff)
#define PRODUCT(n, d) (((s16)(n) * (s16)(d)) >> 7)
#define CLIP(n, d) ((s16)(d) < 0 ? \
    (PRODUCT(n, d) > 0 ? PRODUCT(n, d) : 0) : \
    (PRODUCT(n, d) < 0 ? PRODUCT(n, d) : 0))
#define SCREEN_COORD(n) ((s32)((u32)(n) << shift))
#define DELTA (1 << step)
#define DRAW_RECT(left, top, right, bottom, s, t) { \
    SYNC(); \
    COMBAT_DRAW_PAIR(0xe4000000 | (SHORT_POS(SCREEN_COORD(right)) << 12) | SHORT_POS(SCREEN_COORD(bottom)), \
                     (SHORT_POS(SCREEN_COORD(left)) << 12) | SHORT_POS(SCREEN_COORD(top))); \
    COMBAT_DRAW_PAIR(0xe1000000, ((u32)((s) - ((s16)SCREEN_COORD(left) < 0 ? CLIP(SCREEN_COORD(left), DELTA) : 0)) << 16) | \
                     (u16)((t) - (SCREEN_COORD(top) < 0 ? CLIP(SCREEN_COORD(top), DELTA) : 0))); \
    COMBAT_DRAW_PAIR(0xf1000000, ((u32)(u16)DELTA << 16) | (u16)DELTA); \
    SYNC(); \
}

void func_000535d0(void *window, u8 firstRow, u8 visibleRows, u8 lastRow,
                   s32 x, s32 top, s32 bottom)
{
    s32 step = 10;
    s32 shift = (g_high_res_mode ? 3 : 0) | 2;
    s32 thumbTop, thumbBottom, trackTop, trackEnd;
    float trackLength, first, span, last;

    if (g_high_res_mode) {
        step = 9;
    }
    trackTop = top + 10;
    trackEnd = bottom - 2;
    trackLength = trackEnd - trackTop;
    first = firstRow;
    span = visibleRows - 1;
    last = lastRow;
    if (last == 0.0f) {
        thumbTop = trackTop;
        thumbBottom = thumbTop + trackLength + 0.5f;
    } else {
        thumbTop = trackTop + first / last * trackLength + 0.5f;
        thumbBottom = thumbTop + span / last * trackLength + 0.5f;
    }

    SYNC();
    COMBAT_DRAW_PAIR(0xe3001001, 0x8000);
    loadPalette(SHEET->palette + 0xc0);
    g_display_list_cursor->first = 0xd7000002;
    g_display_list_cursor->second = 0x80008000;
    g_display_list_cursor++;
    func_00051a50(SHEET->image + 0xd20, 16, 16, 0, 0, 0, 0);
    if (first != 0.0f) {
        DRAW_RECT(x, top, x + 7, top + 7, 0, 0);
    }
    if (first + span < last) {
        DRAW_RECT(x, bottom, x + 7, bottom + 7, 256, 0);
    }
    if (first == 0.0f || !(last < first + span)) {
        loadPalette(SHEET->palette + 0x180);
        DRAW_RECT(x - 1, thumbTop, x + 6, thumbBottom - 1, 0, 256);
        DRAW_RECT(x - 1, thumbBottom - 2, x + 6, thumbBottom, 256, 256);
    }
    SYNC();
}
