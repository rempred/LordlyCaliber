#include "common/bcopy.h"
#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/display_list_cursor.h"
#include "game/panel_constructor.h"

typedef float f32;

typedef struct {
    s16 x, y, z;
    u16 flag;
    s16 s, t;
    u8 cn[4];
} Vtx49;

typedef struct {
    u8 pad_00[0xC8];
    u8 *image;
    u8 *palette;
} PanelTextures;

#define TEXTURES ((PanelTextures *)g_panel_list)
#define PANEL_VERTICES ((Vtx49 *)g_active_frame_buffers->slot4)

extern u16 D_800E79E0;
extern u8 D_8018F3E0[];
extern s32 D_8018F3A0;
/* Three retail copies of 2^32 correct signed conversions of unsigned texel indices. */
extern const double D_80190C60;
extern const double D_80190C68;
extern const double D_80190C70;
float D_80196AF4;
float D_801977D0;
s32 D_801939C8;
s32 D_80197AF4;
extern u8 D_8018FA70[];
extern u16 gCardMatrixCount;

void func_00051cc0(void);
void func_00051e10(void);
void func_00054d64(s32 a, u16 b, s16 c, s16 d, s16 e, s16 f);
int panel_list_update_input(void);
void D_80197B70(void);
void func_000225d0(void *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void guMtxIdent(void *m);

void func_0004a038(void *v, s16 x0, s16 y0, s16 x1, s16 y1);

void func_00049a30(signed char *destination)
{
    *(signed char *)0x8018F481 = 0;
    *destination = 0;
}

void func_00049a40(unsigned char *source)
{
    *(unsigned char *)0x8018F481 = *source;
}

void func_00049a50(unsigned char *destination)
{
    *destination = *(unsigned char *)0x8018F481;
}

void *func_00049a60(void *list) {
    void *old = g_panel_list;
    void *r;
    g_panel_list = list;
    func_00051cc0();
    r = g_panel_list;
    g_panel_list = old;
    return r;
}

void *func_00049aa0(void *list) {
    void *old = g_panel_list;
    void *r;
    g_panel_list = list;
    func_00051e10();
    r = g_panel_list;
    g_panel_list = old;
    return r;
}

void func_00049ae0(void *list, s32 a, u16 b, s16 c, s16 d, s16 e, s16 f) {
    void *old = g_panel_list;
    g_panel_list = list;
    func_00054d64(a, b, c, d, e, f);
    g_panel_list = old;
}

void func_00049b54(void *list, u16 a, u8 b, PanelCallback c, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2,
                              s16 x3, s16 y3) {
    PanelList *old = g_panel_list;
    g_panel_list = list;
    func_00051eb0(a, b, c, x0, y0, x1, y1, x2, y2, x3, y3);
    g_panel_list = old;
}

void func_00049c14(void *list) {
    void *old = g_panel_list;
    g_panel_list = list;
    panel_list_update_input();
    g_panel_list = old;
}

void func_00049c4c(void *list) {
    void *old = g_panel_list;
    g_panel_list = list;
    func_0005a0f4();
    g_panel_list = old;
}

void func_00049c84(void *list) {
    void *old = g_panel_list;
    g_panel_list = list;
    panel_list_draw();
    g_panel_list = old;
}

void func_00049cbc(s32 id, s16 x0, s16 y0, s16 x1, s16 y1) {
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8018F3E0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)TEXTURES->image);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07018060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0x00018060);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)TEXTURES->palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)g_panel_list + 0x80000008);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)g_panel_list + 0x80000048);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_panel_list + 0x80000088);
    func_0004a038(PANEL_VERTICES + D_800E79E0, x0, y0, x1, y1);
    {
        CombatDrawCommand *g = g_display_list_cursor++;
        g->first = 0x01004008;
        g->second = (u32)(PANEL_VERTICES + D_800E79E0);
        D_800E79E0 += 4;
    }
    COMBAT_DRAW_PAIR(0x06000204, 0x406);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0004a150(id, x0, y0, x1, y1);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_0004a038(void *buffer, s16 x0, s16 y0, s16 x1, s16 y1) {
    s16 width, height;
    s16 left, top, right, bottom;
    bcopy(&D_8018F3A0, buffer, 0x40);
    width = ((x1 - x0 > 0) ? x1 - x0 : x0 - x1) - 1;
    height = ((y1 - y0 > 0) ? y1 - y0 : y0 - y1) - 1;
    right = 0xA0 - x1;
    bottom = 0x78 - y1;
    height <<= 6;
    top = 0x78 - y0;
    left = 0xA0 - x0;
    ((Vtx49 *)buffer)[1].y = top;
    ((Vtx49 *)buffer)[2].y = top;
    ((Vtx49 *)buffer)[0].x = right;
    ((Vtx49 *)buffer)[0].y = bottom;
    ((Vtx49 *)buffer)[0].t = height;
    ((Vtx49 *)buffer)[1].x = right;
    ((Vtx49 *)buffer)[2].x = left;
    ((Vtx49 *)buffer)[2].s = width << 6;
    ((Vtx49 *)buffer)[3].x = left;
    ((Vtx49 *)buffer)[3].y = bottom;
    ((Vtx49 *)buffer)[3].s = width << 6;
    ((Vtx49 *)buffer)[3].t = height;
}

