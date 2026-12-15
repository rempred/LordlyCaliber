/*
 * Animate tutorial button prompts and rectangular highlights on panel 0x5100.
 * Select image pieces by input mask and move or fade the four script objects.
 */
#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/panel_constructor.h"
#include "game/panel_list_aliases.h"
#include "game/scenario_panel_rect.h"
#include "overlays/descriptor_18_layered_image.h"
#include "overlays/descriptor_18_script_records.h"

typedef struct { u8 b[0x76]; } ScriptObj;

typedef struct {
    u16 mask;
    s16 x, y, width, height;
    u8 image1, image2;
} ImagePiece;

typedef struct {
    u16 field00;
    u16 x, y;
    volatile u16 start_left, start_top, start_right, start_bottom;
    s16 end_left, end_top, end_right, end_bottom;
    u8 duration;
    u8 state, ticks, frame;
    u8 elapsed;
    u8 pad1B;
    s16 alpha, left, top, right, bottom;
} RectTransition;

typedef void (*ScriptBytesFn)(u8 *o);

typedef void (*ScriptObjFn)(ScriptObj *o);

static u8 *D_8022A260[34];
static ScriptObj D_8022A2E8[4];

extern u8 D_801936E0;

void func_001BA5E8(void);
static u32 s_80229EB0[13] = { 0 };
typedef void (*ScriptSetupFn)(void);
static ScriptSetupFn s_80229EE4 = func_001BA5E8;
static u32 s_80229EE8[6] = { 0 };

static ImagePiece D_80229F00[] = {
    { 0x8000, 42, 29, 8, 8, 4, 5 },
    { 0x4000, 36, 23, 8, 8, 6, 7 },
    { 0x0020, 3, 7, 16, 8, 10, 11 },
    { 0x0010, 44, 7, 16, 8, 8, 9 },
    { 0x1000, 28, 26, 8, 8, 22, 23 },
    { 0x0800, 9, 15, 16, 16, 14, 15 },
    { 0x0200, 4, 20, 16, 16, 20, 21 },
    { 0x0100, 12, 20, 16, 16, 18, 19 },
    { 0x0400, 9, 23, 16, 16, 16, 17 },
    { 0x0008, 48, 14, 8, 8, 12, 13 },
    { 0x0002, 43, 19, 8, 8, 12, 13 },
    { 0x0001, 53, 19, 8, 8, 12, 13 },
    { 0x0004, 48, 24, 8, 8, 12, 13 },
};
static u8 D_80229F9C[] = { 10, 30, 50, 0 };
static u8 D_80229FA0[] = { 24, 25, 26, 27 };

extern CombatDrawCommand *gTitleCardDisplayListCursor;

void bzero(void *p, s32 size);
void *resource_free(void *p);
unsigned int resource_read_header_size(unsigned int id);
void *resource_dma_read(void *dst, unsigned int id);

#define IMAGE_MAX(a, b) ((a) > (b) ? (a) : (b))

#define IMAGE_MIN(a, b) ((a) < (b) ? (a) : (b))

#define TILE_LAST_WORD(w, h) IMAGE_MIN(((((w) * (h) + 1) >> 1) - 1), 2047)

#define TILE_WORDS_PER_LINE(w) IMAGE_MAX(1, (w) / 8)

#define TILE_DXT(w) ((2047 + TILE_WORDS_PER_LINE(w)) / TILE_WORDS_PER_LINE(w))

#define READ_AXIS_SPAN(delta, target, origin, start, end) do { \
    (delta) = *(end) - *(start); \
    { s32 bits = (u16)*(end); (target) = (s16)bits; } \
    { s32 bits = (u16)*(start); (origin) = (s16)bits; } \
} while (0)

u8 *func_001BBFB0(s32 i) {
    ScriptObj *o = &D_8022A2E8[i];
    bzero(o, sizeof(ScriptObj));
    return o->b;
}

u8 *func_001BBFFC(s32 i) {
    return D_8022A2E8[i].b;
}

