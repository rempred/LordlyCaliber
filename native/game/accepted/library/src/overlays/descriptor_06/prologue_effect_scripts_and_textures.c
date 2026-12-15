/*
 * Load the prologue images and run the effect scripts in ScriptSlot.
 * Dispatch sprite, ribbon, cursor and caption commands, advance their
 * transitions and emit textured geometry through func_000fcd70.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/ovl06_ribbon.h"
#include "game/ovl06_scene_calls.h"
#include "game/ovl06_texture.h"
#include "game/ovl06_transition.h"
#include "game/ovl06_tween.h"

typedef struct {
    s16 h0;
    u8 unk02[2];
    s32 w4;
    u8 unk08[4];
    s32 wC;
    u8 unk10[0x74];
    s32 x84;
    u8 x88;
    u8 x89;
    u8 x8A;
    u8 x8B;
} Widget3390;

typedef struct {
    float x[6], y[6];
    s32 count, percent, style, extended, shade;
    s16 step, color[4];
    u8 reserved4E[2];
} RibbonConfig;

typedef struct {
    u16 active, reserved02;
    struct Ovl06Texture *image;
    u8 reserved08[0x14];
    u16 color[4];
    u8 reserved24[0x10];
    s32 field34;
    u8 *buffers[2];
    s32 field40, field44;
    s32 field48;
} ScriptTween;

typedef struct {
    u16 active, reserved02;
    float x, y;
    s16 field0C, reserved0E, field10;
    u8 reserved12[0xA];
} ScriptSprite;

typedef float f32;

typedef struct {
    s32 t;
    f32 v;
} KeyFA5;

typedef struct Ovl06Texture {
    u16 header;
    union { u16 type; struct { u8 format, size; } fields; } encoding;
    u16 width, height;
    u8 pixels[1];
} Texture;

typedef struct {
    s16 x, y, z, flags, s, t;
    u8 r, g, b, alpha;
} Vertex;

typedef struct {
    void *reserved[2];
    u8 (*mtx)[0x40];
    void *reserved0C;
    Vertex *vertices;
} FrameBuffers;

typedef struct Anim0444 {
    u16 active;
    u8 pad02[2];
    s32 a;
    f32 x;
    f32 y;
    f32 f10;
    f32 f14;
    s16 f18;
    s16 f1A;
    u16 f1C[4];
    u8 pad24[8];
    u16 f2C[4];
    s32 f34;
    s32 f38;
    s32 f3C;
    s32 f40;
} Anim0444;

typedef struct {
    u16 state;
    u8 reserved02[2];
    s32 frame;
    f32 x, y, z, scale;
    s16 alpha, elapsed, duration, startAlpha, endAlpha;
    u8 reserved22[2];
} CursorAnimation;

typedef struct {
    Widget3390 widget;
    u8 reserved8C[0x190 - 0x8C];
    s32 field190, field194;
    u8 reserved198[4];
    void *images[18];
    CursorAnimation cursor;
    ScriptSlot slots[4];
    ScriptTween tweens[5];
    ScriptSprite sprites[4], animations[4], sparks[4];
    Ribbon *ribbons[3], *retired[3];
} ScriptScene;

static s16 D_801B436C[606];
extern u8 *const D_801B3E20;

static const RibbonConfig D_801B3E24[9] = {
    {
        { -103.0f, -86.0f, -80.0f, -30.0f, 0.0f, 0.0f },
        { -60.0f, -24.0f, 5.0f, 30.0f, 0.0f, 0.0f },
        4, 100, 4, 0, 1, 2, { 255, 10, 0, 168 }, { 0, 0 }
    },
    {
        { -97.0f, -102.0f, -100.0f, 0.0f, 0.0f, 0.0f },
        { -50.0f, -27.0f, -10.0f, 0.0f, 0.0f, 0.0f },
        3, 100, 1, 0, 1, 2, { 255, 10, 0, 168 }, { 0, 0 }
    },
    {
        { -65.0f, -62.0f, -64.0f, 0.0f, 0.0f, 0.0f },
        { 20.0f, 38.0f, 50.0f, 0.0f, 0.0f, 0.0f },
        3, 100, 1, 0, 1, 2, { 255, 10, 0, 168 }, { 0, 0 }
    },
    {
        { -88.0f, -62.0f, -31.0f, 0.0f, 0.0f, 0.0f },
        { -8.0f, 20.0f, 0.0f, 0.0f, 0.0f, 0.0f },
        3, 100, 4, 0, 1, 2, { 255, 10, 0, 168 }, { 0, 0 }
    },
    {
        { 39.0f, 12.0f, -10.0f, -26.0f, 0.0f, 0.0f },
        { -11.0f, -14.0f, -18.0f, -4.0f, 0.0f, 0.0f },
        4, 100, 1, 0, 1, 2, { 240, 240, 0, 168 }, { 0, 0 }
    },
    {
        { -33.0f, -46.0f, 0.0f, 45.0f, 0.0f, 0.0f },
        { -6.0f, 23.0f, 24.0f, 32.0f, 0.0f, 0.0f },
        4, 100, 1, 0, 1, 2, { 255, 255, 0, 168 }, { 0, 0 }
    },
    {
        { 68.0f, 97.0f, 88.0f, 75.0f, 0.0f, 0.0f },
        { -4.0f, 8.0f, 24.0f, 24.0f, 0.0f, 0.0f },
        4, 100, 1, 0, 1, 2, { 255, 255, 0, 168 }, { 0, 0 }
    },
    {
        { 29.0f, 83.0f, 98.0f, 0.0f, 0.0f, 0.0f },
        { -9.0f, 4.0f, 10.0f, 0.0f, 0.0f, 0.0f },
        3, 100, 2, 0, 1, 2, { 255, 255, 0, 168 }, { 0, 0 }
    },
    {
        { 63.0f, 70.0f, 70.0f, 0.0f, 0.0f, 0.0f },
        { -5.0f, -10.0f, -22.0f, 0.0f, 0.0f, 0.0f },
        3, 100, 1, 0, 1, 2, { 255, 255, 0, 168 }, { 0, 0 }
    },
};

static const KeyFA5 D_801B40F4[10] = {
    { 0, 15.0f }, { 13, -23.150532f }, { 17, -34.09019f },
    { 19, -39.40217f }, { 21, -43.44239f }, { 23, -45.0f },
    { 25, -41.41154f }, { 27, -29.97456f }, { 29, -9.41975f },
    { 30, 15.0f },
};

static const KeyFA5 D_801B4144[16] = {
    { 0, 0.0f }, { 3, 0.01138f }, { 5, 0.01714f },
    { 7, 0.02153f }, { 9, 0.0277f }, { 11, 0.03911f },
    { 13, 0.05878f }, { 15, 0.09001f }, { 17, 0.13142f },
    { 19, 0.17803f }, { 21, 0.23852f }, { 23, 0.32216f },
    { 25, 0.43821f }, { 27, 0.59591f }, { 29, 0.80454f },
    { 30, 1.0f },
};

static s32 (*const D_801B41C4[9])(ScriptSlot *) = {
    func_00100298, func_001002c8, func_001002f8,
    func_00100328, func_000fcbd4, func_0010037c,
    func_00100390, func_001003a4, func_001003b8,
};

/* The script table follows the seven signed halfword streams. */
static s16 *D_801B4350[7];
extern FrameBuffers *g_active_frame_buffers;
extern u16 D_800E79E0;
extern const u8 D_801B4890[];
extern RibbonGfx *gTitleCardDisplayListCursor;
extern u16 gCardMatrixCount;
extern const s32 D_801B4894[];

