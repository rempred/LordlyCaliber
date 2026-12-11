#include "game/cutscene_panels.h"

typedef struct { u32 first, second; } PanelCommand;
typedef struct { u8 pad[0xC8]; u8 *image, *palette; } PanelSheet;
extern PanelCommand *g_display_list_cursor;
extern void func_00051a50(void *image, u16 width, u16 height, s32 cms, s32 cmt, s32 masks, s32 maskt);

#define PAIR(a,b) { PanelCommand *cmd = g_display_list_cursor++; cmd->first = (a); cmd->second = (b); }
#define SYNC() PAIR(0xE7000000, 0)
#define SHEET ((PanelSheet *)g_panel_list)
#define MAX_ZERO(x) ((x) > 0 ? (x) : 0)
#define MIN_ZERO(x) ((x) < 0 ? (x) : 0)
#define POS(n) ((u32)MAX_ZERO((s16)((u32)(n) << shift)) & 0xfff)
#define QUARTER(n) ((s32)((u32)(n) << shift))
#define STEP (1 << stepShift)
#define SAMPLE(n) (((s16)QUARTER(n) * (s16)STEP) >> 7)
#define CLIP(n) ((s16)STEP < 0 ? MAX_ZERO(SAMPLE(n)) : MIN_ZERO(SAMPLE(n)))
#define RECT(left,top,right,bottom,s) { \
    SYNC(); \
    PAIR(0xE4000000 | (POS(right)<<12) | POS(bottom), (POS(left)<<12) | POS(top)); \
    PAIR(0xE1000000, ((u32)((s) - ((s16)QUARTER(left) < 0 ? CLIP(left) : 0))<<16) | \
         (u16)(0 - (QUARTER(top) < 0 ? CLIP(top) : 0))); \
    PAIR(0xF1000000, ((u32)(u16)STEP << 16) | (u16)STEP); \
    SYNC(); \
}
static __inline__ void loadPalette(u8 *palette)
{
    PAIR(0xFD100000,(u32)palette);
    PAIR(0xE8000000,0);
    PAIR(0xF5000100,0x07000000);
    PAIR(0xE6000000,0);
    PAIR(0xF0000000,0x0703C000);
    SYNC();
}

void func_00057b2c(s32 left, s32 y, s32 right, s32 selected, s32 count)
{
    s32 shift = 2;
    s32 stepShift = 10;
    s32 spacing, index, offset, extent;
    SYNC();
    loadPalette(SHEET->palette + 0x1E0);
    PAIR(0xE3001001,0x8000);
    g_display_list_cursor->first = 0xD7000002;
    g_display_list_cursor->second = 0x80008000;
    g_display_list_cursor++;
    func_00051a50(SHEET->image + 0x14A0, 16, 12, 2, 0, 4, 0);
    RECT(left, y + 4, right - 1, y + 9, 12 * 32);
    RECT(right - 2, y + 4, right, y + 9, 9 * 32);
    spacing = (right - left - 5) / (count - 1);
    for (index = 0; index < count; index++) {
        offset = index * spacing + 2;
        RECT(left + offset, y + 10, left + offset + 2, y + 15, 7 * 32);
    }
    offset = selected * spacing;
    extent = offset + 6;
    RECT(left + offset, y, left + extent, y + 12, 0);
}
