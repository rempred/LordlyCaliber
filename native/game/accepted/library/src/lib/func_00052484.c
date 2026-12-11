#include "game/cutscene_panels.h"

typedef struct {
    u32 first;
    u32 second;
} PanelCommand;
extern PanelCommand *g_display_list_cursor;
extern u8 g_high_res_mode;
extern void (*D_8018FE18[])(u8 *, s32, s32);
extern s32 func_00057398(u8 *, s32);
extern void func_000573ac(u8 *, s32, u8 *, u8);
extern Panel *func_00055308(void);
extern void func_00054164(void *, u8, u8, s32, s32, s32);
extern void func_00052ae8(Panel *, PanelContent *);

typedef struct {
    u8 pad[0xC8];
    u8 *image;
    u8 *palette;
} PanelSheet;
#define SHEET ((PanelSheet *)g_panel_list)
#define PAIR(a,b) { PanelCommand *cmd = g_display_list_cursor++; cmd->first = (a); cmd->second = (b); }

#define SYNC() PAIR(0xE7000000, 0)
#define POS(n) ((u32)(((s16)((n)*4) > 0) ? (s16)((n)*4) : 0) & 0xfff)
#define MIN_ZERO(x) ((x) < 0 ? (x) : 0)
#define CLIP(n) MIN_ZERO((s16)((n)*4) * 8)
#define SCISSOR(bounds) { SYNC(); PAIR(0xED000000, bounds); SYNC(); }

static __inline__ void loadPalette(u8 *palette) {
    PAIR(0xFD100000, (u32)palette);
    PAIR(0xE8000000, 0);
    PAIR(0xF5000100, 0x07000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF0000000, 0x0703C000);
    PAIR(0xE7000000, 0);
}

static __inline__ void drawScrollMarker(s32 left, s32 top, s32 right, s32 bottomEdge, u16 textureS)
{
    SYNC();
    PAIR(0xE4000000 | (POS(right) << 12) | POS(bottomEdge - 5), (POS(left) << 12) | POS(top));
    PAIR(0xE1000000, ((u32)(textureS - ((s16)(left * 4) < 0 ? CLIP(left) : 0)) << 16) |
          (u16)(0 - ((top * 4) < 0 ? CLIP(top) : 0)));
    PAIR(0xF1000000, 0x04000400);
    SYNC();
}

void func_00052484(Panel *panel, s32 index)
{
    s32 alpha = *(s16 *)((u8 *)panel + index * 2 + 0x18);
    s32 x, y, row;
    PanelContent *content;
    if (alpha == 0) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    PAIR(0xFA000000, alpha | ~255);
    PAIR(0xE3000C00, 0);
    PAIR(0xE3001201, 0);
    if (alpha == 255) {
        PAIR(0xE200001C, 0x0F0A7008);
    } else {
        PAIR(0xE200001C, 0x00504240);
    }
    g_display_list_cursor->first = 0xFC119623;
    g_display_list_cursor->second = 0xFF2FFFFF;
    g_display_list_cursor++;
    content = panel->content;
    x += *(s16 *)(content->pad5F8);
    y += *(s16 *)(content->pad5F8 + 2);
    for (row = 0; row < content->field5F4; row++) {
        s32 line = content->field5F1 + row;
        if (line < content->field5F5) {
            u8 *text;
            if (panel->flags & 4) {
                if (row == content->field5FC) {
                    text = content->pad500;
                    func_000573ac((u8 *)panel, line, text, content->field5FD);
                } else if (row >= content->field5FC) {
                    text = content->pad500;
                    *text = 0;
                } else {
                    text = (u8 *)func_00057398((u8 *)panel, line);
                }
            } else {
                text = (u8 *)func_00057398((u8 *)panel, line);
            }
            {
                s32 baseline = row * content->field5F6;
                baseline += 5;
                D_8018FE18[g_high_res_mode](text, x + 6, y + baseline);
            }
        }
    }
    switch (content->field5F0) {
    case 0:
        if (content->field5F2 + content->field5F4 < content->field5F5) {
            s32 frame;
            s32 rightEdge, bottomEdge;
            if (panel == func_00055308()) {
                frame = (g_panel_list->fieldD0 >> 2) & 3;
            } else {
                frame = 0;
            }
            PAIR(0xE3001001, 0x8000);
            loadPalette(SHEET->palette + 0xA0);
            PAIR(0xD7000002, 0x80008000);
            PAIR(0xFD500000, (u32)(SHEET->image + 0xB20));
            PAIR(0xF5500000, 0x07000000);
            PAIR(0xE6000000, 0);
            PAIR(0xF3000000, 0x070FF200);
            PAIR(0xE7000000, 0);
            PAIR(0xF5400800, 0);
            PAIR(0xF2000000, 0x000FC03C);
            rightEdge = x + (panel->field34 - panel->field2C);
            bottomEdge = y + (panel->field38 - panel->field30);
            drawScrollMarker(rightEdge - 20, bottomEdge - 20, rightEdge - 5, bottomEdge, frame * 512);
        }
        break;
    case 1:
        if (g_high_res_mode) { SCISSOR(0xA00780); }
        else { SCISSOR(0x4FC3BC); }
        {
            s32 edge = panel->field34 - 4;
            s32 top = panel->field30 + 6;
            s32 bottom = panel->field38 - 12;
            func_00054164(panel, content->field5F1, content->field5F2, edge, top, bottom);
        }
        break;
    }
    func_00052ae8(panel, content);
}