void *resource_free(void *p);
void bzero(void *p, s32 n);
void *resource_alloc(u32 size);
void *resource_dma_read(void *dst, u32 id);
u32 func_0000ABE0(const u8 *p);
u32 boot_lzss_decompress(u8 *dst, const u8 *src);
void func_00100038(void **p);
void func_000fb7dc(s32 script);
void func_000fb82c(void);
s32 func_000fb83c(void);
void func_000fd610(u8 *, s16, u16 *, u16 *);
void func_000FDC7C(void *, s16, s16, s16);
void func_000FDEF8(void *, s16, s16, s16);
void func_000FE2C8(void *, s16, s16, s16);
void func_000ffd00(u8 *, s16, u16 *, u16 *);
void func_000ffd3c(u8 *);
void guScaleF(f32 mf[4][4], f32 x, f32 y, f32 z);
void guMtxF2L(f32 mf[4][4], void *m);

static void func_000fbed4(s32 index, void *script);
static void func_000fd258(CursorAnimation *cursor, s16 duration, s16 startAlpha, s16 endAlpha);
static void func_000fd26c(CursorAnimation *cursor);
static void func_000fd4f8(u16 *p);
static void func_000fd524(u8 *data, s32 field40, s32 field44, s32 field48);

void func_000fbc80(Widget3390 *widget)
{
    ScriptScene *scene = (ScriptScene *)widget;
    u32 i;
    s32 *table;
    u8 *raw;
    void *image;
    bzero(scene->images, sizeof(scene->images));
    for (i = 0; i < 18; i++) {
        table = resource_dma_read(0, 0x1D61984);
        raw = resource_dma_read(0, table[i]);
        image = resource_alloc(func_0000ABE0(raw));
        boot_lzss_decompress(image, raw);
        resource_free(raw);
        resource_free(table);
        scene->images[i] = image;
    }
    bzero(scene->tweens, sizeof(scene->tweens));
    bzero(scene->sprites, sizeof(scene->sprites));
    bzero(scene->animations, sizeof(scene->animations));
    bzero(scene->sparks, sizeof(scene->sparks));
    bzero(scene->ribbons, sizeof(scene->ribbons));
}

