/*
 * Use panel_create and panel_destroy to manage the active panel list.
 * Draw titles, text rows, scroll markers and selection cursors with
 * PanelContent and the shared display lists.
 */
#include "common/types.h"
#include "game/panel_prompts.h"
#include "game/panel_display_values.h"
#include "game/boot_scene_record.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/panel_constructor.h"

typedef float f32;

typedef struct {
    u8 unk00[0x10];
    s32 w10;
    u8 unk14[4];
    s16 fade;
    u8 unk1A[0xC];
    u16 h26;
    s16 step;
    u8 unk2A[2];
    s32 from[4];
    s32 cur[4];
    s32 to[4];
} PanelWindowState;

typedef struct {
    u8 pad[0xC8];
    u8 *image;
    u8 *palette;
} PanelSheet;

extern u8 g_high_res_mode;
void func_0004ef34(void *text, s32 x, s32 y);
void func_0004f2ac(u8 *text, s32 x, s32 y);
void campaign_menu_init_scene(void);
void func_0006ca74(void);
void campaign_menu_draw_frame(u8 *frame);
void campaign_menu_release_resources(void);
void campaign_menu_init_story_start(void);
void func_0006d2f8(void);

typedef void (*PanelTextDraw)(u8 *, s32, s32);

PanelList *g_panel_list = 0;
char D_8018FDC4[32] = "Is the name %s@nacceptable?@\\";
char D_8018FDE4[44] = "Moving on to the next stage.@nProceed?@\\";
static u8 D_8018FE10[4] = "Yes";
static u8 D_8018FE14[4] = "No";
static PanelTextDraw D_8018FE18[] = { (PanelTextDraw)func_0004ef34, func_0004f2ac };
s16 D_8018FE20[2][4] = {
    { 1280, 960, 511, 0 },
    { 1280, 960, 511, 0 }
};

BootSceneRecord D_8018FE30 = {
    campaign_menu_init_scene, func_0006ca74,
    (BootSceneDraw)campaign_menu_draw_frame, campaign_menu_release_resources, 0x60000
};
BootSceneRecord D_8018FE44 = {
    campaign_menu_init_story_start, func_0006d2f8,
    0, 0, 0x20000
};
static u32 sCampaignScenePadding[2] = { 0 };

