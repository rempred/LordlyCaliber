/*
 * Load textures and draw map marker frames, indicators and effects.
 * Use Ovl08Texture to set up image tiles and apply each sprite's
 * transform, palette and depth settings.
 */
#include "common/matrix_float.h"
#include "game/combat_draw.h"
#include "game/ovl08_matrix_sprite.h"
#include "game/ovl08_sprite.h"

typedef struct {
    Ovl08SpriteBase base;
    u16 *colors;
    u8 *indices;
    u8 list, flags, size, red, green, blue, alpha;
    float scale_x, scale_y, angle;
} MapFrameSprite;

typedef struct MapOverlaySprite {
    Ovl08SpriteBase base;
    u16 *colors;
    u8 *indices;
    u8 list, red, green, blue, alpha;
    float scale_x, scale_y, angle;
} MapOverlaySprite;

typedef struct Ovl08ScaledSprite {
    Ovl08SpriteBase base;
    Ovl08Image *image;
    void *palette;
    float x, y, scale_x, scale_y;
} Ovl08ScaledSprite;

typedef struct Ovl08ImageSprite {
    Ovl08SpriteBase base;
    float x, y;
    Ovl08Image *image;
    u8 alpha;
} Ovl08ImageSprite;

typedef struct MapIndicator {
    Ovl08SpriteBase base;
    u8 alpha, palette, frame;
} MapIndicator;

typedef struct Ovl08TileSprite {
    Ovl08SpriteBase base;
    u8 frame;
} Ovl08TileSprite;

extern u8 *D_801F0B54;
extern u8 *D_801F4010;
extern u8 *D_80214A6C;
extern u8 *D_80214EAC;

void guMtxCatF(float a[4][4], float b[4][4], float result[4][4]);
void guScale(void *matrix, float x, float y, float z);

static CombatDrawVertex sFrameVertices[] = {
    { -16, 29, 0, 0, 0, 0, { 0, 0, 0, 255 } },
    { -16, 13, 0, 0, 0, 1024, { 0, 0, 0, 255 } },
    { -16, 1, 0, 0, 0, 1792, { 0, 0, 0, 0 } },
    { -16, -3, 0, 0, 0, 1984, { 0, 0, 0, 0 } },
    { 16, -3, 0, 0, 1984, 1984, { 0, 0, 0, 0 } },
    { 16, 1, 0, 0, 1984, 1792, { 0, 0, 0, 0 } },
    { 16, 13, 0, 0, 1984, 1024, { 0, 0, 0, 255 } },
    { 16, 29, 0, 0, 1984, 0, { 0, 0, 0, 255 } },
};