void func_000fbd88(u8 *scene) {
    func_000fbed4(0, D_801B436C);
}

void func_000fbdac(u8 *data)
{
    ScriptScene *scene = (ScriptScene *)data;
    u32 i;

    for (i = 0; i < 3; i++) {
        if (scene->ribbons[i]) {
            func_00100038((void **)scene->ribbons[i]);
        }
    }
    for (i = 0; i < 3; i++) {
        if (scene->retired[i]) {
            func_00100038((void **)scene->retired[i]);
        }
    }
}

void func_000fbe2c(Widget3390 *widget)
{
    ScriptScene *scene = (ScriptScene *)widget;
    u32 i, j;

    scene->field194 = 0;
    for (i = 0; i < 3; i++) {
        if (scene->ribbons[i]) {
            func_00100038((void **)scene->ribbons[i]);
        }
    }
    for (i = 0; i < 3; i++) {
        if (scene->retired[i]) {
            func_00100038((void **)scene->retired[i]);
        }
    }
    for (j = 0; j < 18; j++) {
        resource_free(scene->images[j]);
    }
}

static void func_000fbed4(s32 index, void *script)
{
    u8 *base = D_801B3E20;
    ScriptSlot *slot;

    base += index * 20;
    slot = (ScriptSlot *)(base + 0x208);

    slot->pc = 0;
    slot->script = script;
    slot->active = 1;
}

#define OPERANDS() (slot->script + (slot->pc + 1))

#define SLOTS(base) (((ScriptScene *)(base))->slots)
#define TWEEN(index) ((u8 *)&((ScriptScene *)scene)->tweens[(index)])
#define SPRITE(index) ((u8 *)&((ScriptScene *)scene)->sprites[(index)])
#define ANIM(index) ((u8 *)&((ScriptScene *)scene)->animations[(index)])
#define SPARK(index) ((u8 *)&((ScriptScene *)scene)->sparks[(index)])
#define IMAGES ((ScriptScene *)scene)->images
#define RIBBONS ((ScriptScene *)scene)->ribbons
#define RETIRED ((ScriptScene *)scene)->retired