void *resource_alloc_mode1_wrapper(u32 size);
void guMtxIdent(void *m);
void *func_0002e240(unsigned int);
void func_000210c0(void *m, f32 xEye, f32 yEye, f32 zEye, f32 xAt, f32 yAt, f32 zAt, f32 xUp, f32 yUp, f32 zUp);
void func_000225d0(void *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void *resource_free(void *ptr);
void *resource_alloc(u32 bytes);
s32 panel_get_text_row_address(u8 *, s32);
void panel_copy_text_row_pairs(u8 *, s32, u8 *, u8);
void panel_draw_selection_cursor(s32 x, s32 y);
void panel_init_text_content(Panel *n, u32 a);

void func_00052ae8(Panel *w, PanelContent *o);
void func_00054164(void *w, u8 cur, u8 max, s32 x, s32 y0, s32 y1);
Panel *func_00055308(void);

static inline s16 panel_alpha(Panel *panel, s32 index)
{
    return *(s16 *)((u8 *)panel + 0x18 + index * 2);
}

#define SHEET ((PanelSheet *)g_panel_list)
#define SYNC() COMBAT_DRAW_PAIR(0xE7000000, 0)

#define TITLE_LAST_TEXEL(w, h) ((((w) * (h) + 3) >> 2) - 1)
#define TITLE_LINE_WORDS(w) (1 > ((w) / 16) ? 1 : ((w) / 16))
#define TITLE_TILE_FLAGS(tile, s, t, ms, mt) \
    (COMBAT_DRAW_FIELD(tile, 24, 3) | COMBAT_DRAW_FIELD(t, 18, 2) | COMBAT_DRAW_FIELD(mt, 14, 4) | \
     COMBAT_DRAW_FIELD(s, 8, 2) | COMBAT_DRAW_FIELD(ms, 4, 4))

void func_00051a50(void *timg, u16 width, u16 height, s32 cms, s32 cmt, s32 masks, s32 maskt) {
    COMBAT_DRAW_PAIR(0xFD500000, (u32)timg);
    COMBAT_DRAW_PAIR(0xF5500000, TITLE_TILE_FLAGS(7, cms, cmt, masks, maskt));
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 |
               COMBAT_DRAW_FIELD(TITLE_LAST_TEXEL(width, height) < 2047 ? TITLE_LAST_TEXEL(width, height) : 2047, 12, 12) |
               COMBAT_DRAW_FIELD(((1 << 11) + TITLE_LINE_WORDS(width) - 1) / TITLE_LINE_WORDS(width), 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400000 | COMBAT_DRAW_FIELD(((width >> 1) + 7) >> 3, 9, 9),
               TITLE_TILE_FLAGS(0, cms, cmt, masks, maskt));
    COMBAT_DRAW_PAIR(0xF2000000, COMBAT_DRAW_FIELD((width - 1) << 2, 12, 12) |
               COMBAT_DRAW_FIELD((height - 1) << 2, 0, 12));
}

inline void func_00051c48(void) {
    if (g_high_res_mode) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0xA00780);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    } else {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

void func_00051cc0(void) {
    PanelList *n;
    if (g_panel_list == 0) {
        n = resource_alloc_mode1_wrapper(0xD8);
        g_panel_list = n;
        n->count = 0;
        n->link04 = 0;
        SHEET->image = func_0002e240(0x01DFA632);
        SHEET->palette = func_0002e240(0x01DFB536);
        func_000225d0((u8 *)g_panel_list + 8, -160.0f, 160.0f, -120.0f, 120.0f, -10.0f, 100.0f, 1.0f);
        func_000210c0((u8 *)g_panel_list + 0x48, 0.0f, 0.0f, -10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        guMtxIdent((u8 *)g_panel_list + 0x88);
        g_panel_list->fieldD0 = 0;
        g_panel_list->fieldD2 = 0;
    }
}

void panel_destroy_all(void) {
    Panel *n = panel_list_get_tail();
    if (n != 0) {
        do {
            panel_destroy(n);
            n = panel_list_get_tail();
        } while (n != 0);
    }
}

void func_00051e10(void) {
    Panel *n;
    Panel *t;
    PanelList *h;
    if (g_panel_list == 0) {
        return;
    }
    n = g_panel_list->link04;
    while (n != 0) {
        t = n;
        if (n->content != 0) {
            resource_free(n->content);
        }
        n = n->link04;
        resource_free(t);
    }
    resource_free(SHEET->palette);
    resource_free(SHEET->image);
    h = g_panel_list;
    h->count = 0;
    h->link04 = 0;
    resource_free(h);
    g_panel_list = 0;
}

Panel *func_00051eb0(u16 kind, u8 b, PanelCallback fn, s16 x, s16 y, s16 w, s16 h, s16 x2, s16 y2, s16 w2, s16 h2) {
    Panel *n = panel_create(kind, b, fn, x, y, w, h);
    n->field18 = 0;
    n->field3C = x2;
    n->field40 = y2;
    n->field44 = w2;
    n->field48 = h2;
    n->field28 = 1;
    n->field26 = 0x8000;
    return n;
}

Panel *panel_create(u16 kind, u8 flags, PanelCallback callback,
                     s16 x0, s16 y0, s16 x1, s16 y1)
{
    PanelList *head;
    Panel *panel;
    Panel *previous;
    if (!g_panel_list) {
        return 0;
    }
    previous = 0;
    for (panel = g_panel_list->link04; panel; panel = panel->link04) {
        previous = panel;
    }
    panel = resource_alloc(sizeof(Panel));
    if (previous) {
        previous->link04 = panel;
    } else {
        g_panel_list->link04 = panel;
    }
    panel->link00 = previous;
    panel->link04 = 0;
    *(PanelCallback *)(panel->pad08) = callback;
    *(s32 *)(panel->pad08 + 4) = 0;
    *(s32 *)(panel->pad08 + 8) = 0;
    panel->flags = flags | 0x88;
    panel->field28 = 0;
    panel->field26 = 0;
    panel->field16 = kind;
    panel->field18 = 0xff;
    panel->field2C = panel->field4C = x0;
    panel->field30 = panel->field50 = y0;
    panel->field34 = panel->field54 = x1;
    panel->field38 = panel->field58 = y1;
    panel->vertices[0].field_04 = 0;
    panel->vertices[0].field_06 = 0;
    panel->vertices[0].field_0C[0] = 0xb5;
    panel->vertices[0].field_0C[1] = 0xb5;
    panel->vertices[0].field_0C[2] = 0xb5;
    panel->vertices[0].field_0C[3] = 0xff;
    panel->vertices[1].field_04 = 0;
    panel->vertices[1].field_06 = 0;
    panel->vertices[1].field_0C[0] = 0xd5;
    panel->vertices[1].field_0C[1] = 0xd5;
    panel->vertices[1].field_0C[2] = 0xd5;
    panel->vertices[1].field_0C[3] = 0xff;
    panel->vertices[2].field_04 = 0;
    panel->vertices[2].field_06 = 0;
    panel->vertices[2].field_0C[0] = 0xff;
    panel->vertices[2].field_0C[1] = 0xff;
    panel->vertices[2].field_0C[2] = 0xff;
    panel->vertices[2].field_0C[3] = 0xff;
    panel->vertices[3].field_04 = 0;
    panel->vertices[3].field_06 = 0;
    panel->vertices[3].field_0C[0] = 0xe0;
    panel->vertices[3].field_0C[1] = 0xe0;
    panel->vertices[3].field_0C[2] = 0xe0;
    panel->vertices[3].field_0C[3] = 0xff;
    panel_set_rect_vertices(panel, x0, y0, x1, y1);
    head = g_panel_list;
    panel->content = 0;
    *(void **)&panel->padD4[0xC] = 0;
    head->count++;
    return panel;
}

void func_0005214c(PanelWindowState *w, s32 a, s16 x0, s16 y0, s16 x1, s16 y1) {
    w->w10 = a;
    w->cur[0] = x0;
    w->cur[1] = y0;
    w->step = 3;
    w->h26 = 0x8000;
    w->cur[2] = x1;
    w->cur[3] = y1;
}

Panel *func_0005219c(Panel *w, s16 x0, s16 y0, s16 x1, s16 y1) {
    w->field2C = x0;
    w->field3C = x0;
    w->field30 = y0;
    w->field40 = y0;
    w->field34 = x1;
    w->field44 = x1;
    w->field18 = 0xFF;
    w->field28 = 0;
    w->field26 = 0x8004;
    w->field38 = y1;
    w->field48 = y1;
    return w;
}

void panel_destroy(Panel *n) {
    Panel *next;
    Panel *prev;
    if (n->content != 0) {
        resource_free(n->content);
    }
    next = n->link04;
    prev = n->link00;
    if (next != 0) {
        next->link00 = prev;
    }
    if (g_panel_list->link04 == n) {
        g_panel_list->link04 = next;
    } else {
        prev->link04 = n->link04;
    }
    g_panel_list->count--;
    if (n != 0) {
        resource_free(n);
    }
}

void func_00052284(Panel *w) {
    s32 cx;
    s32 cy;
    s32 c;
    s32 d0;
    s32 d1;
    s32 lo;
    s32 hi;
    cx = g_high_res_mode ? 320 : 160;
    cy = g_high_res_mode ? 240 : 120;
    if (w->field2C == w->field4C && w->field30 == w->field50 && w->field34 == w->field54 && w->field38 == w->field58) {
        c = cx;
        lo = w->field2C;
        hi = w->field34;
        d0 = lo - c;
        if (d0 < 0) {
            d0 = -d0;
        }
        d1 = hi - c;
        if (d1 < 0) {
            d1 = -d1;
        }
        if (d1 < d0) {
            w->field3C = w->field2C;
            w->field44 = w->field2C + 8;
        } else {
            w->field3C = w->field34 - 8;
            w->field44 = w->field34;
        }
        c = cy;
        lo = w->field30;
        hi = w->field38;
        d0 = lo - c;
        if (d0 < 0) {
            d0 = -d0;
        }
        d1 = hi - c;
        if (d1 < 0) {
            d1 = -d1;
        }
        if (d1 < d0) {
            w->field40 = w->field30;
            w->field48 = w->field30 + 8;
        } else {
            w->field40 = w->field38 - 8;
            w->field48 = w->field38;
        }
    } else {
        w->field3C = w->field4C;
        w->field40 = w->field50;
        w->field44 = w->field54;
        w->field48 = w->field58;
    }
    w->field28 = 2;
    w->field26 = 0x8000;
}

void func_000523b4(int a) {
    COMBAT_DRAW_PAIR(0xFA000000, a | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (a == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
}

#define POS(n) ((u32)(((s16)((n)*4) > 0) ? (s16)((n)*4) : 0) & 0xfff)
#define MIN_ZERO(x) ((x) < 0 ? (x) : 0)
#define CLIP(n) MIN_ZERO((s16)((n)*4) * 8)
#define SCISSOR(bounds) { SYNC(); COMBAT_DRAW_PAIR(0xED000000, bounds); SYNC(); }

static __inline__ void load_panel_palette(u8 *palette) {
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static __inline__ void drawScrollMarker(s32 left, s32 top, s32 right, s32 bottomEdge, u16 textureS)
{
    SYNC();
    COMBAT_DRAW_PAIR(0xE4000000 | (POS(right) << 12) | POS(bottomEdge - 5), (POS(left) << 12) | POS(top));
    COMBAT_DRAW_PAIR(0xE1000000, ((u32)(textureS - ((s16)(left * 4) < 0 ? CLIP(left) : 0)) << 16) |
          (u16)(0 - ((top * 4) < 0 ? CLIP(top) : 0)));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    SYNC();
}

void func_00052484(Panel *panel, s32 index)
{
    s32 alpha = panel_alpha(panel, index);
    s32 x, y, row;
    PanelContent *content;
    if (alpha == 0) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xFA000000, alpha | ~255);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 255) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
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
                    panel_copy_text_row_pairs((u8 *)panel, line, text, content->field5FD);
                } else if (row >= content->field5FC) {
                    text = content->pad500;
                    *text = 0;
                } else {
                    text = (u8 *)panel_get_text_row_address((u8 *)panel, line);
                }
            } else {
                text = (u8 *)panel_get_text_row_address((u8 *)panel, line);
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
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            load_panel_palette(SHEET->palette + 0xA0);
            COMBAT_DRAW_PAIR(0xD7000002, PANEL_TEXTURE_SCALE);
            COMBAT_DRAW_PAIR(0xFD500000, (u32)(SHEET->image + 0xB20));
            COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070FF200);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5400800, 0);
            COMBAT_DRAW_PAIR(0xF2000000, 0x000FC03C);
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

#define TITLE_POS(q) ((s16)(q) > 0 ? (s16)(q) : 0)
#define TITLE_SAMPLE(q, d) (((s16)(q) * (s16)(d)) >> 7)
#define TITLE_CLIP(q, d) ((s16)(d) < 0 ? \
    (TITLE_SAMPLE(q, d) > 0 ? TITLE_SAMPLE(q, d) : 0) : \
    (TITLE_SAMPLE(q, d) < 0 ? TITLE_SAMPLE(q, d) : 0))
