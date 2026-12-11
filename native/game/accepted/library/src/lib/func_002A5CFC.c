#include "game/loader_scene.h"
#include "game/cutscene_panels.h"

typedef struct {
    u32 first;
    u32 second;
} PanelCommand;
extern PanelCommand *g_display_list_cursor;
extern void func_00054164(void *, u8, u8, s32, s32, s32);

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

void func_000523b4(s32 alpha);
void func_00051c48(void);
void func_002A5CFC(Panel *panel, s32 index)
{
    u32 work[4];
    s16 alpha = ((s16 *)((u8 *)panel + 0x18))[index];
    PanelContent *content;
    if (!alpha) return;
    content = panel->content;
    func_000523b4(alpha);
    func_002A54A8((u16 *)g_cutscene_scene_manager->panel_slots[6]->field04, panel);
    switch (content->field5F0) {
    case 0:
        if (content->field5F2 + content->field5F4 < content->field5F5) {
            s32 frame;
            s32 rightEdge, bottomEdge;
            if (!panel->link04) {
                frame = (g_panel_list->fieldD0 >> 2) & 3;
            } else {
                frame = 0;
            }
            PAIR(0xE3001001, 0x8000);
            PAIR(0xFD100000, (u32)(SHEET->palette + 0xA0));
    PAIR(0xE8000000, 0);
    PAIR(0xF5000100, 0x07000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF0000000, 0x0703C000);
    PAIR(0xE7000000, 0);
            PAIR(0xD7000002, 0x80008000);
            PAIR(0xFD500000, (u32)(SHEET->image + 0xB20));
            PAIR(0xF5500000, 0x07000000);
            PAIR(0xE6000000, 0);
            PAIR(0xF3000000, 0x070FF200);
            PAIR(0xE7000000, 0);
            PAIR(0xF5400800, 0);
            PAIR(0xF2000000, 0x000FC03C);
            rightEdge = panel->field34;
            bottomEdge = panel->field38;
            drawScrollMarker(rightEdge - 20, bottomEdge - 20, rightEdge - 5, bottomEdge, frame * 512);
        }
        break;
    case 1:
        func_00051c48();
        {
            s32 edge = panel->field34 - 4;
            s32 top = panel->field30 + 6;
            s32 bottom = panel->field38 - 12;
            func_00054164(panel, content->field5F1, content->field5F2, edge, top, bottom);
        }
        break;
    }
}