void func_000fbf00(u8 *scene)
{
    s32 paused;
    u32 index;
    u32 channel;

    for (index = 0; index < 4; index++) {
        ScriptSlot *slot = &SLOTS(scene)[index];
        if (!slot->active) continue;
        paused = 0;
        do {
            switch (slot->script[slot->pc]) {
            case 0:
                slot->active = 0;
                paused = 1;
                break;
            case 1:
                ((ScriptScene *)scene)->field190 = 1;
                slot->active = 0;
                paused = 1;
                break;
            case 2:
                slot->pc = 0;
                break;
            case 3:
                ((ScriptScene *)scene)->field194 = OPERANDS()[0];
                slot->pc += 2;
                break;
            case 4:
                slot->timer = OPERANDS()[0];
                slot->pc += 2;
                paused = 1;
                break;
            case 5:
                if (slot->timer == -1 || --slot->timer != 0) paused = 1;
                else slot->pc++;
                break;
            case 6: {
                s16 *operands = OPERANDS();
                s32 index = operands[0];
                s16 *script = D_801B4350[operands[1]];
                ((ScriptScene *)D_801B3E20)->slots[index].pc = 0;
                ((ScriptScene *)D_801B3E20)->slots[index].active = 1;
                ((ScriptScene *)D_801B3E20)->slots[index].script = script;
                slot->pc += 3;
                break;
            }
            case 7:
                ((ScriptScene *)scene)->slots[OPERANDS()[0]].active = 0;
                slot->pc += 2;
                break;
            case 8:
                if (D_801B41C4[OPERANDS()[0]](slot)) slot->pc += 2;
                else paused = 1;
                break;
            case 9:
                slot->repetitions = OPERANDS()[0];
                slot->pc += 2;
                slot->repeat_pc = slot->pc;
                break;
            case 10:
                if (slot->repetitions == -1)
                    slot->pc = slot->repeat_pc;
                else if (--slot->repetitions == 0)
                    slot->pc++;
                else
                    slot->pc = slot->repeat_pc;
                break;
            case 11: {
                s32 script = OPERANDS()[0];
                slot->pc += 2;
                func_000fb7dc(script);
                break;
            }
            case 12:
                func_000fb82c();
                slot->pc++;
                break;
            case 13:
                if (func_000fb83c()) slot->pc++; else paused = 1;
                break;
            case 14:
                if (func_000fb83c()) { func_000fb82c(); slot->pc++; } else paused = 1;
                break;
            case 15:
                slot->timer = OPERANDS()[0];
                slot->pc += 2;
                break;
            case 16:
                if (scene[0x89] == 255 || scene[0x89] < slot->timer) paused = 1;
                else slot->pc++;
                break;
            case 17: {
                s16 *operands = OPERANDS();
                func_000fd484((struct Anim0444 *)TWEEN(operands[0]), (s32)IMAGES[operands[1]], operands[2], operands[3], (u16 *)(operands + 4));
                slot->pc += 9;
                break;
            }
            case 18:
                func_000fd4f8((u16 *)TWEEN(OPERANDS()[0]));
                slot->pc += 2;
                break;
            case 19: {
                s16 *operands = OPERANDS();
                func_000fd610(TWEEN(operands[0]), operands[1], (u16 *)(operands + 2), (u16 *)(operands + 6));
                slot->pc += 11;
                break;
            }
            case 20: {
                u8 *record;
                s16 *operands = OPERANDS();
                record = TWEEN(operands[0]);
                func_000fd610(record, operands[1], (u16 *)(record + 0x1C), (u16 *)(operands + 2));
                slot->pc += 7;
                break;
            }
            case 21: {
                s16 *operands;
                u16 color[4];
                operands = OPERANDS();
                color[0] = ((ScriptScene *)scene)->tweens[operands[0]].color[0];
                color[1] = ((ScriptScene *)scene)->tweens[operands[0]].color[1];
                color[2] = ((ScriptScene *)scene)->tweens[operands[0]].color[2];
                color[3] = operands[2];
                func_000fd610(TWEEN(operands[0]), operands[1], ((ScriptScene *)scene)->tweens[operands[0]].color, color);
                slot->pc += 4;
                break;
            }
            case 22: {
                s16 *operands = OPERANDS();
                func_000fd524(TWEEN(operands[0]), operands[1], operands[2], operands[3]);
                slot->pc += 5;
                break;
            }
            case 23: {
                s16 *operands = OPERANDS();
                func_000FDC4C(SPRITE(operands[0]), IMAGES[operands[1]], operands[2], operands[3], operands[4]);
                slot->pc += 6;
                break;
            }
            case 24:
                ((ScriptScene *)scene)->sprites[OPERANDS()[0]].active = 0;
                slot->pc += 2;
                break;
            case 25: {
                s16 *operands = OPERANDS();
                func_000FDC7C(SPRITE(operands[0]), operands[1], operands[2], operands[3]);
                slot->pc += 5;
                break;
            }
            case 26: {
                u8 *record;
                s16 *operands = OPERANDS();
                record = SPRITE(operands[0]);
                func_000FDC7C(record, operands[1], ((ScriptScene *)scene)->sprites[operands[0]].field10, operands[2]);
                slot->pc += 4;
                break;
            }
            case 27: {
                s16 *operands;
                RibbonConfig *cfg;
                operands = OPERANDS();
                cfg = (RibbonConfig *)&D_801B3E24[operands[1]];
                RIBBONS[operands[0]] = func_00100080(cfg->x, cfg->y, cfg->count, cfg->percent,
                    cfg->style, cfg->extended, cfg->shade, cfg->step, cfg->color);
                slot->pc += 3;
                break;
            }
            case 28: {
                s32 index = OPERANDS()[0];
                Ribbon *ribbon = RIBBONS[index];
                RIBBONS[index] = 0;
                RETIRED[index] = ribbon;
                slot->index = index;
                slot->timer = 3;
                paused = 1;
                slot->pc += 2;
                break;
            }
            case 29:
                if (--slot->timer) paused = 1;
                else {
                    func_00100038((void **)RETIRED[slot->index]);
                    RETIRED[slot->index] = 0;
                    slot->pc++;
                }
                break;
            case 30:
                slot->timer = OPERANDS()[0];
                slot->pc += 2;
                /* fall through */
            case 31:
                if (RIBBONS[slot->timer]->growing) paused = 1;
                else slot->pc++;
                break;
            case 32: {
                s16 *operands;
                u16 color[4];
                operands = OPERANDS();
                for (channel = 0; channel < 4; channel++)
                    color[channel] = RIBBONS[operands[0]]->color[channel];
                color[3] = operands[2];
                func_000ffd00((u8 *)RIBBONS[operands[0]], operands[1], (u16 *)RIBBONS[operands[0]]->color, color);
                slot->pc += 4;
                break;
            }
            case 33: {
                s16 *operands;
                operands = OPERANDS();
                RIBBONS[operands[0]]->step = operands[1];
                slot->pc += 3;
                break;
            }
            case 34: {
                s16 *operands = OPERANDS();
                func_000FDE88(ANIM(operands[0]), operands[1], operands[2]);
                slot->pc += 4;
                break;
            }
            case 35:
                ((ScriptScene *)scene)->animations[OPERANDS()[0]].active = 0;
                slot->pc += 2;
                break;
            case 36: {
                s16 *operands = OPERANDS();
                func_000FDEF8(ANIM(operands[0]), operands[1], operands[2], operands[3]);
                slot->pc += 5;
                break;
            }
            case 37: {
                u8 *record;
                s16 *operands = OPERANDS();
                record = ANIM(operands[0]);
                func_000FDEF8(record, operands[1], ((ScriptScene *)scene)->animations[operands[0]].field0C, operands[2]);
                slot->pc += 4;
                break;
            }
            case 38: {
                s16 *operands = OPERANDS();
                func_000FE290(SPARK(operands[0]), operands[1], operands[2]);
                slot->pc += 4;
                break;
            }
            case 39:
                ((ScriptScene *)scene)->sparks[OPERANDS()[0]].active = 0;
                slot->pc += 2;
                break;
            case 40: {
                s16 *operands = OPERANDS();
                func_000FE2C8(SPARK(operands[0]), operands[1], operands[2], operands[3]);
                slot->pc += 5;
                break;
            }
            case 41: {
                u8 *record;
                s16 *operands = OPERANDS();
                record = SPARK(operands[0]);
                func_000FE2C8(record, operands[1], ((ScriptScene *)scene)->sparks[operands[0]].field0C, operands[2]);
                slot->pc += 4;
                break;
            }
            case 42: {
                s16 *operands = OPERANDS();
                ((ScriptScene *)scene)->sparks[operands[0]].x = operands[1];
                ((ScriptScene *)scene)->sparks[operands[0]].y = operands[2];
                slot->pc += 4;
                break;
            }
            case 43: {
                s16 *operands = OPERANDS();
                func_000fd258(&((ScriptScene *)scene)->cursor, operands[0], operands[1], operands[2]);
                slot->pc += 4;
                break;
            }
            }
        } while (!paused);
    }
    func_000fd26c(&((ScriptScene *)scene)->cursor);
    {
        u32 offset;
        index = 0;
        offset = 0x258;
next_tween:
        func_000fd64c((struct TweenFA5 *)(scene + offset));
        offset += 76;
        if (++index < 5U) goto next_tween;
    }
    {
        u32 offset;
        index = 0;
        offset = 0x3d4;
next_sprite:
        func_000FDC9C((SpriteTransition *)(scene + offset));
        offset += 28;
        if (++index < 4U) goto next_sprite;
    }
    for (index = 0; index < 4U; index++)
        func_000FDF18((EffectTransition *)(ANIM(index)));
    for (index = 0; index < 4U; index++)
        func_000FE2E8((EffectTransition *)(SPARK(index)));
    for (index = 0; index < 3U; index++)
        if (RIBBONS[index]) func_000ffd3c((u8 *)RIBBONS[index]);
}

