#include "game/cutscene_panels.h"
#include "common/bcopy.h"

typedef struct { u32 first, second; } PanelCommand;
typedef struct { u8 pad[0xC8]; u8 *image, *palette; } PanelSheet;
typedef struct { u8 pad[0x10]; CombatDrawVertex *vertices; } FrameBuffers;
typedef struct { u8 pad[0x7C]; s32 left, top, right, bottom; } ClipRect;

extern PanelCommand *g_display_list_cursor;
extern u8 g_high_res_mode;
extern u8 D_8018FE20[];
extern FrameBuffers *g_active_frame_buffers;
extern u16 D_800E79E0;
extern void func_0004ef18(void);
extern void func_00051a50(void *, u16, u16, s32, s32, s32, s32);
extern void func_00058478(u16, s32, s32, s32, s32);

#define PAIR(a, b) { PanelCommand *cmd = g_display_list_cursor++; cmd->first = (a); cmd->second = (b); }
#define SYNC() PAIR(0xE7000000, 0)
#define SHEET ((PanelSheet *)g_panel_list)
#define SCISSOR(bounds) { SYNC(); PAIR(0xED000000, bounds); SYNC(); }
#define CALLBACK(p, off) (*(PanelCallback *)((u8 *)(p)+(off)))
#define CLIP(p) ((ClipRect *)(p))
#define SET_EDGE(field, value, limit, bias) { \
    if ((value) < 0) CLIP(panel)->field = 0; \
    else if ((value) >= (limit)) CLIP(panel)->field = (limit); \
    else CLIP(panel)->field = (value) + (bias); \
}
#define FIX(v) ((u32)(s32)((float)(v)*4.0f) & 0xfff)
#define SCISSOR_MIN(v) FIX((v)<0 ? 0 : (v))
#define SCISSOR_MAX(v, limit) FIX((v)==(limit) ? (limit)-1 : (v))
#define PANEL_SCISSOR(scale) { \
    SYNC(); \
    PAIR(0xED000000 | (SCISSOR_MIN(CLIP(panel)->left*(scale))<<12) | SCISSOR_MIN(CLIP(panel)->top*(scale)), \
         (SCISSOR_MAX(CLIP(panel)->right*(scale), 320)<<12) | SCISSOR_MAX(CLIP(panel)->bottom*(scale), 240)); \
    SYNC(); \
}

static __inline__ void loadPalette(u8 *palette)
{
    PAIR(0xFD100000, (u32)palette);
    PAIR(0xE8000000, 0);
    PAIR(0xF5000100, 0x07000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF0000000, 0x0703C000);
    SYNC();
}

void panel_list_draw(void)
{
    Panel *panel;
    if (!g_panel_list || g_panel_list->fieldD2) {
        return;
    }
    func_0004ef18();
    if (g_high_res_mode) {
        SYNC();
        PAIR(0xDC080008, (u32)D_8018FE20);
        SCISSOR(0xA00780);
    }
    panel = g_panel_list->link04;
    PAIR(0xDA380007, (u32)g_panel_list + 0x80000008u);
    PAIR(0xDA380005, (u32)g_panel_list + 0x80000048u);
    PAIR(0xDA380003, (u32)g_panel_list + 0x80000088u);
    for (; panel; panel = panel->link04) {
        if (!(panel->flags & 0x80)) {
            continue;
        }
        SYNC();
        SYNC();
        PAIR(0xE3000A01, 0);
        SYNC();
        PAIR(0xD9000000, 0);
        PAIR(0xD9FFFFFF, 0x200404);
        PAIR(0xE200001C, 0x0F0A4000);
        PAIR(0xF2000000, 0);
        if (panel->flags & 8) {
            PAIR(0xFCFFFFFF, 0xFFFCF279);
        } else {
            PAIR(0xFC121824, 0xFF33FFFF);
        }
        PAIR(0xE3000F00, 0);
        PAIR(0xE3000C00, 0x80000);
        PAIR(0xE3001001, 0x8000);
        PAIR(0xE3001201, 0);
        PAIR(0xE3001402, 0xC00);
        SYNC();
        if (!(panel->flags & 2)) {
            loadPalette(SHEET->palette);
            PAIR(0xD7000002, 0x80008000);
            func_00051a50(SHEET->image, 64, 64, 0, 0, 6, 6);
            bcopy(panel->vertices, g_active_frame_buffers->vertices + D_800E79E0, 64);
            PAIR(0x01004008, (u32)(g_active_frame_buffers->vertices + D_800E79E0));
            PAIR(0x06000204, 0x406);
            SYNC();
            D_800E79E0 += 4;
        }
        if (!(panel->flags & 1)) {
            func_00058478(panel->field16, panel->field2C, panel->field30, panel->field34, panel->field38);
        }
        if (CALLBACK(panel, 8)) {
            SET_EDGE(left, panel->field2C, 320, 1);
            SET_EDGE(right, panel->field34, 320, -2);
            SET_EDGE(top, panel->field30, 240, 1);
            SET_EDGE(bottom, panel->field38, 240, -2);
            if (g_high_res_mode) { PANEL_SCISSOR(2); }
            else { PANEL_SCISSOR(1); }
            CALLBACK(panel, 8)(panel, 0);
            if (CALLBACK(panel, 0x10)) {
                CALLBACK(panel, 0x10)(panel, 1);
            }
            if (g_high_res_mode) { SCISSOR(0xA00780); }
            else { SCISSOR(0x4FC3BC); }
        }
    }
}
