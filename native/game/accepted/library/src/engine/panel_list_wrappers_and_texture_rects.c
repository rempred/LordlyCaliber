/*
 * Temporarily select a caller's panel list for setup, input and drawing.
 * Draw tiled images and textured rectangles for panels and map overlays.
 */
#include "common/bcopy.h"
#include "game/dialogue_inserts.h"
#include "game/stage_map_camera_pointer.h"
#include "game/stage_map_options.h"
#include "game/stage_map_resources.h"
#include "game/panel_display_list.h"
#include "game/panel_display_values.h"
#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/display_list_cursor.h"
#include "game/panel_constructor.h"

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
extern const CombatDrawCommand D_80186330[];
static Vtx49 D_8018F3A0[] = {
    { 0, 0, 0, 0, 0, 0, { 144, 144, 144, 255 } },
    { 0, 0, 0, 0, 0, 0, { 192, 192, 192, 255 } },
    { 0, 0, 0, 0, 0, 0, { 255, 255, 255, 255 } },
    { 0, 0, 0, 0, 0, 0, { 224, 224, 224, 255 } },
};

static CombatDrawCommand D_8018F3E0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xFC121824, 0xFF33FFFF },
    { 0xE3000F00, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3001001, 0x00008000 },
    { 0xE3001201, 0x00000000 },
};
CombatDrawCommand D_8018F440[] = {
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xE2001E01, 0x00000000 },
    { 0xDE000000, (u32)D_80186330 },
    { 0xD7000002, PANEL_TEXTURE_SCALE },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

u8 D_8018F480 = 0;
u8 D_8018F481 = 0;

static u8 sInsert0[20] = "\x82\x60\x82\x61\x82\x62\x82\x63\x82\x64\x82\x65\x82\x66\x82\x67";
static u8 sInsert1[20] = "\x82\x60\x82\x61\x82\x62\x82\x63\x82\x64\x82\x65\x82\x66\x82\x67";
static u8 sInsert2[8] = "\x82\x60\x82\x61\x82\x62";
static u8 sInsert3[12] = "\x82\x60\x82\x61\x82\x62\x82\x63";
static u8 sInsert4[12] = "\x82\x60\x82\x61\x82\x62\x82\x63\x82\x64";
static u8 sInsert5[16] = "\x82\x60\x82\x61\x82\x62\x82\x63\x82\x64\x82\x65";
static u8 sInsert6[16] = "\x82\x60\x82\x61\x82\x62\x82\x63\x82\x64\x82\x65\x82\x66";
static u8 sInsert7[20] = "\x82\x60\x82\x61\x82\x62\x82\x63\x82\x64\x82\x65\x82\x66\x82\x67";

u8 *D_8018F500 = sInsert0;
u8 *D_8018F504 = sInsert1;
u8 *D_8018F508 = sInsert2;
u8 *D_8018F50C = sInsert3;
u8 *D_8018F510 = sInsert4;
u8 *D_8018F514 = sInsert5;
u8 *D_8018F518 = sInsert6;
u8 *D_8018F51C = sInsert7;