void func_001BC020(LayeredImage *record) {
    s32 left, top;
    s32 row;
    u32 slot, piece_index;
    if (D_801936E0 == 2) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFF97FF, 0xFF2CFE7F);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022A260[0]);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, -0x80);
        left = record->x - 36;
        top = record->y - 36;
        for (row = 0; row < 72; row += 24) {
            COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8022A260[1] + row * 40));
            COMBAT_DRAW_PAIR(0xF5500000, 0x07014070);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x071DF19A);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5400A00, 0x14070);
            COMBAT_DRAW_PAIR(0xF2000000, 0x13C05C);
            PANEL_RECT(left, top + row, left + 72, top + row + 24, 0, 0);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022A260[2]);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    left = record->x - 32;
    top = record->y - 32;
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022A260[3]);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07094260);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5481000, 0x94260);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC07C);
    PANEL_RECT(left, top, left + 64, top + 32, 0, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8022A260[3] + 0x800));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07094260);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5481000, 0x94260);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC07C);
    PANEL_RECT(left, top + 32, left + 64, top + 64, 0, 0);
    for (slot = 0; slot < 16; slot++) {
        u8 *image;
        if (!record->slots[slot].mask) continue;
        for (piece_index = 0; piece_index < 13; piece_index++)
            if (record->slots[slot].mask & D_80229F00[piece_index].mask) break;
        if (piece_index >= 13) for (;;) {}
        image = 0;
        switch (record->slots[slot].frame) {
        case 1: image = D_8022A260[D_80229F00[piece_index].image1]; break;
        case 2: image = D_8022A260[D_80229F00[piece_index].image2]; break;
        }
        if (image) {
            COMBAT_DRAW_PAIR(0xFD500000, (u32)image);
            COMBAT_DRAW_PAIR(0xF5500000, 0x07094250);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 |
                COMBAT_DRAW_FIELD(TILE_LAST_WORD(D_80229F00[piece_index].width, D_80229F00[piece_index].height), 12, 12) |
                COMBAT_DRAW_FIELD(TILE_DXT(D_80229F00[piece_index].width), 0, 12));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480000 | ((((D_80229F00[piece_index].width + 7) >> 3) & 0x1FF) << 9), 0x94250);
            COMBAT_DRAW_PAIR(0xF2000000, (((D_80229F00[piece_index].width - 1) * 4 & 0xFFF) << 12) |
                                         ((D_80229F00[piece_index].height - 1) * 4 & 0xFFF));
            PANEL_RECT(left + D_80229F00[piece_index].x, top + D_80229F00[piece_index].y, left + D_80229F00[piece_index].x + D_80229F00[piece_index].width, top + D_80229F00[piece_index].y + D_80229F00[piece_index].height, 0, 0);
        }
    }
    left = record->x - 21;
    top = record->y + 16;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_8022A260[32] + record->frame * 32));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022A260[33]);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07090260);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x070BF2AB);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400600, 0x90260);
    COMBAT_DRAW_PAIR(0xF2000000, 0xBC03C);
    PANEL_RECT(left, top, left + 40, top + 16, 0, 0);
}

static __inline__ void move_axis(s32 delta, s32 end, s32 start, LayeredImage *record, s16 *out) {
    if ((u32)(delta + 1) >= 3) {
        *out = start + delta * record->elapsed / record->duration;
    } else {
        *out = end;
    }
}

static __inline__ void interpolate_axis(s16 *out, const s16 *start, const s16 *end,
                                        LayeredImage *record) {
    s32 delta;
    s16 origin, target;
    READ_AXIS_SPAN(delta, target, origin, start, end);
    move_axis(delta, target, origin, record, out);
}

void func_001BD13C(LayeredImage *record) {
    u8 delay = D_80229F9C[record->phase];
    u32 index;
    if (++record->ticks <= delay) {
        record->frame = 0;
    } else if (record->ticks >= delay + 17) {
        record->ticks = 0;
        record->frame = 0;
        if (++record->phase >= 3) record->phase = 0;
    } else {
        record->frame = record->ticks - delay;
    }
    for (index = 0; index < 16; index++) {
        if (record->slots[index].mask) {
            if (record->slots[index].ticks < 8) record->slots[index].frame = 0;
            else if (record->slots[index].ticks < 12) record->slots[index].frame = 2;
            else if (record->slots[index].ticks < 14) record->slots[index].frame = 1;
            if (++record->slots[index].ticks >= 16) {
                if (record->slots[index].repeat) record->slots[index].ticks = 0;
                else record->slots[index].mask = 0;
            }
        }
    }
    if (record->elapsed < record->duration) {
        interpolate_axis(&record->x, &record->start_x, &record->target_x, record);
        interpolate_axis(&record->y, &record->start_y, &record->target_y, record);
        record->elapsed++;
        record->start_x = record->x;
        record->start_y = record->y;
    } else {
        record->x = record->target_x;
        record->y = record->target_y;
    }
}

void func_001BD378(u8 *record, u16 mask, u8 repeat) {
    u16 bit = 1;
    u32 i;
    u8 *entry;
    while (mask != 0) {
        if (mask & bit) {
            for (i = 0; i < 16; i++) {
                if (((LayeredImage *)record)->slots[i].mask & bit) {
                    break;
                }
            }
            if (i >= 16) {
                for (i = 0; i < 16; i++) {
                    if (((LayeredImage *)record)->slots[i].mask == 0) {
                        break;
                    }
                }
                if (i >= 16) {
                    for (;;);
                }
            }
            mask ^= bit;
            entry = record + i * 6;
            *(u16 *)(entry + 0x12) = bit;
            entry[0x14] = 0;
            entry[0x15] = 0;
            entry[0x16] = repeat;
        }
        bit <<= 1;
    }
}