#undef SLOTS
#undef TWEEN
#undef SPRITE
#undef ANIM
#undef SPARK
#undef IMAGES
#undef RIBBONS
#undef RETIRED

#undef OPERANDS

static inline f32 KeyLerpFA5(const KeyFA5 *k, s32 n, s32 t) {
    s32 i;
    for (i = 0; i < n; i++) {
        if (k[i].t <= t && t < k[i + 1].t) {
            break;
        }
    }
    if (i < n) {
        s32 j = i + 1;
        const KeyFA5 *a = (const KeyFA5 *)(i * 8 + (s32)k);
        const KeyFA5 *b = (const KeyFA5 *)(j * 8 + (s32)k);
        return (b->v - a->v) * (f32)(t - a->t) / (f32)(b->t - a->t) + a->v;
    }
    return k[i].v;
}

s32 func_000fcbd4(ScriptSlot *slot) {
    CursorAnimation *cursor = &((ScriptScene *)D_801B3E20)->cursor;
    s32 done = 0;

    cursor->y = KeyLerpFA5(D_801B40F4, 9, cursor->frame);
    cursor->scale = KeyLerpFA5(D_801B4144, 15, cursor->frame);
    if (cursor->frame < 30) {
        cursor->frame++;
    } else {
        done = 1;
    }
    return done;
}

