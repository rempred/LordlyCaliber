#include "common/types.h"

typedef struct {
    u16 *texture, *icons, *alternate;
    u8 pad0C[0x26];
    u8 first_y[24], second_y[24];
    u8 first_step[24], second_step[24];
    u8 first_direction, second_direction;
    void *texture_address, *value_texture_address;
} SquadScreen;

extern SquadScreen *D_801ED5C0;
extern int D_801F0B98, D_801F0B7C;
extern u16 D_801ED5D0[], D_801F39B0[];
extern u8 *D_801ED5B8, *D_801ED5BC;
extern int D_801F3678, D_801F3684, D_801F0B9C, D_801F0D7C;
extern u8 D_801F3A48;

void *resource_alloc(u32 bytes);
void *resource_load_decompressed(u32 key);
u32 func_00022e60(void);

static inline unsigned half_rgb(unsigned color)
{
    return (((color & 0xF800) / 2) & 0xF800) |
           (((color & 0x07C0) / 2) & 0x07C0) |
           (((color & 0x003E) / 2) & 0x003E);
}

static inline unsigned gray_rgb(unsigned color)
{
    int gray = (int)((color >> 11) + ((color & 0x7C0) >> 6) + ((color & 0x3E) >> 1)) / 3;
    return (gray << 11) + (gray << 6) + (gray << 1);
}

#define DIM_TEXTURE(field, start) { \
    source = D_801ED5C0->field; \
    for (i = (start); i < (start) + 512; i++) { \
        unsigned color = *source; \
        packed = half_rgb(color) | (color & 1); \
        D_801ED5B8[i * 2] = packed >> 8; \
        D_801ED5B8[i * 2 + 1] = packed; \
        source++; \
    } \
}

#define GRAY_TEXTURE(field, start) { \
    source = D_801ED5C0->field; \
    for (i = (start); i < (start) + 512; i++) { \
        unsigned color = *source; \
        packed = gray_rgb(color); \
        if (color & 1) packed |= 1; \
        D_801ED5BC[i * 2] = packed >> 8; \
        D_801ED5BC[i * 2 + 1] = packed; \
        source++; \
    } \
}

void func_0013581C(void)
{
    int i;
    u16 packed;
    u16 *source;

    D_801ED5C0 = resource_alloc(sizeof(SquadScreen));
    D_801ED5C0->texture = resource_load_decompressed(0x01DBB2AC);
    D_801ED5C0->icons = resource_load_decompressed(0x01DB47A0);
    D_801ED5C0->alternate = resource_load_decompressed(0x01DC3320);
    D_801ED5C0->texture_address = resource_load_decompressed(0x01DB3672);
    D_801ED5C0->value_texture_address = resource_load_decompressed(0x01DC3064);
    for (i = 0; i < 24; i++) {
        D_801ED5C0->first_y[i] = D_801F0B98 + 92;
        D_801ED5C0->second_y[i] = D_801F0B7C + 92;
        D_801ED5C0->first_step[i] = ((int)func_00022e60() % 3) * 3 + 10;
        D_801ED5C0->second_step[i] = ((int)func_00022e60() % 3) * 3 + 10;
    }
    D_801ED5C0->first_direction = 0;
    D_801ED5C0->second_direction = 0;
    for (i = 0; i < 48; i++) {
        if ((i & 15) == 0)
            D_801F39B0[i] = 0;
        else
            D_801F39B0[i] = half_rgb(D_801ED5D0[i]) | 1;
    }
    for (i = 48; i < 64; i++) {
        D_801F39B0[i] = gray_rgb(D_801ED5D0[i - 48]);
        if (D_801F39B0[i] != 0)
            D_801F39B0[i] |= 1;
    }
    D_801ED5B8 = resource_alloc(3072);
    DIM_TEXTURE(texture, 0);
    DIM_TEXTURE(alternate, 512);
    DIM_TEXTURE(icons, 1024);
    D_801ED5BC = resource_alloc(3072);
    GRAY_TEXTURE(texture, 0);
    GRAY_TEXTURE(alternate, 512);
    GRAY_TEXTURE(icons, 1024);
    D_801F3678 = 0;
    D_801F3684 = 0;
    D_801F3A48 = 0;
    D_801F0B9C = -1;
    D_801F0D7C = -1;
}