#define PANEL_EMIT COMBAT_DRAW_PAIR
#define PANEL_SYNC() PANEL_EMIT(0xE7000000, 0)
#define PANEL_LOAD_TILE(address, flags) { \
    PANEL_EMIT(0xFD500000, (u32)(address)); \
    PANEL_EMIT(0xF5500000, 0x07000000 | (flags)); \
    PANEL_EMIT(0xE6000000, 0); \
    PANEL_EMIT(0xF3000000, 0x0701F800); \
    PANEL_SYNC(); \
    PANEL_EMIT(0xF5400200, (flags)); \
    PANEL_EMIT(0xF2000000, 0x0003C01C); \
}
/* Screen coordinates use quarter pixels. The texture origin uses five fractional bits. */
#define QUARTER(pixel) ((s32)((u32)(pixel) * 4u))
/* Form the hardware field with the sign mask of the narrowed coordinate. */
#define CLIPPED(pixel) (((u32)QUARTER(pixel) & (u32)(~(s32)(s16)QUARTER(pixel) >> 31)) & 0xFFC)
#define NEGATIVE_TEX_OFFSET(pixel) ((s16)QUARTER(pixel) * 8 < 0 ? (s16)QUARTER(pixel) * 8 : 0)
/* Keep the opcode with the bottom edge when packing the lower-right corner. */
#define DRAW_RECT(left, top, right, bottom, start_s) { \
    PANEL_SYNC(); \
    PANEL_EMIT((CLIPPED(right) << 12) | ((0xE4000000 | CLIPPED(bottom)) & 0xFF000FFFu), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    PANEL_EMIT(0xE1000000, \
         ((u32)((start_s) - ((s16)QUARTER(left) < 0 ? NEGATIVE_TEX_OFFSET(left) : 0)) << 16) | \
         (u16)(QUARTER(top) < 0 ? -NEGATIVE_TEX_OFFSET(top) : 0)); \
    PANEL_EMIT(0xF1000000, 0x04000400); \
    PANEL_SYNC(); \
}