void func_001BD430(u8 *record, u16 mask) {
    u16 bit = 1;
    u32 i;
    u8 *entry;
    while (mask != 0) {
        if (mask & bit) {
            for (i = 0; i < 16; i++) {
                if (((LayeredImage *)record)->slots[i].mask & bit) {
                    break;
                }
            }
            if (i < 16) {
                mask ^= bit;
                entry = record + i * 6;
                *(u16 *)(entry + 0x12) = 0;
                entry[0x14] = 0;
                entry[0x15] = 0;
                entry[0x16] = 0;
            }
        }
        bit <<= 1;
    }
}

#define CORNER_PAIR(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}
#define CORNER_POS(pixel) ((u32)IMAGE_MAX((s16)((pixel) * 4), 0) & 0xFFF)
#define CORNER_OFFSET(pixel) IMAGE_MIN(((s16)((pixel) * 4) * 1024) >> 7, 0)

static void func_001BD4B0(s32 piece, s32 x, s32 y) {
    CORNER_PAIR(0xFD500000, (u32)D_8022A260[piece]);
    CORNER_PAIR(0xF5500000, 0x07090240);
    CORNER_PAIR(0xE6000000, 0);
    CORNER_PAIR(0xF3000000, 0x0703F800);
    CORNER_PAIR(0xE7000000, 0);
    CORNER_PAIR(0xF5400200, 0x00090240);
    CORNER_PAIR(0xF2000000, 0x0003C03C);
    CORNER_PAIR(0xE7000000, 0);
    CORNER_PAIR(0xE4000000 | (CORNER_POS(x + 16) << 12) | CORNER_POS(y + 16),
                (CORNER_POS(x) << 12) | CORNER_POS(y));
    CORNER_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD((s16)(x * 4) < 0 ? -CORNER_OFFSET(x) : 0, 16, 16) |
                COMBAT_DRAW_FIELD(y * 4 < 0 ? -CORNER_OFFSET(y) : 0, 0, 16));
    CORNER_PAIR(0xF1000000, 0x04000400);
    CORNER_PAIR(0xE7000000, 0);
}

void func_001BD6FC(u8 *record) {
    RectTransition *rect = (RectTransition *)record;

    CORNER_PAIR(0xFCFF97FF, 0xFF2CFE7F);
    CORNER_PAIR(0xE3001001, 0x8000);
    CORNER_PAIR(0xFD100000, (u32)D_8022A260[D_80229FA0[rect->frame]]);
    CORNER_PAIR(0xE8000000, 0);
    CORNER_PAIR(0xF5000100, 0x07000000);
    CORNER_PAIR(0xE6000000, 0);
    CORNER_PAIR(0xF0000000, 0x0703C000);
    CORNER_PAIR(0xE7000000, 0);
    CORNER_PAIR(0xFA000000, 0xFFFFFF00 | (u8)rect->alpha);
    func_001BD4B0(0x1C, rect->left, rect->top);
    func_001BD4B0(0x1D, rect->right - 16, rect->top);
    func_001BD4B0(0x1E, rect->left, rect->bottom - 16);
    func_001BD4B0(0x1F, rect->right - 16, rect->bottom - 16);
}

#undef CORNER_PAIR
#undef CORNER_POS
#undef CORNER_OFFSET

static __inline__ s32 edge_step(u16 start, s16 end, u8 tick, u8 duration) {
    return (end - (s16)start) * tick / duration;
}

void func_001BD89C(RectTransition *rect) {
    switch (rect->state) {
    case 0: {
        s32 alpha;
        u8 next_tick;
        {
            u16 start = rect->start_left;
            s32 step = edge_step(start, rect->end_left, rect->elapsed, rect->duration);
            rect->left = rect->x + start + step;
        }
        {
            u16 start = rect->start_top;
            s32 step = edge_step(start, rect->end_top, rect->elapsed, rect->duration);
            rect->top = rect->y + start + step;
        }
        {
            u16 start = rect->start_right;
            s32 step = edge_step(start, rect->end_right, rect->elapsed, rect->duration);
            rect->right = rect->x + start + step;
        }
        alpha = rect->elapsed * 255 / rect->duration;
        rect->alpha = alpha;
        {
            u16 start = rect->start_bottom;
            s32 step = edge_step(start, rect->end_bottom, rect->elapsed, rect->duration);
            rect->bottom = rect->y + start + step;
        }
        next_tick = ++rect->elapsed;
        if (next_tick > rect->duration) {
            rect->elapsed = 0;
            rect->state = 1;
        }
        break;
    }
    case 1:
        if (++rect->elapsed >= 5) {
            rect->elapsed = 0;
            rect->state = 2;
        }
        break;
    case 2: {
        s32 fade = 16;
        s32 alpha = 255 + rect->elapsed * -255 / fade;
        u8 next_tick;
        rect->alpha = alpha;
        next_tick = ++rect->elapsed;
        if (fade < next_tick) rect->state = 3;
        break;
    }
    case 3:
        rect->elapsed = 0;
        rect->state = 0;
        break;
    }
    if (++rect->ticks & 1) {
        rect->frame = (rect->frame + 1) & 3;
    }
}

