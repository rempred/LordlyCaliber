#ifndef OB64_OVL08_SPRITE_H
#define OB64_OVL08_SPRITE_H
#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct {
    CombatDrawCommand **cursor;
    u8 *image;
    u16 width, height;
    u8 format, size, palette, wrap_s, wrap_t, mask_s, mask_t, shift_s, shift_t;
} Ovl08Texture;

typedef struct {
    float x, y, scale_x, scale_y;
    u16 field_10, depth;
} Ovl08Transform;

typedef struct {
    u32 callback;
    Ovl08Transform *transform;
    s16 offset, offset_y;
} Ovl08Sprite;

extern CombatDrawCommand D_801FD740[];
extern u8 D_801FDA5A;
extern u8 *D_801F39A0;
void func_00145DD8(s32 list);
s32 func_00145DE4(s32 list);
void func_00145DF8(s32 image);
s32 func_00145E04(s32 image);
void func_00145E18(s32 enabled);
void func_0014AB50(Ovl08Texture *texture);

static __inline__ void ovl08_sprite_setup(Ovl08Sprite *sprite, CombatDrawCommand *setup)
{
    if (!func_00145DE4((s32)setup)) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)setup);
        func_00145DD8((s32)setup);
    }
    func_00145E18(D_801FDA5A);
    if (D_801FDA5A) {
        COMBAT_DRAW_PAIR(0xEE000000, (u32)sprite->transform->depth << 16);
    }
    if (!func_00145E04((s32)D_801F39A0)) {
        u8 *image = D_801F39A0;
        COMBAT_DRAW_PAIR(0xFD100000, (u32)image);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_00145DF8((s32)image);
    }
}

static __inline__ void ovl08_set_sprite_texture(Ovl08Texture *texture)
{
    texture->cursor = &g_display_list_cursor;
    texture->image = D_801F39A0 + 0x200;
    texture->width = 48;
    texture->height = 16;
    texture->format = 2;
    texture->size = 1;
    texture->palette = 0;
    texture->wrap_s = 2;
    texture->wrap_t = 2;
    texture->mask_s = 0;
    texture->mask_t = 0;
    texture->shift_s = 0;
    texture->shift_t = 0;
}
#endif