void func_0004a150(u16 id, s32 x0, s32 y0, s32 x1, s32 y1)
{
    u8 *image;
    u8 *palette;
    s32 style;

    switch (id) {
    case 1:
        image = TEXTURES->image + 0x900;
        palette = TEXTURES->palette + 0x40;
        style = 1;
        break;
    case 2:
        image = TEXTURES->image + 0xA00;
        palette = TEXTURES->palette + 0x60;
        style = 2;
        break;
    default:
        image = TEXTURES->image + 0x800;
        palette = TEXTURES->palette + 0x20;
        style = 1;
        break;
    }

    PANEL_SYNC();
    PANEL_EMIT(0xE200001C, 0x0F0A7008);
    PANEL_EMIT(0xFCFFFFFF, 0xFFFCF279);
    PANEL_EMIT(0xE3000C00, 0);
    PANEL_EMIT(0xFD100000, (u32)palette);
    PANEL_EMIT(0xE8000000, 0);
    PANEL_EMIT(0xF5000100, 0x07000000);
    PANEL_EMIT(0xE6000000, 0);
    PANEL_EMIT(0xF0000000, 0x0703C000);
    PANEL_SYNC();

    switch (style) {
    case 1:
        PANEL_LOAD_TILE(image, 0x8C240);
        DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 256);
        DRAW_RECT(x0 - 4u, y0 - 4u, x0 + 4u, y1, 256);
        PANEL_LOAD_TILE(image + 0x40, 0x8C240);
        DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y1, 256);
        PANEL_LOAD_TILE(image + 0xC0, 0x8C240);
        DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 256);
        PANEL_LOAD_TILE(image + 0x80, 0x8C240);
        DRAW_RECT(x1 - 4u, y1 - 4u, x1 + 4u, y1 + 4u, 256);
        break;
    case 2:
        PANEL_LOAD_TILE(image, 0xC000);
        DRAW_RECT(x0 - 4u, y0, x0 + 4u, y1, 0);
        DRAW_RECT(x1 - 4u, y0, x1 + 4u, y1, 256);
        PANEL_LOAD_TILE(image + 0x40, 0x240);
        DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 256);
        DRAW_RECT(x1 - 4u, y1 - 4u, x1 + 4u, y1 + 4u, 0);
        PANEL_LOAD_TILE(image + 0x80, 0x240);
        DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 256);
        DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y0 + 4u, 0);
        break;
    }
}

#undef TEXTURES
#undef PANEL_EMIT
#undef PANEL_SYNC
#undef PANEL_LOAD_TILE
#undef QUARTER
#undef CLIPPED
#undef NEGATIVE_TEX_OFFSET
#undef DRAW_RECT

#define EMIT(a, b) { \
    CombatDrawCommand *cmd = dl++; \
    cmd->first = (a); \
    cmd->second = (b); \
}
#define SYNC() EMIT(0xe7000000, 0)
#define POSITIVE(v) ((v) > 0.0f ? (v) : 0.0f)
#define LIMIT(v, m) ((v) < (m) ? (v) : (m))
#define U32_TO_FLOAT(value, correction) \
    ((float)((s32)(value) < 0 ? (double)(s32)(value) + (correction) : (double)(s32)(value)))
#define SCREEN(origin, end, extent, i) (((end) - (origin)) / U32_TO_FLOAT((extent) - 1, indexCorrection) * U32_TO_FLOAT(i, indexCorrection) + (origin))
#define TEXEL(coord, origin, end, extent) ((((coord) - (origin)) * U32_TO_FLOAT((extent) - 1, indexCorrection)) / ((end) - (origin)) + 0.125f)
#define PACK(op, x, y) ((op) | (((u32)(x) & 0xfff) << 12) | ((u32)(y) & 0xfff))
#define TEX_LEFT ((u32)texLeft)
#define TEX_TOP ((u32)texTop)
#define TEX_RIGHT LIMIT((u32)(texRight + 0.9999f), width - 1)
#define TEX_BOTTOM LIMIT((u32)(texBottom + 0.9999f), height - 1)
#define TILE_LINE(bytes) (((((bytes) + 7) >> 3) & 0x1ff) << 9)
#define FORMAT_WORD ((format & 7) << 21)
#define LOAD_TILE(imgSize, tileSize, imgWidth, rowBytes, xScale) { \
    EMIT(0xfd000000 | FORMAT_WORD | (imgSize) | (((imgWidth) - 1) & 0xfff), (u32)image); \
    EMIT(0xf5000000 | FORMAT_WORD | (imgSize) | TILE_LINE(rowBytes), 0x07080200); \
    EMIT(0xe6000000, 0); \
    EMIT(PACK(0xf4000000, TEX_LEFT * (xScale), TEX_TOP * 4), \
         PACK(0x07000000, TEX_RIGHT * (xScale), TEX_BOTTOM * 4)); \
    SYNC(); \
    EMIT(0xf5000000 | FORMAT_WORD | (tileSize) | TILE_LINE(rowBytes), 0x00080200); \
    EMIT(PACK(0xf2000000, TEX_LEFT * 4, TEX_TOP * 4), \
         PACK(0, TEX_RIGHT * 4, TEX_BOTTOM * 4)); \
}