static CombatDrawCommand D_801FD280[] = {
    { 0x01008010, (u32)sFrameVertices },
    { 0x0600020C, 0x00000C0E },
    { 0x0602040A, 0x00020A0C },
    { 0x06040608, 0x0004080A },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawVertex sMirroredFrameVertices[] = {
    { -16, 29, 0, 0, 1984, 0, { 0, 0, 0, 255 } },
    { -16, 13, 0, 0, 1984, 1024, { 0, 0, 0, 255 } },
    { -16, 1, 0, 0, 1984, 1792, { 0, 0, 0, 0 } },
    { -16, -3, 0, 0, 1984, 1984, { 0, 0, 0, 0 } },
    { 16, -3, 0, 0, 0, 1984, { 0, 0, 0, 0 } },
    { 16, 1, 0, 0, 0, 1792, { 0, 0, 0, 0 } },
    { 16, 13, 0, 0, 0, 1024, { 0, 0, 0, 255 } },
    { 16, 29, 0, 0, 0, 0, { 0, 0, 0, 255 } },
};

static CombatDrawCommand D_801FD328[] = {
    { 0x01008010, (u32)sMirroredFrameVertices },
    { 0x0600020C, 0x00000C0E },
    { 0x0602040A, 0x00020A0C },
    { 0x06040608, 0x0004080A },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawVertex sUpperFrameVertices[] = {
    { -24, 37, 0, 0, 0, 0, { 0, 0, 0, 255 } },
    { -24, 17, 0, 0, 0, 1216, { 0, 0, 0, 255 } },
    { 24, 17, 0, 0, 3008, 1216, { 0, 0, 0, 255 } },
    { 24, 37, 0, 0, 3008, 0, { 0, 0, 0, 255 } },
};

static CombatDrawVertex sLowerFrameVertices[] = {
    { -24, 17, 0, 0, 0, 1280, { 0, 0, 0, 192 } },
    { -24, -3, 0, 0, 0, 2496, { 0, 0, 0, 0 } },
    { 24, -3, 0, 0, 3008, 2496, { 0, 0, 0, 0 } },
    { 24, 17, 0, 0, 3008, 1280, { 0, 0, 0, 192 } },
};

static CombatDrawCommand D_801FD3D0[] = {
    { 0x01004008, (u32)sUpperFrameVertices },
    { 0x06000204, 0x00000406 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_801FD3E8[] = {
    { 0x01004008, (u32)sLowerFrameVertices },
    { 0x06000204, 0x00000406 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_801FD400[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xFC11A7FF, 0xFFFFFE38 },
    { 0xE3001001, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_801FD450[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xFC11A7FF, 0xFF13FE3F },
    { 0xE3001001, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_801FD4A0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xFC157FFF, 0x3FFDF438 },
    { 0xE3001001, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_801FD4F0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xFCFFA7FF, 0xFFFDFE38 },
    { 0xE3001001, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand *D_801FD540[] = { D_801FD400, D_801FD450, D_801FD4A0, D_801FD4F0 };
static CombatDrawCommand *D_801FD550[] = { D_801FD400, D_801FD450 };

static CombatDrawVertex sSpriteVertices[] = {
    { -16, 16, 0, 0, 0, 0, { 0, 0, 0, 255 } },
    { -16, -16, 0, 0, 0, 1984, { 0, 0, 0, 255 } },
    { 16, -16, 0, 0, 1984, 1984, { 0, 0, 0, 255 } },
    { 16, 16, 0, 0, 1984, 0, { 0, 0, 0, 255 } },
};

CombatDrawCommand D_801FD598[] = {
    { 0x01004008, (u32)sSpriteVertices },
    { 0x06000204, 0x00000406 },
    { 0xDF000000, 0x00000000 },
};

CombatDrawCommand D_801FD5B0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE3001001, 0x00008000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawVertex sPointVertices[] = {
    { -8, 8, 0, 0, 0, 0, { 0, 0, 0, 255 } },
    { -8, -8, 0, 0, 0, 960, { 0, 0, 0, 255 } },
    { 8, -8, 0, 0, 960, 960, { 0, 0, 0, 255 } },
    { 8, 8, 0, 0, 960, 0, { 0, 0, 0, 255 } },
};

CombatDrawCommand D_801FD640[] = {
    { 0x01004008, (u32)sPointVertices },
    { 0x06000204, 0x00000406 },
    { 0xDF000000, 0x00000000 },
};

CombatDrawCommand D_801FD658[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xFCFF97FF, 0xFF2CFE7F },
    { 0xE3001001, 0x00008000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

CombatDrawCommand D_801FD6A8[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xFCFF97FF, 0xFF2CFE7F },
    { 0xE3001001, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_801FD6F8[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xFCFF97FF, 0xFF2CFE7F },
    { 0xE3001001, 0x00008000 },
    { 0xE3001201, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

CombatDrawCommand D_801FD740[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xFCFF97FF, 0xFF2CFE7F },
    { 0xE3001001, 0x00008000 },
    { 0xE3001201, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawVertex sTileVertices[] = {
    { -24, 8, 0, 0, 0, 0, { 0, 0, 0, 255 } },
    { -24, -8, 0, 0, 0, 960, { 0, 0, 0, 255 } },
    { 24, -8, 0, 0, 3008, 960, { 0, 0, 0, 255 } },
    { 24, 8, 0, 0, 3008, 0, { 0, 0, 0, 255 } },
};

CombatDrawCommand D_801FD7D0[] = {
    { 0x01004008, (u32)sTileVertices },
    { 0x06000204, 0x00000406 },
    { 0xDF000000, 0x00000000 },
};

CombatDrawCommand D_801FD7E8[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE3001001, 0x00008000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawVertex sFadeVertices[] = {
    { -16, 16, 0, 0, 0, 0, { 0, 0, 0, 255 } },
    { -16, -16, 0, 0, 0, 1984, { 0, 0, 0, 255 } },
    { 16, -16, 0, 0, 1984, 1984, { 0, 0, 0, 255 } },
    { 16, 16, 0, 0, 1984, 0, { 0, 0, 0, 255 } },
};

CombatDrawCommand D_801FD878[] = {
    { 0x01004008, (u32)sFadeVertices },
    { 0x06000204, 0x00000406 },
    { 0xDF000000, 0x00000000 },
};

static const u8 D_801FD9E0[] = { 2, 2, 2, 3 };
static const u8 D_801FD9E4[] = { 3, 1, 0, 0 };
static const u8 D_801FD9E8[] = { 2, 1, 0, 0 };
static const u8 D_801FD9EC[] = { 0, 1, 2, 4 };
static const u8 D_801FD9F0[] = { 0, 1, 2, 2 };
static const u32 sTexturePadding[3] = { 0 };

#define EMIT(word0, word1) \
    { \
        CombatDrawCommand *command = cursor++; \
        command->first = (word0); \
        command->second = (word1); \
    }
#define LOAD_FLAGS \
    ((7u << 24) | COMBAT_DRAW_FIELD(texture->wrap_t, 18, 2) | \
     COMBAT_DRAW_FIELD(texture->mask_t, 14, 4) | COMBAT_DRAW_FIELD(texture->shift_t, 10, 4) | \
     COMBAT_DRAW_FIELD(texture->wrap_s, 8, 2) | COMBAT_DRAW_FIELD(texture->mask_s, 4, 4) | \
     COMBAT_DRAW_FIELD(texture->shift_s, 0, 4))
#define DRAW_FLAGS \
    (COMBAT_DRAW_FIELD(texture->palette, 20, 4) | COMBAT_DRAW_FIELD(texture->wrap_t, 18, 2) | \
     COMBAT_DRAW_FIELD(texture->mask_t, 14, 4) | COMBAT_DRAW_FIELD(texture->shift_t, 10, 4) | \
     COMBAT_DRAW_FIELD(texture->wrap_s, 8, 2) | COMBAT_DRAW_FIELD(texture->mask_s, 4, 4) | \
     COMBAT_DRAW_FIELD(texture->shift_s, 0, 4))
#define AT_LEAST_ONE(value) ((value) <= 0 ? 1 : (value))
#define ROW_WORDS(tex) ((tex)->width * D_801FD9EC[(tex)->size] / 8)
#define RECT_COORD(pixel) (((pixel) * 4) & (~(s16)((pixel) * 4) >> 31) & 0xFFC)

void func_0014AB50(Ovl08Texture *texture)
{
    CombatDrawCommand *cursor = *texture->cursor;
    if (texture->size == 0) {
        EMIT(COMBAT_DRAW_FIELD(texture->format, 21, 3) | 0xFD100000, (u32)texture->image);
        EMIT(COMBAT_DRAW_FIELD(texture->format, 21, 3) | 0xF5100000, LOAD_FLAGS);
        EMIT(0xE6000000, 0);
        {
            CombatDrawCommand *cmd = cursor++;
            s32 numerator, last;
            u32 payload;
            cmd->first = 0xF3000000;
            numerator = 2047 + AT_LEAST_ONE(texture->width >> 4);
            last = (((texture->width * texture->height + 3) >> 2) - 1);
            if (last > 2047)
                last = 2047;
            payload = (COMBAT_DRAW_FIELD(last, 12, 12) | 0x07000000);
            cmd->second = payload |
                COMBAT_DRAW_FIELD(numerator / AT_LEAST_ONE(texture->width >> 4), 0, 12);
        }
        EMIT(0xE7000000, 0);
        EMIT(0xF5000000 | COMBAT_DRAW_FIELD(texture->format, 21, 3) |
                 COMBAT_DRAW_FIELD(((texture->width >> 1) + 7) >> 3, 9, 9),
             DRAW_FLAGS);
        EMIT(0xF2000000, COMBAT_DRAW_FIELD((texture->width - 1) * 4, 12, 12) |
                         COMBAT_DRAW_FIELD((texture->height - 1) * 4, 0, 12));
    } else {
        CombatDrawCommand *image_command;
        CombatDrawCommand *tile_command;
        CombatDrawCommand *sync_command;
        CombatDrawCommand *load_command;
        image_command = cursor++;
        tile_command = cursor++;
        sync_command = cursor++;
        load_command = cursor++;
        image_command->first =
            0xFD000000 | COMBAT_DRAW_FIELD(texture->format, 21, 3) |
                 COMBAT_DRAW_FIELD(D_801FD9E0[texture->size], 19, 2);
        image_command->second = (u32)texture->image;
        tile_command->first =
            0xF5000000 | COMBAT_DRAW_FIELD(texture->format, 21, 3) |
                 COMBAT_DRAW_FIELD(D_801FD9E0[texture->size], 19, 2);
        tile_command->second = LOAD_FLAGS;
        sync_command->first = 0xE6000000;
        sync_command->second = 0;
        {
            s32 numerator, last;
            u32 payload;
            load_command->first = 0xF3000000;
            numerator = (2047 + AT_LEAST_ONE(ROW_WORDS(texture)));
            last = (((texture->width * texture->height + D_801FD9E4[texture->size]) >>
                     D_801FD9E8[texture->size]) -
                    1);
            if (last > 2047)
                last = 2047;
            payload = (COMBAT_DRAW_FIELD(last, 12, 12) | 0x07000000);
            load_command->second = payload |
                COMBAT_DRAW_FIELD(numerator / AT_LEAST_ONE(ROW_WORDS(texture)), 0, 12);
        }
        EMIT(0xE7000000, 0);
        EMIT(0xF5000000 | COMBAT_DRAW_FIELD(texture->format, 21, 3) |
                 COMBAT_DRAW_FIELD(texture->size, 19, 2) |
                 COMBAT_DRAW_FIELD((texture->width * D_801FD9F0[texture->size] + 7) >> 3, 9, 9),
             DRAW_FLAGS);
        EMIT(0xF2000000, COMBAT_DRAW_FIELD((texture->width - 1) * 4, 12, 12) |
                         COMBAT_DRAW_FIELD((texture->height - 1) * 4, 0, 12));
    }
    *texture->cursor = cursor;
}

void func_0014B0A8(void *object)
{
    MapFrameSprite *sprite = object;
    float rotation[4][4], scale[4][4];
    s32 depth;
    if (sprite->list != 2 && !sprite->alpha)
        return;
    if (!func_00145DE4((s32)D_801FD540[sprite->list])) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD540[sprite->list]);
        func_00145DD8((s32)D_801FD540[sprite->list]);
    }
    COMBAT_DRAW_PAIR(0xFA000000,
                     (u32)sprite->red << 24 | sprite->green << 16 | sprite->blue << 8 | sprite->alpha);
    ovl08_transform(&sprite->base);
    func_00028900(rotation, sprite->angle, 0, 1, 0);
    guScaleF(scale, sprite->scale_x, sprite->scale_y, 1);
    guMtxCatF(scale, rotation, rotation);
    guMtxF2L(rotation, D_801FDA64);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
    depth = 0;
    if (D_801FDA5A) {
        u32 bits = sprite->flags & 4;
        depth = bits == 0;
    }
    func_00145E18(depth);
    if (D_801FDA5A && !(sprite->flags & 4)) {
        COMBAT_DRAW_PAIR(0xEE000000, (u32)sprite->base.transform->depth << 16);
    }
    switch (sprite->size) {
    case 0:
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xFD100000, (u32)sprite->colors);
        COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5101000, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xFD900000, (u32)sprite->indices);
        COMBAT_DRAW_PAIR(0xF5900100, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x070FF400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5800500, 0x01080200);
        COMBAT_DRAW_PAIR(0xF2000000, 0x0107C07C);
        if (sprite->flags & 1) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD328);
        } else {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD280);
        }
        break;
    case 1:
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xFD10002F, (u32)sprite->colors);
        COMBAT_DRAW_PAIR(0xF5101800, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000000, 0x070BC050);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5101800, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000000, 0xBC050);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xFD880017, (u32)sprite->indices);
        COMBAT_DRAW_PAIR(0xF5880700, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000000, 0x0705E050);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5800700, 0x01080200);
        COMBAT_DRAW_PAIR(0xF2000000, 0x010BC050);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD3D0);
        COMBAT_DRAW_PAIR(0xFD10002F, (u32)sprite->colors);
        COMBAT_DRAW_PAIR(0xF5101800, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000050, 0x070BC09C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5101800, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000050, 0xBC09C);
        COMBAT_DRAW_PAIR(0xFD880017, (u32)sprite->indices);
        COMBAT_DRAW_PAIR(0xF5880700, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000050, 0x0705E09C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5800700, 0x01080200);
        COMBAT_DRAW_PAIR(0xF2000050, 0x010BC09C);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD3E8);
        break;
    }
    func_00145DF8(0);
}