void func_001BDB98(void) {
    bzero(D_8022A2E8, 4 * sizeof(ScriptObj));
}

static ScriptBytesFn D_80229FA4[] = {
    0, (ScriptBytesFn)func_001BC020, func_001BD6FC, 0, 0,
};

static const CombatDrawCommand D_80229FB8[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE200001C, 0x00504240 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3001201, 0x00000000 },
    { 0xE2001E01, 0x00000001 },
    { 0xD7000002, 0x80008000 },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static const ScriptObjFn D_8022A020[] = {
    0, (ScriptObjFn)func_001BD13C, (ScriptObjFn)func_001BD89C, 0,
};

extern const CombatDrawCommand D_80186BD0[];
const CombatDrawCommand D_8022A030[] = {
    { 0xDE000000, (u32)D_80186BD0 },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xE3001001, 0x00008000 },
    { 0xDF000000, 0x00000000 },
};
const CombatDrawCommand D_8022A068[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE200001C, 0x00504240 },
    { 0xFCFF97FF, 0xFF2CFE7F },
    { 0xDF000000, 0x00000000 },
};
static const char s_yes[] = "Yes";
static const char s_no[4] = "No";
const char *const D_8022A090[] = { s_yes, s_no };
const u8 D_8022A098 = 129;
const u8 D_8022A099 = 151;
static const u16 s_8022A09A = 0;
const u8 D_8022A09C = 130;
const u8 D_8022A09D = 118;
static const u16 s_8022A09E = 0;
const u8 D_8022A0A0 = 129;
const u8 D_8022A0A1 = 143;
static const u16 s_8022A0A2 = 0;
const u8 D_8022A0A4 = '{';
static const u8 s_8022A0A5 = 0;
static const u16 s_8022A0A6 = 0;
const u8 D_8022A0A8 = '}';
static const u32 s_8022A0AC = 0;
const CombatDrawCommand D_8022A0B0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE3001001, 0x00008000 },
    { 0xDF000000, 0x00000000 },
};
const CombatDrawCommand D_8022A0D0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE200001C, 0x00504240 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3001201, 0x00000000 },
    { 0xE2001E01, 0x00000001 },
    { 0xD7000002, 0x80008000 },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFDF6FB },
    { 0xDF000000, 0x00000000 },
};

void func_001BDBBC(Panel *panel, s32 index) {
    CombatDrawCommand *g;
    s32 i;
    ScriptBytesFn fn;
    g = gTitleCardDisplayListCursor++;
    g->first = 0xDE000000;
    g->second = (u32)D_80229FB8;
    for (i = 0; i < 4; i++) {
        fn = D_80229FA4[D_8022A2E8[i].b[0]];
        if (fn != ((void *)0)) {
            fn(D_8022A2E8[i].b);
        }
    }
}

void func_001BDC6C(void) {
    s32 i;
    ScriptObjFn fn;
    for (i = 0; i < 4; i++) {
        if (D_8022A2E8[i].b[0] != 0) {
            fn = D_8022A020[D_8022A2E8[i].b[0]];
            if (fn != ((void *)0)) {
                fn(&D_8022A2E8[i]);
            }
        }
    }
}

void func_001BDCF8(void) {
    void *o = panel_find_by_id(0x5100);
    s32 i;
    s32 n;
    if (o != ((void *)0)) {
        panel_destroy(o);
    }
    n = 34;
    for (i = 0; i < n; i++) {
        if (D_8022A260[i] != ((void *)0)) {
            resource_free(D_8022A260[i]);
            D_8022A260[i] = ((void *)0);
        }
    }
}

void func_001BDD70(void) {
    s32 n;
    s32 *tbl;
    s32 i;
    bzero(D_8022A260, 0x88);
    bzero(D_8022A2E8, 0x10);
    i = (s32)resource_read_header_size(0x21BFEDC);
    n = 34;
    if (i / 4 != n) {
        for (;;);
    }
    tbl = resource_dma_read(((void *)0), 0x21BFEDC);
    for (i = 0; i < n; i++) {
        D_8022A260[i] = resource_dma_read(((void *)0), tbl[i]);
    }
    resource_free(tbl);
    panel_create(0x5100, 0x13, func_001BDBBC, 0, 0, 0, 0);
}