#define TITLE_Q(p, shift) ((s32)((u32)(p) << (shift)))

/* The S test narrows the coordinate to a halfword, while T tests the whole word. */
#define TITLE_RECT(left, top, right, bottom, s, shift, step) { \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(TITLE_POS(TITLE_Q(right, shift)), 12, 12) | \
               COMBAT_DRAW_FIELD(TITLE_POS(TITLE_Q(bottom, shift)), 0, 12), \
               COMBAT_DRAW_FIELD(TITLE_POS(TITLE_Q(left, shift)), 12, 12) | \
               COMBAT_DRAW_FIELD(TITLE_POS(TITLE_Q(top, shift)), 0, 12)); \
    COMBAT_DRAW_PAIR(0xE1000000, \
               COMBAT_DRAW_FIELD(((s) << 5) - ((s16)TITLE_Q(left, shift) < 0 ? \
                   TITLE_CLIP(TITLE_Q(left, shift), 1 << (step)) : 0), 16, 16) | \
               COMBAT_DRAW_FIELD(TITLE_Q(top, shift) < 0 ? \
                   -TITLE_CLIP(TITLE_Q(top, shift), 1 << (step)) : 0, 0, 16)); \
    COMBAT_DRAW_PAIR(0xF1000000, COMBAT_DRAW_FIELD(1 << (step), 16, 16) | COMBAT_DRAW_FIELD(1 << (step), 0, 16)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

void func_00052ae8(Panel *w, PanelContent *o) {
    s32 step = 10;
    s32 shift = (g_high_res_mode ? 3 : 0) | 2;
    s32 x;
    s32 y;
    if (g_high_res_mode) {
        step = 9;
    }
    y = w->field30;
    x = w->field2C + 6;
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    func_00051c48();
    g_display_list_cursor->first = 0xD7000002;
    g_display_list_cursor->second = PANEL_TEXTURE_SCALE;
    g_display_list_cursor++;
    switch ((u32)o->key & 0xFFFF0000) {
        case 0x30000:
            load_panel_palette(SHEET->palette + 0xE0);
            func_00051a50(SHEET->image + 0xDA0, 48, 16, 0, 0, 0, 0);
            y -= 9;
            TITLE_RECT(x, y, x + 47, y + 16, 0, shift, step);
            break;
        case 0x40000:
            load_panel_palette(SHEET->palette + 0x100);
            func_00051a50(SHEET->image + 0xF20, 64, 16, 0, 0, 0, 0);
            y -= 9;
            TITLE_RECT(x, y, x + 63, y + 16, 0, shift, step);
            break;
        case 0x10000:
            load_panel_palette(SHEET->palette + 0x120);
            func_00051a50(SHEET->image + 0x1120, 48, 16, 0, 0, 0, 0);
            y -= 9;
            TITLE_RECT(x, y, x + 47, y + 16, 0, shift, step);
            break;
        case 0x20000:
            load_panel_palette(SHEET->palette + 0x140);
            func_00051a50(SHEET->image + 0x12A0, 48, 8, 0, 0, 0, 0);
            y -= 5;
            TITLE_RECT(x, y, x + 47, y + 8, 0, shift, step);
            break;
    }
}

#define SHORT_POS(n) ((u32)((s16)(n) > 0 ? (s16)(n) : 0) & 0xfff)
#define PRODUCT(n, d) (((s16)(n) * (s16)(d)) >> 7)
#define CLIP_COORD(n, d) ((s16)(d) < 0 ? \
    (PRODUCT(n, d) > 0 ? PRODUCT(n, d) : 0) : \
    (PRODUCT(n, d) < 0 ? PRODUCT(n, d) : 0))