#define TILE_FORMAT(opcode) (((((texture->encoding.fields.format & 7) << 21) | (opcode)) | ((texture->encoding.fields.size & 3) << 19)))
#define LINE(size) (((((right - left) * ((u8 *)D_801B4890)[(size)] + 7) >> 3) & 0x1FF) << 9)
#define TEX_X(x) ((((x) * 4) & 0xFFF) << 12)
#define TEX_Y(y) (((y) * 4) & 0xFFF)
#define XY(x, y) (TEX_X(x) | TEX_Y(y))
#define VERTEX(X,Y,S,T,R,G,B) { \
    vertex->x = (X); vertex->y = (Y); vertex->z = 0; vertex->flags = 0; \
    vertex->s = (S); vertex->t = (T); vertex->r = (R); vertex->g = (G); \
    vertex->b = (B); vertex->alpha = 255; vertex++; \
}

void func_000fcd70(Texture *texture, s32 flip_x, s32 flip_y)
{
    u8 *pixels = texture->pixels;
    u16 width, height;
    s32 step_x, step_y, left, top, right, bottom;
    s16 x0, x1, y0, y1;
    Vertex *vertex;
    s32 tex_top, tex_bottom;
    s32 tile_height;

    if (texture->encoding.type == 2) {
        step_x = 64;
        step_y = 32;
    } else if (texture->encoding.type == 0x401) {
        step_x = 64;
        step_y = 64;
    } else if (texture->encoding.type == 3) {
        step_x = 32;
        step_y = 32;
    } else {
        for (;;) {}
    }
    for (top = 0; top < texture->height; top += step_y) {
        height = texture->height;
        bottom = top + step_y;
        if (bottom > height) bottom = height;
        if (!flip_y) {
            y0 = height / 2 - top;
            y1 = height / 2 - bottom;
        } else {
            y0 = top - height / 2;
            y1 = bottom - height / 2;
        }
        left = 0;
        tex_top = 0;
        tile_height = bottom - top;
        tex_bottom = tile_height * 64;
        for (; left < texture->width; left += step_x) {
            width = texture->width;
            right = left + step_x;
            if (right > width) right = width;
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(TILE_FORMAT(0xFD000000) |
                             ((texture->width - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(TILE_FORMAT(0xF5000000) |
                             LINE(texture->encoding.fields.size), 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR((TEX_X(left) | 0xF4000000) | TEX_Y(top), (TEX_X(right - 1) | 0x07000000) | TEX_Y(bottom - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(TILE_FORMAT(0xF5000000) |
                             LINE(texture->encoding.fields.size), 0x80200);
            COMBAT_DRAW_PAIR(0xF2000000, XY(right - left - 1, tile_height - 1));
            if (!flip_x) {
                x0 = left - texture->width / 2;
                x1 = right - texture->width / 2;
            } else {
                x0 = texture->width / 2 - left;
                x1 = texture->width / 2 - right;
            }
            vertex = g_active_frame_buffers->vertices + D_800E79E0;
            VERTEX(x0, y0, 0, tex_top, 255, 0, 0);
            VERTEX(x0, y1, 0, tex_bottom, 0, 255, 0);
            VERTEX(x1, y1, (right - left) * 64, tex_bottom, 0, 0, 255);
            VERTEX(x1, y0, (right - left) * 64, tex_top, 255, 255, 255);
            COMBAT_DRAW_PAIR(0x01004008, (u32)(g_active_frame_buffers->vertices + D_800E79E0));
            D_800E79E0 += 4;
            COMBAT_DRAW_PAIR(0x06000204, 0x00000406);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

#undef TILE_FORMAT
#undef LINE
#undef TEX_X
#undef TEX_Y
#undef XY
#undef VERTEX

void func_000fd23c(void *state)
{
    CursorAnimation *cursor = state;

    cursor->endAlpha = 255;
    cursor->startAlpha = 255;
    cursor->alpha = 255;
    cursor->duration = 0;
    cursor->elapsed = 0;
}

static void func_000fd258(CursorAnimation *cursor, s16 duration, s16 startAlpha, s16 endAlpha)
{
    cursor->startAlpha = startAlpha;
    cursor->endAlpha = endAlpha;
    cursor->duration = duration;
    cursor->elapsed = 0;
}

static void func_000fd26c(CursorAnimation *cursor)
{
    if (cursor->state != 0) {
        if (cursor->elapsed < cursor->duration) {
            cursor->alpha = cursor->startAlpha +
                (cursor->endAlpha - cursor->startAlpha) * cursor->elapsed / cursor->duration;
            cursor->elapsed++;
        } else {
            cursor->alpha = cursor->endAlpha;
        }
    }
}

typedef struct {
    u16 state;
    u8 unk02[6];
    f32 x;
    f32 y;
    f32 z;
    f32 scale;
    s16 alpha;
} CursorFA5;

void func_000fd300(CursorFA5 *o) {
    f32 mf[4][4];
    if (o->state != 0) {
        {
            RibbonGfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xE7000000;
            command->w1 = 0;
        }
        if (o->alpha == 0xFF) {
            RibbonGfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xE200001C;
            command->w1 = 0x0F0A4000;
        } else {
            RibbonGfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xE200001C;
            command->w1 = 0x504340;
        }
        {
            RibbonGfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xFCFFFFFF;
            command->w1 = 0xFFFCF67B;
        }
        {
            RibbonGfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xFA000000;
            command->w1 = (u8)o->alpha;
        }
        guScaleF(mf, o->scale, o->scale, o->scale);
        mf[3][0] = o->x;
        mf[3][1] = o->y;
        mf[3][2] = o->z;
        guMtxF2L(mf, g_active_frame_buffers->mtx[gCardMatrixCount]);
        {
            RibbonGfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xDA380003;
            command->w1 = (u32)g_active_frame_buffers->mtx[gCardMatrixCount];
            gCardMatrixCount++;
        }
        func_000fcd70(((ScriptScene *)D_801B3E20)->images[0], 0, 0);
    }
}

void func_000fd484(Anim0444 *p, s32 a, f32 x, f32 y, u16 *src) {
    s32 i;
    for (i = 0; i < 4; i++) {
        p->f1C[i] = p->f2C[i] = src[i];
    }
    p->a = a;
    p->x = x;
    p->y = y;
    p->f1A = 0;
    p->f18 = 0;
    p->f34 = 0;
    p->f3C = 0;
    p->f38 = 0;
    p->f40 = 0;
    p->active = 1;
    p->f14 = 1.0f;
    p->f10 = 1.0f;
}

static void func_000fd4f8(u16 *p) {
    if (*p == 1) {
        *p = 0;
    } else if (*p == 2) {
        *p = 0xFFFF;
    }
}

static void func_000fd524(u8 *data, s32 field40, s32 field44, s32 field48)
{
    ScriptTween *tween = (ScriptTween *)data;
    Texture *image = tween->image;
    s32 size;
    u32 i;

    size = image->width * image->height * D_801B4894[image->encoding.fields.size];
    size /= 8;
    size += 8;
    for (i = 0; i < 2; i++) {
        tween->buffers[i] = resource_alloc(size);
        bcopy(tween->image, tween->buffers[i], 8);
    }
    tween->field34 = 0;
    tween->field40 = field40;
    tween->field44 = field44;
    tween->field48 = field48;
    tween->active = 2;
}

static s16 s_script41E8[12] = { 27, 0, 0, 30, 0, 31, 34, 0, -24, -31, 0, 0 };

static s16 D_801B4200[12] = { 27, 1, 1, 30, 1, 31, 34, 1, -101, 9, 0, 0 };

static s16 D_801B4218[12] = { 27, 2, 2, 30, 2, 31, 34, 2, -63, -51, 0, 0 };

static s16 D_801B4230[24] = {
    17, 0, 4, 29, 21, 255, 255, 20, 0, 21, 0, 10,
    255, 4, 60, 5, 20, 0, 20, 255, 90, 10, 255, 0,
};

static s16 D_801B4260[36] = {
    37, 0, 5, 0, 32, 1, 5, 0, 4, 10, 5, 35,
    0, 28, 1, 29, 4, 20, 5, 37, 1, 5, 0, 32,
    0, 5, 0, 4, 10, 5, 35, 1, 28, 0, 29, 0,
};

static s16 D_801B42A8[40] = {
    38, 0, 0, 0, 9, -1, 42, 0, -8, 2, 8, 6,
    8, 5, 42, 0, -12, 15, 8, 6, 8, 5, 42, 0,
    -27, 19, 8, 6, 8, 5, 42, 0, -12, 15, 8, 6,
    8, 5, 10, 0,
};

static s16 D_801B42F8[44] = {
    4, 5, 5, 38, 1, 0, 0, 9, -1, 42, 1, -45,
    2, 8, 8, 8, 7, 42, 1, -46, -11, 8, 8, 8,
    7, 42, 1, -35, -14, 8, 8, 8, 7, 42, 1, -46,
    -11, 8, 8, 8, 7, 10, 0, 0,
};

static s16 *D_801B4350[7] = {
    s_script41E8, D_801B4200, D_801B4218, D_801B4230,
    D_801B4260, D_801B42A8, D_801B42F8,
};

static s16 D_801B436C[606] = {
    4, 30, 5, 3, 1, 8, 3, 43, 30, 0, 255, 8,
    4, 4, 20, 5, 4, 30, 5, 11, 0, 17, 0, 4,
    29, 21, 255, 255, 20, 0, 21, 0, 20, 255, 23, 0,
    6, 45, 35, 0, 26, 0, 20, 255, 14, 4, 30, 5,
    11, 1, 23, 1, 7, -85, 58, 0, 26, 1, 10, 255,
    4, 20, 5, 26, 1, 4, 0, 4, 8, 5, 26, 1,
    4, 255, 4, 4, 5, 14, 4, 30, 5, 11, 2, 17,
    1, 1, -73, 41, 255, 0, 0, 255, 22, 1, 0, 0,
    0, 8, 2, 14, 4, 30, 5, 11, 3, 15, 2, 16,
    17, 2, 3, -58, -5, 255, 0, 255, 0, 21, 2, 10,
    255, 23, 2, 8, -90, -20, 0, 26, 2, 10, 255, 14,
    21, 0, 10, 0, 21, 1, 10, 0, 21, 2, 10, 0,
    4, 30, 5, 18, 0, 18, 1, 18, 2, 11, 4, 6,
    1, 0, 4, 3, 5, 6, 2, 1, 4, 70, 5, 6,
    3, 2, 4, 1, 5, 8, 0, 13, 4, 30, 5, 37,
    1, 5, 0, 4, 10, 5, 37, 2, 5, 0, 4, 10,
    5, 37, 0, 5, 0, 4, 20, 5, 32, 1, 5, 0,
    32, 2, 5, 0, 32, 0, 5, 0, 4, 10, 5, 26,
    2, 10, 0, 17, 1, 2, -59, -2, 255, 0, 0, 0,
    21, 1, 10, 255, 12, 24, 2, 35, 0, 35, 1, 35,
    2, 28, 0, 29, 28, 1, 29, 28, 2, 29, 4, 30,
    5, 4, 30, 5, 21, 1, 10, 0, 4, 20, 5, 18,
    1, 4, 1, 5, 11, 5, 15, 2, 16, 27, 0, 3,
    4, 5, 5, 27, 1, 4, 4, 10, 5, 33, 1, 4,
    30, 0, 31, 30, 1, 31, 4, 10, 5, 32, 0, 10,
    0, 32, 1, 10, 0, 34, 0, -22, -6, 34, 1, -35,
    9, 6, 1, 5, 6, 2, 6, 4, 10, 5, 28, 0,
    29, 28, 1, 29, 14, 4, 30, 5, 11, 6, 15, 2,
    16, 7, 1, 7, 2, 37, 0, 5, 0, 37, 1, 5,
    0, 41, 0, 5, 0, 41, 1, 5, 0, 14, 4, 30,
    5, 35, 0, 35, 1, 39, 0, 39, 1, 11, 7, 17,
    0, 4, 29, 21, 255, 255, 20, 0, 17, 1, 2, -59,
    -2, 255, 0, 0, 0, 21, 0, 10, 255, 21, 1, 10,
    255, 13, 4, 10, 5, 20, 0, 20, 255, 90, 10, 255,
    4, 60, 5, 12, 11, 8, 14, 4, 30, 5, 11, 9,
    14, 4, 30, 5, 21, 0, 10, 0, 21, 1, 10, 0,
    11, 10, 15, 2, 16, 18, 0, 18, 1, 27, 0, 5,
    27, 1, 6, 30, 0, 31, 30, 1, 31, 34, 0, 51,
    -27, 34, 1, 70, -26, 14, 32, 0, 10, 0, 32, 1,
    10, 0, 4, 30, 5, 28, 0, 29, 28, 1, 29, 11,
    11, 15, 1, 16, 37, 0, 5, 0, 37, 1, 5, 0,
    14, 35, 0, 35, 1, 4, 30, 5, 11, 12, 27, 0,
    7, 4, 25, 5, 27, 1, 8, 30, 0, 31, 30, 1,
    31, 15, 1, 16, 34, 0, 70, 26, 34, 1, 104, -8,
    15, 3, 16, 6, 1, 4, 14, 4, 30, 5, 11, 13,
    14, 4, 30, 5, 11, 14, 17, 0, 5, 14, -2, 255,
    90, 10, 255, 22, 0, 0, 120, 72, 8, 1, 14, 21,
    0, 10, 0, 4, 30, 5, 18, 0, 11, 15, 15, 2,
    16, 43, 60, 255, 0, 26, 0, 40, 0, 26, 1, 40,
    0, 4, 60, 5, 3, 0, 13, 24, 0, 24, 1, 3,
    0, 4, 4, 5, 1, 0,
};