u8 D_8018F520 = 255;
u8 D_8018F521 = 255;
u8 D_8018F522 = 255;
u8 D_8018F523 = 255;
u8 D_8018F524 = 255;
u8 D_8018F525 = 255;
u8 D_8018F526 = 255;
u8 D_8018F527 = 255;
u8 D_8018F528 = 255;
u8 D_8018F529 = 255;
u8 D_8018F52A = 255;
u8 D_8018F52B = 255;
u8 D_8018F52C = 255;
u8 D_8018F52D = 255;
u8 D_8018F52E = 255;
u8 D_8018F52F = 255;
u32 D_8018F530 = 0x10000;
u32 D_8018F534 = 0x10000;
u32 D_8018F538 = 0x10000;
u8 D_8018F53C = 0;
u8 D_8018F53D = 0;
u8 D_8018F53E = 0;
u8 D_8018F53F = 0;
u8 D_8018F540 = 0;
u16 D_8018F542 = 892;
u16 D_8018F544 = 944;
u16 D_8018F546 = 0;
s32 D_8018F548 = 160;
s32 D_8018F54C = 100;
u8 D_8018F550 = 128;
u8 D_8018F551 = 128;
u8 D_8018F552 = 255;
u8 D_8018F553 = 0;
u8 D_8018F554 = 0;
u8 D_8018F555 = 0;
u8 D_8018F556 = 255;
u8 D_8018F557 = 255;
u8 D_8018F558 = 255;
u8 D_8018F559 = 255;
u8 D_8018F55A = 255;
u8 D_8018F55B = 0;
u16 D_8018F55C = 0;
u16 D_8018F55E = 0;
s32 D_8018F560 = 0;
u8 D_8018F564 = 0;
u8 D_8018F565 = 0;
s32 D_8018F568 = 0;
u8 D_8018F56C = 0;
u8 D_8018F56D = 0;
float D_8018F570 = 30.0f;
float D_8018F574[] = { 74.755f };
float D_8018F578 = 0.0f;
float D_8018F57C = 0.0f;
float D_8018F580 = 0.0f;
float D_8018F584 = 40.0f;
float D_8018F588 = 70.0f;
CamF63 *D_8018F58C = 0;
s32 D_8018F590 = 0;
static u32 sCameraPadding[3] = { 0 };