#define SCREEN_COORD(n) ((s32)((u32)(n) << shift))
#define DELTA (1 << step)
#define DRAW_RECT(left, top, right, bottom, s, t) { \
    SYNC(); \
    COMBAT_DRAW_PAIR(0xe4000000 | (SHORT_POS(SCREEN_COORD(right)) << 12) | SHORT_POS(SCREEN_COORD(bottom)), \
                     (SHORT_POS(SCREEN_COORD(left)) << 12) | SHORT_POS(SCREEN_COORD(top))); \
    COMBAT_DRAW_PAIR(0xe1000000, ((u32)((s) - ((s16)SCREEN_COORD(left) < 0 ? CLIP_COORD(SCREEN_COORD(left), DELTA) : 0)) << 16) | \
                     (u16)((t) - (SCREEN_COORD(top) < 0 ? CLIP_COORD(SCREEN_COORD(top), DELTA) : 0))); \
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
    load_panel_palette(SHEET->palette + 0xc0);
    g_display_list_cursor->first = 0xd7000002;
    g_display_list_cursor->second = PANEL_TEXTURE_SCALE;
    g_display_list_cursor++;
    func_00051a50(SHEET->image + 0xd20, 16, 16, 0, 0, 0, 0);
    if (first != 0.0f) {
        DRAW_RECT(x, top, x + 7, top + 7, 0, 0);
    }
    if (first + span < last) {
        DRAW_RECT(x, bottom, x + 7, bottom + 7, 256, 0);
    }
    if (first == 0.0f || !(last < first + span)) {
        load_panel_palette(SHEET->palette + 0x180);
        DRAW_RECT(x - 1, thumbTop, x + 6, thumbBottom - 1, 0, 256);
        DRAW_RECT(x - 1, thumbBottom - 2, x + 6, thumbBottom, 256, 256);
    }
    SYNC();
}

