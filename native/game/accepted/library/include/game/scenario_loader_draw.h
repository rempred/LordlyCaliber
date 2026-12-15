#ifndef OB64_SCENARIO_LOADER_DRAW_H
#define OB64_SCENARIO_LOADER_DRAW_H

#include "game/stage_map_options.h"
#include "game/army_records.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"
#include "game/icon_coordinate.h"

#define PANEL_ALPHA(panel, page) (((s16 *)((u8 *)(panel) + 0x18))[page])
#define PANEL_RECT(panel, n) (((s32 *)((u8 *)(panel) + 0x7C))[n])
#define XY_WORD(x, y) (COMBAT_DRAW_FIELD((x), 12, 12) | COMBAT_DRAW_FIELD((y), 0, 12))
#define CLIP_PIXEL(p) ((s16)((p) * 4) > 0 ? (s16)((p) * 4) : 0)
#define TEXTURE_ORIGIN(p) ((p) < 0 ? -(((p) * 6 < 0) ? (p) * 6 : 0) : 0)

extern u8 *D_801F36C0, *D_801F0B90, *D_801F0BCC;
extern u8 D_8021021C[][5];
void func_000523b4(s32 alpha);
void func_0004ef34(void *text, s32 x, s32 y);
void stage_map_draw_signed_digits(s32 x, s32 y, s32 number, s32 digits);
void stage_map_draw_movement_type(u8 value, s32 x, s32 y);
void stage_map_load_icon_texture(void *palette, void *image, u16 width, u16 height, u16 mode);
void stage_map_load_palette_16(u32 palette);
void stage_map_set_scissor(s32 x0, s32 y0, s32 x1, s32 y1);
void stage_map_load_digit_sheet(void);
void func_0012AE10(u8 *slots, u8 *legion, u8 formation);

#define DRAW_EMPTY_PANEL(panel, page, left, top) { \
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000); \
    COMBAT_DRAW_PAIR(0xE3001201, 0x2000); \
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000); \
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | ((PANEL_ALPHA(panel, page) > 80 ? 80 : PANEL_ALPHA(panel, page)) & 255)); \
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240); \
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF); \
    stage_map_load_palette_16((u32)(D_801F36C0 + 0x2C0)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F0B90 + 0x20E8)); \
    COMBAT_DRAW_PAIR(0xF5500000, 0x07040100); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x0735F156); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5400C00, 0x00040100); \
    COMBAT_DRAW_PAIR(0xF2000000, 0x0017C08C); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL((left) + 144), 12, 12)) | COMBAT_DRAW_FIELD(CLIP_PIXEL((top) + 54), 0, 12), \
                     XY_WORD(CLIP_PIXEL(left), CLIP_PIXEL(top))); \
    COMBAT_DRAW_PAIR(0xE1000000, COMBAT_DRAW_FIELD(TEXTURE_ORIGIN((s16)((left) * 4)), 16, 16) | \
                     COMBAT_DRAW_FIELD(((top) * 4 < 0 ? -(((s16)((top) * 4) * 6 < 0) ? (s16)((top) * 4) * 6 : 0) : 0), 0, 16)); \
    COMBAT_DRAW_PAIR(0xF1000000, 0x03000300); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

#endif