void func_0004b7c0(CombatDrawCommand **cursor, const void *image, u32 format, u32 size,
                   u32 width, u32 height, u32 tileWidth, u32 tileHeight,
                   float left, float top, float right, float bottom)
{
    CombatDrawCommand *dl;
    u32 row, col;
    u32 colNumerator;
    double indexCorrection;
    s32 dsdx, dtdy;
    float x0, y0, x1, y1;
    float texLeft, texTop, texRight, texBottom;

    dsdx = (s32)(U32_TO_FLOAT(width - 1, D_80190C60) / (right - left) * 1024.0f + 0.5f);
    dtdy = (s32)(U32_TO_FLOAT(height - 1, D_80190C68) / (bottom - top) * 1024.0f + 0.5f);
    dl = *cursor;
    SYNC();
    for (row = 0; row < (height + tileHeight - 1) / tileHeight; row++) {
        colNumerator = width + tileWidth - 1;
        indexCorrection = D_80190C70;
        for (col = 0; col < colNumerator / tileWidth; col++) {
            x0 = POSITIVE(SCREEN(left, right, width, col * tileWidth));
            y0 = POSITIVE(SCREEN(top, bottom, height, row * tileHeight));
            x1 = LIMIT(SCREEN(left, right, width, (col + 1) * tileWidth), right);
            y1 = LIMIT(SCREEN(top, bottom, height, (row + 1) * tileHeight), bottom);
            texLeft = TEXEL(x0, left, right, width);
            texTop = TEXEL(y0, top, bottom, height);
            texRight = TEXEL(x1, left, right, width);
            texBottom = TEXEL(y1, top, bottom, height);
            /* Four-bit loads halve the image width and horizontal load coordinates. */
            if (size == 0) {
                LOAD_TILE(0x80000, 0, width >> 1, (TEX_RIGHT - TEX_LEFT + 1) >> 1, 2);
            } else {
                LOAD_TILE(0x100000, 0x100000, width, (TEX_RIGHT - TEX_LEFT + 1) * 2, 4);
            }
            SYNC();
            EMIT(PACK(0xe4000000, x1 * 4.0f, y1 * 4.0f), PACK(0, x0 * 4.0f, y0 * 4.0f));
            EMIT(0xe1000000, ((u32)(s32)(texLeft * 32.0f) << 16) | (u16)(s32)(texTop * 32.0f));
            EMIT(0xf1000000, ((u32)dsdx << 16) | (dtdy & 0xffff));
            SYNC();
        }
    }
    SYNC();
    *cursor = dl;
}

#undef EMIT
#undef SYNC
#undef POSITIVE
#undef LIMIT
#undef U32_TO_FLOAT
#undef SCREEN
#undef TEXEL
#undef PACK
#undef TEX_LEFT
#undef TEX_TOP
#undef TEX_RIGHT
#undef TEX_BOTTOM
#undef TILE_LINE
#undef FORMAT_WORD
#undef LOAD_TILE

void func_0004c7d4(int width, int height, int left, int top, int right, int bottom) {
    *(int *)0x801939C8 = left;
    *(int *)0x80197AF4 = top;
    *(float *)0x80196AF4 = (float) ((right - left) + 1) / (float) width;
    *(float *)0x801977D0 = (float) ((bottom - top) + 1) / (float) height;
}