void func_00054164(void *w, u8 cur, u8 max, s32 x, s32 y0, s32 y1) {
    s32 step = 10;
    s32 shift = (g_high_res_mode ? 3 : 0) | 2;
    if (g_high_res_mode) {
        step = 9;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    load_panel_palette(SHEET->palette + 0xC0);
    g_display_list_cursor->first = 0xD7000002;
    g_display_list_cursor->second = PANEL_TEXTURE_SCALE;
    g_display_list_cursor++;
    func_00051a50(SHEET->image + 0xD20, 16, 8, 0, 0, 0, 0);
    if ((u8)cur != 0) {
        TITLE_RECT(x, y0, x + 7, y0 + 7, 0, shift, step);
    }
    if ((u8)cur < (u8)max) {
        TITLE_RECT(x, y1, x + 7, y1 + 7, 8, shift, step);
    }
}

void func_0005470c(s32 x0, s32 y, s32 x1) {
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, PANEL_TEXTURE_SCALE);
    load_panel_palette(SHEET->palette + 0x200);
    func_00051a50(SHEET->image + 0x1500, 16, 32, 2, 0, 2, 0);
    TITLE_RECT(x0, y, x1, y + 10, 0, 2, 10);
}

void func_000549e8(Panel *n, s32 k) {
    s32 a = panel_alpha(n, k);
    s32 x;
    s32 y;
    s32 dy;
    if (a != 0) {
        x = n->field2C;
        y = n->field30;
        dy = (n->field22 & 1) * 14 + 4;
        COMBAT_DRAW_PAIR(0xFA000000, a | ~0xFF);
        COMBAT_DRAW_PAIR(0xE3000C00, 0);
        COMBAT_DRAW_PAIR(0xE3001201, 0);
        if (a == 0xFF) {
            COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
        } else {
            COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        }
        g_display_list_cursor->first = 0xFC119623;
        g_display_list_cursor->second = 0xFF2FFFFF;
        g_display_list_cursor++;
        D_8018FE18[g_high_res_mode](D_8018FE10, x + 0x15, y + 2);
        D_8018FE18[g_high_res_mode](D_8018FE14, x + 0x15, y + 0xE);
        panel_draw_selection_cursor(x + 1, y + dy);
    }
}