/* Map lookup starts at the code byte of each nine-byte record. */
MapResourceEntry g_map_resources[] = {
    { 0, 0, 0, 40, { 36, 36 }, -1, 36, 0 },
    { 0, 1, 0, 9, { 5, 5 }, -1, 5, 1 },
    { 0, 2, 0, 7, { 3, 3 }, -1, 3, 2 },
    { 1, 1, 0, 6, { 2, 2 }, -1, 2, 3 },
    { 1, 2, 0, 13, { 9, 9 }, -1, 9, 4 },
    { 1, 3, 0, 5, { 1, 1 }, -1, 1, 5 },
    { 1, 4, 0, 8, { 4, 4 }, -1, 4, 6 },
    { 1, 5, 0, 12, { 8, 8 }, -1, 8, 7 },
    { 1, 6, 0, 11, { 7, 7 }, -1, 7, 8 },
    { 1, 7, 0, 10, { 6, 6 }, -1, 6, 9 },
    { 0, 0, 0, 0, { 0, 0 }, -1, 0, 0 },
    { 2, 1, 0, 6, { 2, 2 }, -1, 2, 10 },
    { 2, 2, 0, 13, { 9, 9 }, -1, 9, 11 },
    { 2, 3, 0, 23, { 19, 19 }, -1, 19, 12 },
    { 2, 4, 0, 21, { 17, 17 }, -1, 17, 13 },
    { 2, 5, 1, 22, { 18, 18 }, -1, 18, 14 },
    { 2, 5, 2, 22, { 18, 18 }, -1, 18, 15 },
    { 2, 6, 0, 24, { 20, 20 }, -1, 20, 16 },
    { 2, 7, 0, 25, { 21, 21 }, -1, 21, 17 },
    { 2, 8, 0, 27, { 23, 23 }, -1, 23, 18 },
    { 2, 9, 1, 39, { 35, 35 }, -1, 35, 19 },
    { 2, 9, 2, 39, { 35, 35 }, -1, 35, 20 },
    { 0, 0, 0, 0, { 0, 0 }, -1, 0, 0 },
    { 3, 1, 0, 11, { 7, 7 }, -1, 7, 21 },
    { 3, 2, 0, 14, { 10, 10 }, -1, 10, 22 },
    { 3, 3, 0, 16, { 12, 12 }, -1, 12, 23 },
    { 3, 4, 0, 18, { 14, 14 }, -1, 14, 24 },
    { 3, 5, 0, 30, { 26, 26 }, -1, 26, 25 },
    { 3, 6, 1, 19, { 15, 15 }, -1, 15, 26 },
    { 3, 6, 2, 19, { 15, 15 }, -1, 15, 27 },
    { 3, 7, 1, 20, { 16, 16 }, -1, 16, 28 },
    { 3, 8, 0, 17, { 13, 13 }, -1, 13, 30 },
    { 3, 9, 0, 17, { 13, 13 }, -1, 13, 31 },
    { 3, 10, 1, 15, { 11, 11 }, -1, 11, 32 },
    { 3, 7, 2, 20, { 16, 16 }, -1, 16, 29 },
    { 0, 0, 0, 0, { 0, 0 }, -1, 0, 0 },
    { 4, 1, 0, 14, { 10, 10 }, -1, 10, 33 },
    { 4, 2, 1, 36, { 32, 32 }, -1, 32, 34 },
    { 4, 2, 2, 36, { 32, 32 }, -1, 32, 35 },
    { 4, 3, 0, 44, { 40, 40 }, -1, 40, 36 },
    { 4, 4, 1, 34, { 30, 30 }, -1, 30, 37 },
    { 4, 5, 1, 32, { 28, 28 }, -1, 28, 39 },
    { 4, 6, 1, 35, { 31, 31 }, -1, 31, 41 },
    { 4, 7, 1, 29, { 25, 25 }, -1, 25, 43 },
    { 4, 8, 0, 28, { 24, 24 }, -1, 24, 45 },
    { 4, 9, 1, 33, { 29, 29 }, -1, 29, 47 },
    { 4, 9, 2, 33, { 29, 29 }, -1, 29, 48 },
    { 4, 10, 1, 42, { 38, 38 }, -1, 38, 49 },
    { 4, 10, 3, 42, { 38, 38 }, -1, 38, 51 },
    { 4, 11, 0, 31, { 27, 27 }, -1, 27, 53 },
    { 4, 12, 0, 26, { 22, 22 }, -1, 22, 54 },
    { 4, 13, 0, 43, { 39, 39 }, -1, 39, 55 },
    { 4, 14, 1, 27, { 23, 23 }, -1, 23, 56 },
    { 4, 14, 2, 27, { 23, 23 }, -1, 23, 56 },
    { 4, 14, 4, 41, { 37, 37 }, -1, 37, 56 },
    { 4, 4, 2, 34, { 30, 30 }, -1, 30, 38 },
    { 4, 5, 2, 32, { 28, 28 }, -1, 28, 40 },
    { 4, 6, 2, 35, { 31, 31 }, -1, 31, 42 },
    { 4, 7, 2, 29, { 25, 25 }, -1, 25, 44 },
    { 4, 15, 0, 37, { 33, 33 }, -1, 33, 58 },
    { 4, 10, 2, 42, { 38, 38 }, -1, 38, 50 },
    { 4, 10, 4, 42, { 38, 38 }, -1, 38, 52 },
    { 0, 0, 0, 0, { 0, 0 }, -1, 0, 0 },
    { 9, 1, 0, 38, { 34, 34 }, -1, 34, 59 },
    { 9, 2, 0, 38, { 34, 34 }, -1, 34, 60 },
    { 9, 3, 0, 38, { 34, 34 }, -1, 34, 61 },
    { 9, 4, 0, 38, { 34, 34 }, -1, 34, 62 },
    { 9, 8, 0, 4, { 0, 0 }, -1, 0, 61 },
    { 9, 9, 0, 37, { 33, 33 }, -1, 33, 62 },
};