void func_0004c848(s32 x0, s32 y0, s32 x1, s32 y1, s32 s0, s32 t0, s32 s1, s32 t1, s32 tile)
{
    s32 high_x;
    float scale_y;
    float scale_x;
    s32 offset_y;
    s32 width;
    s32 height;
    s32 offset_x;
    s32 right;
    s32 bottom;
    s32 left;
    s32 top;
    s32 s_start;
    s32 t_start;
    s32 left_pixel;
    s32 top_pixel;
    s32 s_span;
    s32 t_span;
    s32 clipped_bottom;
    u32 s_bits;
    s32 t_step;
    s32 s_step;
    s32 t_bits;
    s32 clipped_right;
    s32 tile_and_origin;
    CombatDrawCommand *step_command;
    CombatDrawCommand *rectangle;
    CombatDrawCommand *origin_command;
    CombatDrawCommand *sync;

    scale_x = D_80196AF4;
    scale_y = D_801977D0;
    offset_x = D_801939C8;
    left_pixel = (s32)(scale_x * (float)x0) + offset_x;
    left = left_pixel * 4;
    offset_y = D_80197AF4;
    top_pixel = (s32)(scale_y * (float)y0) + offset_y;
    top = top_pixel * 4;
    right = ((s32)(scale_x * (float)(x1 + 1)) + offset_x) * 4;
    bottom = ((s32)(scale_y * (float)(y1 + 1)) + offset_y) * 4;
    s_start = s0 * 32;
    t_start = t0 * 32;
    width = (right - left) >> 2;
    s_span = (s32)(((u32)s1 - (u32)s0 + 1U) << 10);
    if (width != 1) {
        s_step = (s_span / (width - 1)) - 1;
    } else {
        s_step = s_span - 1;
    }

    t_span = (s32)(((u32)t1 - (u32)t0 + 1U) << 10);
    height = (bottom - top) >> 2;
    if (height != 1) {
        t_step = (t_span / (height - 1)) - 1;
    } else {
        t_step = t_span - 1;
    }

    if ((right >= 0) & (bottom >= 0)) {
        if ((left < 1280) & (top < 960)) {
            clipped_right = right;
            /* The sync and rectangle share a packet base. */
            rectangle = g_display_list_cursor;
            g_display_list_cursor = rectangle + 1;
            rectangle[0].first = 0xE7000000;
            g_display_list_cursor = rectangle + 2;
            rectangle[0].second = 0;
            if (clipped_right > 1280) clipped_right = 1280;
            high_x = (clipped_right & 0xFFF) << 12;
            clipped_bottom = bottom;
            if (clipped_bottom > 960) clipped_bottom = 960;
            rectangle[1].first = (high_x | 0xE4000000) | (clipped_bottom & 0xFFF);
            tile_and_origin = (tile & 7) << 24;
            if (left >= 0) {
                tile_and_origin |= (left & 0xFFF) << 12;
            }
            rectangle[1].second = tile_and_origin;
            if (top >= 0) {
                rectangle[1].second = tile_and_origin | (top & 0xFFF);
            }
            /* Publish the texture commands through the ordered cursor alias. */
            origin_command = gTitleCardDisplayListCursor++;
            origin_command[0].first = 0xE1000000;
            if (left < 0) {
                s_bits = (u32)(s_start + ((-left * s_step) >> 7)) << 16;
            } else {
                s_bits = (u32)s_start << 16;
            }
            if (top < 0) {
                t_bits = (t_start + ((-top * t_step) >> 7)) & 0xFFFF;
            } else {
                t_bits = t_start & 0xFFFF;
            }
            ((volatile CombatDrawCommand *)origin_command)[0].second = s_bits | t_bits;
            step_command = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = step_command + 1;
            step_command[0].first = 0xF1000000;
            step_command[0].second = ((u32)s_step << 16) | (t_step & 0xFFFF);
            gTitleCardDisplayListCursor = step_command + 2;
            step_command[1].first = 0xE7000000;
            step_command[1].second = 0;
        }
    }

    sync = gTitleCardDisplayListCursor;
    gTitleCardDisplayListCursor = sync + 1;
    sync[0].first = 0xE7000000;
    sync[0].second = 0;
}