void func_00054b84(Panel *n, s32 k) {
    s32 a = panel_alpha(n, k);
    s32 x;
    s32 y;
    PanelContent *s;
    s32 dy;
    s32 i;
    if (a != 0) {
        x = n->field2C;
        y = n->field30;
        s = n->content;
        dy = (s8) n->field22 * s->field5F6 + 6;
        COMBAT_DRAW_PAIR(0xFA000000, a | ~0xFF);
        COMBAT_DRAW_PAIR(0xE3000C00, 0);
        COMBAT_DRAW_PAIR(0xE3001201, 0);
        if (a == 0xFF) {
            COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
        } else {
            COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        }
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
        for (i = 0; i < s->field5F4; i++) {
            if (s->field5F1 + i < s->field5F5) {
                D_8018FE18[g_high_res_mode]((u8 *)panel_get_text_row_address((u8 *)n, s->field5F1 + i), x + 0x18,
                                                             (y + 4) + i * s->field5F6);
            }
        }
        panel_draw_selection_cursor(x + 3, y + dy);
        func_00052ae8(n, s);
    }
}

void func_00054d64(s32 a, u16 kind, s16 x, s16 y, s16 w, s16 h) {
    Panel *n = panel_create(kind | 0x100, 0, func_00052484, x, y, w, h);
    n->field28 = 1;
    n->field18 = 0;
    n->field3C = x;
    n->field40 = y;
    n->field44 = w;
    n->field48 = h;
    n->field26 = 0x8000;
    panel_init_text_content(n, a);
}

void func_00054e24(s32 a, u16 kind, s16 x, s16 y, s16 w, s16 h, s16 x2, s16 y2, s16 w2, s16 h2) {
    Panel *n = panel_create(kind | 0x100, 0, func_00052484, x, y, w, h);
    n->field18 = 0;
    n->field3C = x2;
    n->field40 = y2;
    n->field44 = w2;
    n->field48 = h2;
    n->field28 = 1;
    n->field26 = 0x8000;
    panel_init_text_content(n, a);
}

Panel *func_00054f10(void *data, u16 kind, s16 x, s16 y, s16 w, s16 h, s16 x2, s16 y2, s16 w2, s16 h2) {
    Panel *n = panel_create(kind | 0x100, 0, func_00052484, x, y, w, h);
    n->field18 = 0;
    n->field3C = x2;
    n->field40 = y2;
    n->field44 = w2;
    n->field48 = h2;
    n->field28 = 1;
    n->field26 = 0x8000;
    *(void **)&n->padD4[0xC] = data;
    panel_init_text_content(n, 0x52057);
    return n;
}

static inline Panel *create_panel_box(u16 kind, PanelCallback fn, s16 x, s16 y, s16 w, s16 h, s16 x2, s16 y2, s16 w2, s16 h2) {
    Panel *n = panel_create(kind, 0, fn, x, y, w, h);
    n->field18 = 0;
    n->field3C = x2;
    n->field40 = y2;
    n->field44 = w2;
    n->field48 = h2;
    n->field28 = 1;
    n->field26 = 0x8000;
    return n;
}

void func_00055014(Panel *o) {
    s32 x = o->field44;
    s32 y = o->field48;
    s16 bottom = y + 0x10;
    Panel *n = create_panel_box(4, func_000549e8, x - 12, y - 8, x - 4, y + 8, x - 0x3E, y - 0x10, x - 4, bottom);
    n->field22 = o->field22;
    n->field23 = o->field22;
    n->field24 = 1;
    n->field25 = 2;
}