void func_0014B8D0(MapOverlaySprite *sprite)
{
    if (!sprite->alpha || sprite->scale_x == 0 || sprite->scale_y == 0)
        return;
    if (!func_00145DE4((s32)D_801FD550[sprite->list])) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD550[sprite->list]);
        func_00145DD8((s32)D_801FD550[sprite->list]);
    }
    COMBAT_DRAW_PAIR(0xFA000000,
                     (u32)sprite->red << 24 | sprite->green << 16 | sprite->blue << 8 | sprite->alpha);
    ovl08_transform(&sprite->base);
    guScale(D_801FDA64, sprite->scale_x, sprite->scale_y, 1);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
    ovl08_depth(&sprite->base);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)sprite->colors);
    COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5101000, 0x80200);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xFD900000, (u32)sprite->indices);
    COMBAT_DRAW_PAIR(0xF5900100, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x070FF400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5800500, 0x01080200);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0107C07C);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD280);
    func_00145DF8(0);
}

void func_0014BCE4(Ovl08ScaledSprite *sprite)
{
    float matrix[4][4];
    if (sprite->scale_x == 0.0f || sprite->scale_y == 0.0f)
        return;
    ovl08_select_list(D_801FD5B0);
    ovl08_transform(&sprite->base);
    guScaleF(matrix, sprite->scale_x, sprite->scale_y, 1.0f);
    matrix[3][0] = sprite->x;
    matrix[3][1] = sprite->y;
    matrix[3][2] = 0;
    guMtxF2L(matrix, D_801FDA64);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
    ovl08_depth(&sprite->base);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(sprite->palette));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (!func_00145E04((s32)sprite->image)) {
        Ovl08Texture texture;
        ovl08_prepare_image(&texture, sprite->image, 4);
        func_0014AB50(&texture);
        func_00145DF8((s32)sprite->image);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD598);
}