void func_0004cb6c(s32 x0, s32 y0, s32 x1, s32 y1, s32 s0, s32 t0, s32 tile)
{
    s32 high_x;
    float scale_y;
    float scale_x;
    s32 offset_y;
    s32 width;
    s32 height;
    s32 offset_x;
    s32 right;
    s32 bottom;
    s32 left;
    s32 top;
    s32 s_start;
    s32 t_start;
    s32 left_pixel;
    s32 top_pixel;
    s32 s_span;
    s32 t_span;
    s32 clipped_bottom;
    u32 s_bits;
    s32 t_step;
    s32 s_step;
    s32 t_bits;
    s32 clipped_right;
    s32 tile_and_origin;
    CombatDrawCommand *step_command;
    CombatDrawCommand *rectangle;
    CombatDrawCommand *origin_command;
    CombatDrawCommand *sync;

    scale_x = D_80196AF4;
    scale_y = D_801977D0;
    offset_x = D_801939C8;
    left_pixel = (s32)(scale_x * (float)x0) + offset_x;
    left = left_pixel * 4;
    offset_y = D_80197AF4;
    top_pixel = (s32)(scale_y * (float)y0) + offset_y;
    top = top_pixel * 4;
    right = ((s32)(scale_x * (float)(x1 + 1)) + offset_x) * 4;
    bottom = ((s32)(scale_y * (float)(y1 + 1)) + offset_y) * 4;
    s_span = (s32)(((u32)x1 - (u32)x0 + 1U) << 10);
    width = (right - left) >> 2;
    s_start = s0 * 32;
    t_start = t0 * 32;
    if (width != 1) {
        s_step = (s_span / (width - 1)) - 1;
    } else {
        s_step = s_span - 1;
    }

    t_span = (s32)(((u32)y1 - (u32)y0 + 1U) << 10);
    height = (bottom - top) >> 2;
    if (height != 1) {
        t_step = (t_span / (height - 1)) - 1;
    } else {
        t_step = t_span - 1;
    }

    if ((right >= 0) & (bottom >= 0)) {
        if ((left < 1280) & (top < 960)) {
            clipped_right = right;
            /* The sync and rectangle share a packet base. */
            rectangle = g_display_list_cursor;
            g_display_list_cursor = rectangle + 1;
            rectangle[0].first = 0xE7000000;
            g_display_list_cursor = rectangle + 2;
            rectangle[0].second = 0;
            if (clipped_right > 1280) clipped_right = 1280;
            high_x = (clipped_right & 0xFFF) << 12;
            clipped_bottom = bottom;
            if (clipped_bottom > 960) clipped_bottom = 960;
            rectangle[1].first = (high_x | 0xE4000000) | (clipped_bottom & 0xFFF);
            tile_and_origin = (tile & 7) << 24;
            if (left >= 0) {
                tile_and_origin |= (left & 0xFFF) << 12;
            }
            rectangle[1].second = tile_and_origin;
            if (top >= 0) {
                rectangle[1].second = tile_and_origin | (top & 0xFFF);
            }
            /* Publish the texture commands through the ordered cursor alias. */
            origin_command = gTitleCardDisplayListCursor++;
            origin_command[0].first = 0xE1000000;
            if (left < 0) {
                s_bits = (u32)(s_start + ((-left * s_step) >> 7)) << 16;
            } else {
                s_bits = (u32)s_start << 16;
            }
            if (top < 0) {
                t_bits = (t_start + ((-top * t_step) >> 7)) & 0xFFFF;
            } else {
                t_bits = t_start & 0xFFFF;
            }
            ((volatile CombatDrawCommand *)origin_command)[0].second = s_bits | t_bits;
            step_command = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = step_command + 1;
            step_command[0].first = 0xF1000000;
            step_command[0].second = ((u32)s_step << 16) | (t_step & 0xFFFF);
            gTitleCardDisplayListCursor = step_command + 2;
            step_command[1].first = 0xE7000000;
            step_command[1].second = 0;
        }
    }

    sync = gTitleCardDisplayListCursor;
    gTitleCardDisplayListCursor = sync + 1;
    sync[0].first = 0xE7000000;
    sync[0].second = 0;
}

void func_0004ce90(s32 x0, s32 y0, s32 x1, s32 y1, s32 s0, s32 t0, s32 unused, u8 *col) {
    Vtx49 *v;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;
    s32 sl;
    s32 sr;
    s32 tt;
    s32 tb;
    f32 sx = D_80196AF4;
    f32 sy = D_801977D0;
    s32 ox = D_801939C8;
    s32 oy = D_80197AF4;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8018FA70);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)g_panel_list + 0x80000008);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)g_panel_list + 0x80000048);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_panel_list + 0x80000088);
    v = PANEL_VERTICES + D_800E79E0;
    right = 0xA0 - ((s32)(sx * (x1 + 1)) + ox);
    top = 0x78 - ((s32)(sy * y0) + oy);
    sl = s0 * 64;
    tt = t0 * 64;
    sr = (s0 + x1 - x0) * 64;
    left = 0xA0 - ((s32)(sx * x0) + ox);
    tb = (t0 + y1 - y0) * 64;
    bottom = 0x78 - ((s32)(sy * (y1 + 1)) + oy);
    v[0].x = right;
    v[0].y = top;
    v[0].z = 0;
    v[0].flag = 0;
    v[0].s = sl;
    v[0].t = tt;
    v[0].cn[0] = col[4];
    v[0].cn[1] = col[5];
    v[0].cn[2] = col[6];
    v[0].cn[3] = col[7];
    v[1].x = left;
    v[1].y = top;
    v[1].z = 0;
    v[1].flag = 0;
    v[1].s = sr;
    v[1].t = tt;
    v[1].cn[0] = col[0];
    v[1].cn[1] = col[1];
    v[1].cn[2] = col[2];
    v[1].cn[3] = col[3];
    v[2].x = left;
    v[2].y = bottom;
    v[2].z = 0;
    v[2].flag = 0;
    v[2].s = sr;
    v[2].t = tb;
    v[2].cn[0] = col[12];
    v[2].cn[1] = col[13];
    v[2].cn[2] = col[14];
    v[2].cn[3] = col[15];
    v[3].x = right;
    v[3].y = bottom;
    v[3].z = 0;
    v[3].flag = 0;
    v[3].s = sl;
    v[3].t = tb;
    v[3].cn[0] = col[8];
    v[3].cn[1] = col[9];
    v[3].cn[2] = col[10];
    v[3].cn[3] = col[11];
    {
        CombatDrawCommand *g = g_display_list_cursor++;
        g->first = 0x01004008;
        g->second = (u32)(PANEL_VERTICES + D_800E79E0);
        D_800E79E0 += 4;
    }
    COMBAT_DRAW_PAIR(0x06000204, 0x406);
    D_80197B70();
}