Panel *func_00055114(s32 a, u16 kind, s32 c, s32 d, s16 x, s16 y, s16 w, s16 h, s16 x2, s16 y2, s16 w2,
                              s16 h2) {
    Panel *n = create_panel_box(kind | 0x1000, func_00054b84, x, y, w, h, x2, y2, w2, h2);
    panel_init_text_content(n, a | 0x20000);
    n->field23 = c;
    n->field22 = c;
    n->field24 = d;
    return n;
}

Panel *panel_find_by_id(u16 id) {
    Panel *found = 0;
    Panel *n;
    for (n = g_panel_list->link04; n != 0; n = n->link04) {
        if (n->field16 == id) {
            found = n;
        }
    }
    return found;
}

Panel *func_0005526c(u16 id) {
    Panel *n;
    Panel *r = 0;
    for (n = g_panel_list->link04; n != 0; n = n->link04) {
        if (!(n->field16 & 0xFF00) && (n->field16 & 0xFF) == id) {
            r = n;
        } else if ((n->field16 & 0xFF00) == id) {
            r = n;
        }
    }
    return r;
}

static inline Panel *panel_list_tail(void) {
    Panel *n;
    if (g_panel_list == 0) {
        return 0;
    }
    n = g_panel_list->link04;
    if (n != 0 && n->link04 != 0) {
        do {
            n = n->link04;
        } while (n->link04 != 0);
    }
    return n;
}

Panel *panel_list_get_tail(void)
{
    return panel_list_tail();
}

Panel *func_00055308(void) {
    Panel *n;
    if (g_panel_list == 0) {
        return 0;
    }
    if (g_panel_list->link04 == 0) {
        return 0;
    }
    n = panel_list_tail();
    while (n != 0) {
        if (!(n->flags & 0x10)) {
            return n;
        }
        n = (n->link00 != g_panel_list->link04) ? n->link00 : 0;
    }
    return n;
}

/* The two viewport records precede their F3DEX2 command lists. */
static const u32 s_padding_80186308[2] = { 0 };
const s16 D_80186310[2][2][4] = {
    { { 640, 480, 511, 0 }, { 640, 480, 511, 0 } },
    { { 1280, 960, 511, 0 }, { 1280, 960, 511, 0 } },
};

