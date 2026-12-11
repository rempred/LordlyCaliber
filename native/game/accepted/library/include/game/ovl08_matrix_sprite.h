#ifndef OB64_OVL08_MATRIX_SPRITE_H
#define OB64_OVL08_MATRIX_SPRITE_H
#include "game/ovl08_sprite.h"

typedef struct {
    u16 field_00;
    u8 format, size;
    u16 width, height;
    u8 pixels[1];
} Ovl08Image;

typedef struct {
    s32 callback;
    Ovl08Transform *transform;
} Ovl08SpriteBase;

typedef struct {
    u8 alpha, pad[3];
    float x, y;
} Ovl08SpritePoint;

typedef struct {
    Ovl08SpriteBase base;
    Ovl08Image *image;
    void *palette;
    Ovl08SpritePoint points[8];
} Ovl08PointSprite;

typedef struct {
    Ovl08SpriteBase base;
    s8 offset_y;
    u8 alpha, frame, palette;
} Ovl08FadeSprite;

extern u8 (*D_801FDA64)[64];
extern CombatDrawCommand D_801FD598[], D_801FD5B0[], D_801FD640[], D_801FD658[];
extern CombatDrawCommand D_801FD6A8[], D_801FD7D0[], D_801FD7E8[], D_801FD878[];
extern void guScaleF(float matrix[4][4], float x, float y, float z);
extern void guMtxF2L(float matrix[4][4], void *fixed);
extern void guTranslate(void *matrix, float x, float y, float z);

static __inline__ void ovl08_select_list(CombatDrawCommand *list)
{
    if (!func_00145DE4((s32)list)) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)list);
        func_00145DD8((s32)list);
    }
}

static __inline__ void ovl08_depth(Ovl08SpriteBase *base)
{
    func_00145E18(D_801FDA5A);
    if (D_801FDA5A) {
        COMBAT_DRAW_PAIR(0xEE000000, (u32)base->transform->depth << 16);
    }
}

static __inline__ void ovl08_transform(Ovl08SpriteBase *base)
{
    float matrix[4][4];
    guScaleF(matrix, base->transform->scale_x, base->transform->scale_y, 1.0f);
    {
        /* The retail sequence fetches the transform pointer once for each coordinate. */
        Ovl08Transform *volatile *transform = &base->transform;
        float x = (*transform)->x;
        float y = (*transform)->y;
        matrix[3][0] = x;
        matrix[3][1] = y;
        matrix[3][2] = 0;
    }
    guMtxF2L(matrix, D_801FDA64);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801FDA64++);
}

static __inline__ void ovl08_palette16(void *palette)
{
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static __inline__ void ovl08_prepare_image(Ovl08Texture *texture, Ovl08Image *image, u8 mask)
{
    texture->cursor = &g_display_list_cursor;
    texture->image = image->pixels;
    texture->format = image->format;
    texture->size = image->size;
    texture->width = image->width;
    texture->height = image->height;
    texture->palette = 0;
    texture->wrap_s = 1;
    texture->wrap_t = 1;
    texture->mask_s = mask;
    texture->mask_t = mask;
    texture->shift_s = 0;
    texture->shift_t = 0;
}
void func_0014DB78(Ovl08FadeSprite *sprite);
#endif