void func_0004d1c0(s32 x0, s32 y0, s32 x1, s32 y1, s32 s0, s32 t0, s32 unused, u8 *col) {
    Vtx49 *v;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;
    s32 sl;
    s32 sr;
    s32 tt;
    s32 tb;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    left = (s32)(D_80196AF4 * x0) + D_801939C8;
    top = D_801977D0 * y0 + D_80197AF4;
    right = (s32)(D_80196AF4 * (x1 + 1)) + D_801939C8 - 1;
    bottom = D_801977D0 * (y1 + 1) + D_80197AF4 - 1.0f;
    func_000225d0(&g_active_frame_buffers->matrix_slots[gCardMatrixCount], 0.0f, 320.0f, 240.0f, 0.0f, -100.0f, 100.0f, 1.0f);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)&g_active_frame_buffers->matrix_slots[gCardMatrixCount++] - 0x80000000);
    guMtxIdent(&g_active_frame_buffers->matrix_slots[gCardMatrixCount]);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)&g_active_frame_buffers->matrix_slots[gCardMatrixCount++] - 0x80000000);
    v = PANEL_VERTICES + D_800E79E0;
    sl = s0 * 64;
    tt = t0 * 64;
    sr = (s0 + x1 - x0) * 64;
    tb = (t0 + y1 - y0) * 64;
    v[0].x = left;
    v[0].y = top;
    v[0].z = 0;
    v[0].flag = 0;
    v[0].s = sl;
    v[0].t = tt;
    v[0].cn[0] = col[0];
    v[0].cn[1] = col[1];
    v[0].cn[2] = col[2];
    v[0].cn[3] = col[3];
    v[1].x = right;
    v[1].y = top;
    v[1].z = 0;
    v[1].flag = 0;
    v[1].s = sr;
    v[1].t = tt;
    v[1].cn[0] = col[4];
    v[1].cn[1] = col[5];
    v[1].cn[2] = col[6];
    v[1].cn[3] = col[7];
    v[2].x = left;
    v[2].y = bottom;
    v[2].z = 0;
    v[2].flag = 0;
    v[2].s = sl;
    v[2].t = tb;
    v[2].cn[0] = col[12];
    v[2].cn[1] = col[13];
    v[2].cn[2] = col[14];
    v[2].cn[3] = col[15];
    v[3].x = right;
    v[3].y = bottom;
    v[3].z = 0;
    v[3].flag = 0;
    v[3].s = sr;
    v[3].t = tb;
    v[3].cn[0] = col[8];
    v[3].cn[1] = col[9];
    v[3].cn[2] = col[10];
    v[3].cn[3] = col[11];
    {
        CombatDrawCommand *g = g_display_list_cursor++;
        g->first = 0x01004008;
        g->second = (u32)(PANEL_VERTICES + D_800E79E0);
        D_800E79E0 += 4;
    }
    COMBAT_DRAW_PAIR(0x06000602, 0x406);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