void func_0014C004(Ovl08PointSprite *sprite)
{
    u32 index;
    ovl08_select_list(D_801FD658);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(sprite->palette));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (!func_00145E04((s32)sprite->image)) {
        Ovl08Texture texture;
        ovl08_prepare_image(&texture, sprite->image, 4);
        func_0014AB50(&texture);
        func_00145DF8((s32)sprite->image);
    }
    ovl08_transform(&sprite->base);
    ovl08_depth(&sprite->base);
    for (index = 0; index < 8; index++) {
        Ovl08PointSprite *base = (Ovl08PointSprite *)((u32)sprite + index * sizeof(Ovl08SpritePoint));
        Ovl08SpritePoint *point = base->points;
        if (point->alpha) {
            COMBAT_DRAW_PAIR(0xFA000000, point->alpha);
            guTranslate(D_801FDA64, point->x, point->y, 0);
            COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801FDA64++);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD640);
            COMBAT_DRAW_PAIR(0xD8380002, 0x40);
        }
    }
}

void func_0014C354(Ovl08ImageSprite *sprite)
{
    if (sprite->alpha) {
        ovl08_transform(&sprite->base);
        guTranslate(D_801FDA64, sprite->x, sprite->y, 0);
        COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
        ovl08_select_list(D_801FD6A8);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | sprite->alpha);
        ovl08_depth(&sprite->base);
        if (!func_00145E04((s32)sprite->image)) {
            Ovl08Texture texture;
            ovl08_prepare_image(&texture, sprite->image, 5);
            func_0014AB50(&texture);
            func_00145DF8((s32)sprite->image);
        }
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD598);
    }
}

