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
    u16 active;
    s16 timer, index, repetitions;
    s32 repeat_pc, pc;
    s16 *script;
} ScriptSlot;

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

extern u8 D_801B436C[];
extern u8 *D_801B3E20;
static s16 *D_801B4350[] = {
    (s16 *)0x801B41E8, (s16 *)0x801B4200, (s16 *)0x801B4218, (s16 *)0x801B4230,
    (s16 *)0x801B4260, (s16 *)0x801B42A8, (s16 *)0x801B42F8,
};
extern s32 (*D_801B41C4[])(ScriptSlot *);
extern RibbonConfig D_801B3E24[];
extern KeyFA5 D_801B40F4[];
extern KeyFA5 D_801B4144[];
extern FrameBuffers *g_active_frame_buffers;
extern u16 D_800E79E0;
extern u8 D_801B4890[];
extern RibbonGfx *gTitleCardDisplayListCursor;
extern u16 gCardMatrixCount;
extern s32 D_801B4894[];

void *func_000016C4(void *p);
void bzero(void *p, s32 n);
void *func_00001330(u32 size);
void *D_8009DBB8(void *dst, u32 id);
u32 func_0000ABE0(const u8 *p);
u32 func_0000A510(u8 *dst, const u8 *src);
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
void func_00028F60(f32 mf[4][4], f32 x, f32 y, f32 z);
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
        table = D_8009DBB8(0, 0x1D61984);
        raw = D_8009DBB8(0, table[i]);
        image = func_00001330(func_0000ABE0(raw));
        func_0000A510(image, raw);
        func_000016C4(raw);
        func_000016C4(table);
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
        func_000016C4(scene->images[j]);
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
#define TWEEN(index) (scene + 0x258 + (index) * sizeof(ScriptTween))
#define SPRITE(index) (scene + 0x3D4 + (index) * sizeof(ScriptSprite))
#define ANIM(index) (scene + 0x444 + (index) * sizeof(ScriptSprite))
#define SPARK(index) (scene + 0x4B4 + (index) * sizeof(ScriptSprite))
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
                func_000fd610(TWEEN(operands[0]), operands[1], (u16 *)(TWEEN(operands[0])+0x1C), color);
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
                cfg = &D_801B3E24[operands[1]];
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
        func_801B0C50((SpriteTransition *)(scene + offset));
        offset += 28;
        if (++index < 4U) goto next_sprite;
    }
    for (index = 0; index < 4U; index++)
        func_801B0ECC((EffectTransition *)(ANIM(index)));
    for (index = 0; index < 4U; index++)
        func_801B129C((EffectTransition *)(SPARK(index)));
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

static inline f32 KeyLerpFA5(KeyFA5 *k, s32 n, s32 t) {
    s32 i;
    for (i = 0; i < n; i++) {
        if (k[i].t <= t && t < k[i + 1].t) {
            break;
        }
    }
    if (i < n) {
        s32 j = i + 1;
        KeyFA5 *a = (KeyFA5 *)(i * 8 + (s32)k);
        KeyFA5 *b = (KeyFA5 *)(j * 8 + (s32)k);
        return (b->v - a->v) * (f32)(t - a->t) / (f32)(b->t - a->t) + a->v;
    }
    return k[i].v;
}

s32 func_000fcbd4(void) {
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
#define LINE(size) (((((right - left) * D_801B4890[(size)] + 7) >> 3) & 0x1FF) << 9)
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
        func_00028F60(mf, o->scale, o->scale, o->scale);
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
        tween->buffers[i] = func_00001330(size);
        bcopy(tween->image, tween->buffers[i], 8);
    }
    tween->field34 = 0;
    tween->field40 = field40;
    tween->field44 = field44;
    tween->field48 = field48;
    tween->active = 2;
}