MapKind D_8018F810[] = {
    { 38, 0.1f, 0x0004C022 }, { 38, 0.1f, 0x0004C022 },
    { 40, 0.1f, 0x00000002 }, { 41, 0.1f, 0x000001E0 },
    { 0, 0.1f, 0x0000340C }, { 1, 0.1f, 0x0000340C },
    { 2, 0.1f, 0x0000340C }, { 3, 0.1f, 0x0000B80C },
    { 4, 0.1f, 0x0000B80C }, { 5, 0.1f, 0x0000B80C },
    { 6, 0.1f, 0x0000340C }, { 7, 0.1f, 0x0000340C },
    { 8, 0.1f, 0x0000B80C }, { 9, 0.1f, 0x0000B80C },
    { 10, 0.1f, 0x0000B80C }, { 11, 0.1f, 0x0000340C },
    { 12, 0.1f, 0x0000340C }, { 13, 0.1f, 0x0000380C },
    { 14, 0.1f, 0x0021180C }, { 15, 0.1f, 0x0021180C },
    { 16, 0.1f, 0x0000340C }, { 17, 0.1f, 0x0000B80C },
    { 18, 0.1f, 0x0000B80C }, { 19, 0.1f, 0x0000B84C },
    { 20, 0.1f, 0x0000B84C }, { 21, 0.1f, 0x0000B80C },
    { 22, 0.1f, 0x0000340C }, { 23, 0.1f, 0x0000B80C },
    { 24, 0.1f, 0x0021180C }, { 25, 0.1f, 0x0021180C },
    { 26, 0.1f, 0x0021180C }, { 27, 0.1f, 0x0000340C },
    { 28, 0.1f, 0x0000340C }, { 29, 0.1f, 0x0000340C },
    { 30, 0.1f, 0x0000B80C }, { 31, 0.1f, 0x0020380C },
    { 32, 0.1f, 0x0000B80C }, { 33, 0.1f, 0x0000B80C },
    { 34, 0.1f, 0x0000B80C }, { 35, 0.1f, 0x0000340C },
    { 36, 0.1f, 0x0000B80C }, { 37, 0.1f, 0x0000380C },
    { 38, 0.1f, 0x0010005C }, { 39, 0.1f, 0x0010005C },
    { 40, 0.1f, 0x0010005C },
};

static u8 D_8018FA2C[68] = {
    42, 4, 5, 6, 7, 8, 9, 10, 11, 12, 254, 13,
    14, 254, 15, 254, 16, 17, 18, 254, 19, 20, 21, 22,
    23, 24, 25, 26, 27, 254, 28, 29, 254, 30, 31, 32,
    33, 34, 35, 36, 37, 38, 254, 39, 40, 41, 42, 43,
    44, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254,
    255, 0, 0, 0, 0, 0, 0, 0,
};

static CombatDrawCommand D_8018FA70[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xFC121824, 0xFF33FFFF },
    { 0xE3000C00, 0x00080000 },
    { 0xE2001E01, 0x00000000 },
    { 0xDE000000, (u32)D_80186330 },
    { 0xD7000002, PANEL_TEXTURE_SCALE },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
/* Three retail copies of 2^32 correct signed conversions of unsigned texel indices. */
extern const double D_80190C60;
extern const double D_80190C68;
extern const double D_80190C70;
float D_80196AF4;
float D_801977D0;
s32 D_801939C8;
s32 D_80197AF4;
extern u16 gCardMatrixCount;

void func_00051cc0(void);
void func_00051e10(void);
void func_00054d64(s32 a, u16 b, s16 c, s16 d, s16 e, s16 f);
int panel_list_update_input(void);
void func_000e48f0(void);
void func_000225d0(void *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void guMtxIdent(void *m);

void func_0004a038(void *v, s16 x0, s16 y0, s16 x1, s16 y1);

void func_00049a30(signed char *destination)
{
    D_8018F481 = 0;
    *destination = 0;
}

void func_00049a40(unsigned char *source)
{
    D_8018F481 = *source;
}

void func_00049a50(unsigned char *destination)
{
    *destination = D_8018F481;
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
    COMBAT_DRAW_PAIR(0xDA380007, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x08));
    COMBAT_DRAW_PAIR(0xDA380005, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x48));
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x88));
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
    D_801939C8 = left;
    D_80197AF4 = top;
    D_80196AF4 = (float) ((right - left) + 1) / (float) width;
    D_801977D0 = (float) ((bottom - top) + 1) / (float) height;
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
    COMBAT_DRAW_PAIR(0xDA380007, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x08));
    COMBAT_DRAW_PAIR(0xDA380005, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x48));
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x88));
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
    func_000e48f0();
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
    COMBAT_DRAW_PAIR(0xDA380007, (u32)&g_active_frame_buffers->matrix_slots[gCardMatrixCount++] - PANEL_KSEG0_BASE);
    guMtxIdent(&g_active_frame_buffers->matrix_slots[gCardMatrixCount]);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)&g_active_frame_buffers->matrix_slots[gCardMatrixCount++] - PANEL_KSEG0_BASE);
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