static __inline__ void draw_indicator(MapIndicator *sprite)
{
    s32 x, y, palette_offset, digit;
    if (!sprite->alpha)
        return;
    ovl08_select_list(D_801FD6F8);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | sprite->alpha);
    ovl08_depth(&sprite->base);
    x = sprite->base.transform->x + 160;
    y = 120 - (sprite->base.transform->y + sprite->base.transform->scale_y * 34);
    if (!sprite->palette) {
        palette_offset = 0;
        digit = sprite->frame - 1;
    } else {
        palette_offset = 32;
        digit = sprite->frame - 10;
    }
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801F0B54 + palette_offset));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801F4010 + palette_offset));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000110, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (!func_00145E04((s32)(D_801F0B54 + 64))) {
        Ovl08Texture texture;
        texture.cursor = &g_display_list_cursor;
        texture.image = D_801F0B54 + 64;
        texture.format = 2;
        texture.size = 1;
        texture.width = 16;
        texture.height = 24;
        texture.palette = 0;
        texture.wrap_s = 2;
        texture.wrap_t = 2;
        texture.mask_s = 0;
        texture.mask_t = 0;
        texture.shift_s = 0;
        texture.shift_t = 0;
        func_0014AB50(&texture);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F4010 + 64));
        COMBAT_DRAW_PAIR(0xF5500080, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x070BF156);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5480C80, 0x01180200);
        COMBAT_DRAW_PAIR(0xF2000000, 0x010BC01C);
        func_00145DF8((s32)(D_801F0B54 + 64));
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = g_display_list_cursor++;
        u32 right = RECT_COORD(x + 9) << 12;
        u32 bottom = RECT_COORD(y + 12) | 0xE4000000;
        u32 left, top;
        rect->first = right | bottom;
        left = RECT_COORD(x - 7) << 12;
        top = RECT_COORD(y - 12);
        rect->second = left | top;
    }
    {
        CombatDrawCommand *origin = g_display_list_cursor++;
        s16 left;
        s32 top;
        u32 texture_s;
        origin->first = 0xE1000000;
        left = (x - 7) * 4;
        if (left < 0) {
            s32 dx = left * 8;
            texture_s = (u32)(0 - (dx <= 0 ? dx : 0)) << 16;
        } else {
            texture_s = 0;
        }
        origin->second = texture_s;
        top = (y - 12) * 4;
        if (top < 0) {
            s32 dy = (s16)top * 8;
            origin->second = texture_s | (u16)(-(dy <= 0 ? dy : 0));
        }
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = g_display_list_cursor++;
        u32 right = RECT_COORD(x + 4) << 12;
        u32 bottom = RECT_COORD(y + 1) | 0xE4000000;
        u32 left, top;
        rect->first = right | bottom;
        left = RECT_COORD(x - 4) << 12;
        top = RECT_COORD(y - 7) | 0x01000000;
        rect->second = left | top;
    }
    {
        CombatDrawCommand *origin = g_display_list_cursor++;
        s16 left;
        s32 top;
        u32 texture_s;
        s32 start_s = digit * 256;
        origin->first = 0xE1000000;
        left = (x - 4) * 4;
        if (left < 0) {
            s32 dx = left * 8;
            texture_s = (u32)(start_s - (dx <= 0 ? dx : 0)) << 16;
        } else {
            u32 coordinate = (u16)start_s;
            texture_s = coordinate << 16;
        }
        origin->second = texture_s;
        top = (y - 7) * 4;
        if (top < 0) {
            s32 dy = (s16)top * 8;
            origin->second = texture_s | (u16)(-(dy <= 0 ? dy : 0));
        }
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_0014C59C(void *opaque)
{
    draw_indicator(opaque);
}

static __inline__ void load_sprite_strip(Ovl08Texture *texture)
{
    texture->cursor = &g_display_list_cursor;
    texture->image = D_801F39A0 + 0x200;
    texture->format = 2;
    texture->size = 1;
    texture->width = 48;
    texture->height = 16;
    texture->palette = 0;
    texture->wrap_s = 2;
    texture->wrap_t = 2;
    texture->mask_s = 0;
    texture->mask_t = 0;
    texture->shift_s = 0;
    texture->shift_t = 0;
    func_0014AB50(texture);
}

void func_0014CC8C(Ovl08Sprite *sprite)
{
    Ovl08Texture texture;
    s32 x, y;
    s16 left;
    s32 top;
    u32 texture_s;
    CombatDrawCommand *origin;

    ovl08_sprite_setup(sprite, D_801FD740);
    x = sprite->transform->x + 160.0f;
    y = 120.0f - (sprite->transform->y + (sprite->offset + 32.0f) * sprite->transform->scale_y);
    load_sprite_strip(&texture);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = g_display_list_cursor++;
        u32 right = RECT_COORD(x + 18) << 12;
        u32 bottom = RECT_COORD(y + 14) | 0xE4000000;
        u32 left, top;
        rect->first = right | bottom;
        left = RECT_COORD(x + 2) << 12;
        top = RECT_COORD(y - 2);
        rect->second = left | top;
    }
    origin = g_display_list_cursor++;
    origin->first = 0xE1000000;
    left = (x + 2) * 4;
    if (left < 0) {
        s32 dx = left * 8;
        texture_s = (u32)(512 - (dx <= 0 ? dx : 0)) << 16;
    } else {
        texture_s = (u32)512 << 16;
    }
    origin->second = texture_s;
    top = (y - 2) * 4;
    if (top < 0) {
        s32 dy = (s16)top * 8;
        origin->second = texture_s | (u16)(-(dy <= 0 ? dy : 0));
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_0014D050(Ovl08Sprite *sprite)
{
    Ovl08Texture texture;
    s32 x, y;
    s16 left;
    s32 top;
    u32 texture_s;
    CombatDrawCommand *origin;

    ovl08_sprite_setup(sprite, D_801FD740);
    x = sprite->transform->x + 160.0f;
    y = 120.0f - (sprite->transform->y + (sprite->offset + 32.0f) * sprite->transform->scale_y);
    load_sprite_strip(&texture);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = g_display_list_cursor++;
        u32 right = RECT_COORD(x + 18) << 12;
        u32 bottom = RECT_COORD(y + 14) | 0xE4000000;
        u32 left, top;
        rect->first = right | bottom;
        left = RECT_COORD(x + 2) << 12;
        top = RECT_COORD(y - 2);
        rect->second = left | top;
    }
    origin = g_display_list_cursor++;
    origin->first = 0xE1000000;
    left = (x + 2) * 4;
    if (left < 0) {
        s32 dx = left * 8;
        texture_s = (u32)(0 - (dx <= 0 ? dx : 0)) << 16;
    } else {
        texture_s = (u32)0 << 16;
    }
    origin->second = texture_s;
    top = (y - 2) * 4;
    if (top < 0) {
        s32 dy = (s16)top * 8;
        origin->second = texture_s | (u16)(-(dy <= 0 ? dy : 0));
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_0014D410(Ovl08Sprite *sprite)
{
    Ovl08Texture texture;
    s32 x, y;
    s16 left;
    s32 top;
    u32 texture_s;
    CombatDrawCommand *origin;

    ovl08_sprite_setup(sprite, D_801FD740);
    x = sprite->transform->x + sprite->offset * sprite->transform->scale_x + 160.0f;
    y = 120.0f - (sprite->transform->y + (sprite->offset_y + 32.0f) * sprite->transform->scale_y);
    load_sprite_strip(&texture);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = g_display_list_cursor++;
        u32 right = RECT_COORD(x + 8) << 12;
        u32 bottom = RECT_COORD(y + 8) | 0xE4000000;
        u32 left, top;
        rect->first = right | bottom;
        left = RECT_COORD(x - 8) << 12;
        top = RECT_COORD(y - 8);
        rect->second = left | top;
    }
    origin = g_display_list_cursor++;
    origin->first = 0xE1000000;
    left = (x - 8) * 4;
    if (left < 0) {
        s32 dx = left * 8;
        texture_s = (u32)(1024 - (dx <= 0 ? dx : 0)) << 16;
    } else {
        texture_s = (u32)1024 << 16;
    }
    origin->second = texture_s;
    top = (y - 8) * 4;
    if (top < 0) {
        s32 dy = (s16)top * 8;
        origin->second = texture_s | (u16)(-(dy <= 0 ? dy : 0));
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_0014D7F0(Ovl08TileSprite *sprite)
{
    if (sprite->frame) {
        s32 offset, upper, lower;
        ovl08_sprite_setup((Ovl08Sprite *)sprite, D_801FD7E8);
        ovl08_transform(&sprite->base);
        guTranslate(D_801FDA64, 0, 32.0f, 0);
        COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
        offset = (sprite->frame - 1) * 16;
        COMBAT_DRAW_PAIR(0xFD48002F, (u32)(D_801F39A0 + 0x200));
        COMBAT_DRAW_PAIR(0xF5480C00, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        upper = ((offset + 16) * 4) & 0xFFF;
        lower = ((offset + 31) * 4) & 0xFFF;
        COMBAT_DRAW_PAIR(0xF4000000 | upper, 0x070BC000 | lower);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5480C00, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000000 | upper, 0xBC000 | lower);
        COMBAT_DRAW_PAIR(0xF2000000, 0xBC03C);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD7D0);
    }
}

void func_0014DB78(Ovl08FadeSprite *sprite)
{
    if (sprite->alpha) {
        ovl08_select_list(D_801FD658);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | sprite->alpha);
        ovl08_depth(&sprite->base);
        ovl08_transform(&sprite->base);
        guTranslate(D_801FDA64, 0, sprite->offset_y + 24.0f, 0);
        COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_80214EAC + sprite->palette * 32));
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            Ovl08Texture texture;
            texture.cursor = &g_display_list_cursor;
            texture.image = D_80214A6C + sprite->frame * 512;
            texture.format = 2;
            texture.size = 0;
            texture.height = texture.width = 32;
            texture.palette = 0;
            texture.wrap_t = texture.wrap_s = 2;
            texture.mask_t = texture.mask_s = 0;
            texture.shift_t = texture.shift_s = 0;
            func_0014AB50(&texture);
        }
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD878);
        func_00145DF8(0);
    }
}