const CombatDrawCommand D_80186330[] = {
    { 0xDC080008, (u32)&D_80186310[0] },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

const CombatDrawCommand D_80186358[] = {
    { 0xDC080008, (u32)&D_80186310[1] },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x00A00780 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

const CombatDrawCommand D_80186380[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC074, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC0EC, 0x00000078 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC164, 0x000000F0 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC1DC, 0x00000168 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC254, 0x000001E0 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC2CC, 0x00000258 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC344, 0x000002D0 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC3BC, 0x00000348 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC434, 0x000003C0 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC4AC, 0x00000438 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC524, 0x000004B0 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC59C, 0x00000528 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC614, 0x000005A0 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC68C, 0x00000618 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC704, 0x00000690 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xF69FC77C, 0x00000708 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

const CombatDrawCommand D_80186610[] = {
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00078, 0x00000000 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A000F0, 0x00000078 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00168, 0x000000F0 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A001E0, 0x00000168 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00258, 0x000001E0 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A002D0, 0x00000258 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00348, 0x000002D0 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A003C0, 0x00000348 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00438, 0x000003C0 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A004B0, 0x00000438 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00528, 0x000004B0 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A005A0, 0x00000528 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00618, 0x000005A0 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00690, 0x00000618 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00708, 0x00000690 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE4A00780, 0x00000708 },
    { 0xE1000000, 0x00000000 },
    { 0xF1000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE0000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

/* Each directional light has two color copies followed by its direction. */
static const u8 s_ambient[2][4] = { { 5, 5, 5, 0 }, { 5, 5, 5, 0 } };
static const struct { u8 color[4], copy[4]; s8 direction[3]; u8 pad[5]; } s_lights[] = {
    { { 100, 100, 0, 0 }, { 100, 100, 0, 0 }, { 32, 64, 32 }, { 0 } },
    { { 50, 50, 0, 0 }, { 50, 50, 0, 0 }, { 15, 30, 100 }, { 0 } },
};

const CombatDrawCommand D_801869C8[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDC080008, (u32)&D_80186310[0] },
    { 0xD9000000, 0x00000000 },
    { 0xD7000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xDB040004, 0x00000002 },
    { 0xDB04000C, 0x00000002 },
    { 0xDB040014, 0x0000FFFE },
    { 0xDB04001C, 0x0000FFFE },
    { 0xDB080000, 0x0500FC00 },
    { 0xDB020000, 0x00000030 },
    { 0xDC08060A, (u32)&s_lights[0] },
    { 0xDC08090A, (u32)&s_lights[1] },
    { 0xDC080C0A, (u32)s_ambient },
    { 0xE7000000, 0x00000000 },
    { 0xE3000800, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3001402, 0x00000C00 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xE3001700, 0x00000000 },
    { 0xE2001E01, 0x00000000 },
    { 0xE200001C, 0x0F0A4000 },
    { 0x00000000, 0x00000000 },
    { 0xE3001801, 0x00000000 },
    { 0xFB000000, 0x00000000 },
    { 0xFA000000, 0x00000000 },
    { 0xF9000000, 0x00000000 },
    { 0xF8000000, 0x00000000 },
    { 0xF7000000, 0x00000000 },
    { 0xEE000000, 0x00000000 },
    { 0xEC000000, 0x00000000 },
    { 0xEB000000, 0x00000000 },
    { 0xEA000000, 0x00000000 },
    { 0xF5100000, 0x00000000 },
    { 0xF5100000, 0x01000000 },
    { 0xF5100000, 0x02000000 },
    { 0xF5100000, 0x03000000 },
    { 0xF5100000, 0x04000000 },
    { 0xF5100000, 0x05000000 },
    { 0xF5100000, 0x06000000 },
    { 0xF5100000, 0x07000000 },
    { 0xF2000000, 0x00000000 },
    { 0xF2000000, 0x01000000 },
    { 0xF2000000, 0x02000000 },
    { 0xF2000000, 0x03000000 },
    { 0xF2000000, 0x04000000 },
    { 0xF2000000, 0x05000000 },
    { 0xF2000000, 0x06000000 },
    { 0xF2000000, 0x07000000 },
    { 0xDB020000, 0x00000030 },
    { 0xDC08060A, (u32)&s_lights[0] },
    { 0xDC08090A, (u32)&s_lights[1] },
    { 0xDC080C0A, (u32)s_ambient },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

const CombatDrawCommand D_80186BD0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xE3001201, 0x00000000 },
    { 0xF9000000, 0xFFFFFF01 },
    { 0xE2001E01, 0x00000001 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xF9000000, 0xFFFFFF01 },
    { 0xE3001700, 0x00000000 },
    { 0xE2001E01, 0x00000000 },
    { 0xE3001201, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE200001C, 0x00504240 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xE3001201, 0x00000000 },
    { 0xF9000000, 0xFFFFFF01 },
    { 0xE2001E01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

const CombatDrawCommand D_80186D90[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xE200001C, 0x0F0A4000 },
    { 0xE2001E01, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000405 },
    { 0xE200001C, 0x00552078 },
    { 0xFCFFFFFF, 0xFFFDF6FB },
    { 0xD7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00200405 },
    { 0xE200001C, 0x00552078 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xD7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

const CombatDrawCommand D_80186E70[] = {
    { 0xE7000000, 0x00000000 },
    { 0xFB000000, 0x00000000 },
    { 0xFA000000, 0x00000000 },
    { 0xF9000000, 0x00000000 },
    { 0xF8000000, 0x00000000 },
    { 0xF7000000, 0x00000000 },
    { 0xEE000000, 0x00000000 },
    { 0xEC000000, 0x00000000 },
    { 0xEB000000, 0x00000000 },
    { 0xEA000000, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xF5100000, 0x00000000 },
    { 0xF5100000, 0x01000000 },
    { 0xF5100000, 0x02000000 },
    { 0xF5100000, 0x03000000 },
    { 0xF5100000, 0x04000000 },
    { 0xF5100000, 0x05000000 },
    { 0xF5100000, 0x06000000 },
    { 0xF5100000, 0x07000000 },
    { 0xF2000000, 0x00000000 },
    { 0xF2000000, 0x01000000 },
    { 0xF2000000, 0x02000000 },
    { 0xF2000000, 0x03000000 },
    { 0xF2000000, 0x04000000 },
    { 0xF2000000, 0x05000000 },
    { 0xF2000000, 0x06000000 },
    { 0xF2000000, 0x07000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
