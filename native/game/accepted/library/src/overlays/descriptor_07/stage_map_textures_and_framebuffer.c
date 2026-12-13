/*
 * Stage map texture loading and framebuffer snapshots.
 *
 * TextureHeader precedes the pixels. For indexed images, the palette
 * can follow the pixel data. Keep the size code, row packing and palette
 * offset in agreement when replacing a texture. D_8018F480 tracks the
 * palette mode used when emitting display list commands.
 *
 * The separate snapshot at D_801F3620 uses a fixed 320 by 240 image.
 * Match its allocation and copy size if changing the dimensions.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/chapter_card.h"
#include "game/combat_draw_commands.h"
#include "game/stage_map_draw.h"

typedef struct {
    u8 header[2];
    u8 format;
    u8 size;
    u16 width;
    u16 height;
} TextureHeader;

extern u32 D_801EEB90[];
extern u8 D_8018F480;
extern void *D_801F3620;
extern void *D_800C4BB8;
extern CombatDrawCommand D_80186BD0[];
extern CombatDrawCommand D_80186D90[];
extern s16 D_800E7A36;
extern s16 D_800E7A38;
extern s16 D_800E7A3A;
extern s16 D_800E7A3C;

extern void *func_000016C4(void *ptr);
extern void func_0004b7c0(CombatDrawCommand **, const void *, u32, u32, u32, u32,
                          u32, u32, float, float, float, float);

static int func_0013466C(const TextureHeader *image);

/* === Texture transfer and palette commands === */
#define FIELD COMBAT_DRAW_FIELD
/* DXT rounds 2048 / words up with a divisor of at least one. Clamp the last index to 2047. */
#define MAX_ONE(n) ((n) < 1 ? 1 : (n))
#define DXT(n) ((2048 + MAX_ONE(n) - 1) / MAX_ONE(n))
#define LAST_TEXEL(n) ((n) < 2047 ? (n) : 2047)
#define TILE_MASKS(tile) ((tile) | FIELD(wrap_t, 18, 2) | FIELD(mask_t, 14, 4) | FIELD(wrap_s, 8, 2) | FIELD(mask_s, 4, 4))
/* Round the render stride up to eight byte units and encode tile bounds in quarter pixels. */
#define LOAD_TEXTURE(load_size, render_size, words, last, line_bytes) { \
    COMBAT_DRAW_PAIR(0xFD000000 | FIELD(format, 21, 3) | ((load_size) << 19), (u32)pixels); \
    COMBAT_DRAW_PAIR(0xF5000000 | FIELD(format, 21, 3) | ((load_size) << 19) | 0x40, \
                     TILE_MASKS(0x07000000)); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 | FIELD(LAST_TEXEL(last), 12, 12) | FIELD(DXT(words), 0, 12)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000000 | FIELD(format, 21, 3) | ((render_size) << 19) | \
                     FIELD(((line_bytes) + 7) >> 3, 9, 9) | 0x40, TILE_MASKS(0x01000000)); \
    COMBAT_DRAW_PAIR(0xF2000000, 0x01000000 | FIELD((width - 1) * 4, 12, 12) | \
                     FIELD((height - 1) * 4, 0, 12)); \
}

/* Fetch the image by key, group and index, then emit its tile and palette commands. */
void stage_map_load_texture(u32 key, s32 group, s32 index)
{
    TextureHeader *image = boot_command_stream_dispatch(key, group, -3, index);
    u32 width;
    u32 height;
    u32 format;
    u8 *pixels;
    u16 extent;
    s32 mask_s;
    s32 mask_t;
    s32 wrap_s, wrap_t;

    width = image->width;
    /* Translate the header format through the command format table. */
    format = D_801EEB90[image->format];
    height = image->height;
    pixels = (u8 *)(image + 1);
    /* Count doublings to cover each dimension for the S and T masks. */
    mask_s = 0;
    extent = 1;
    while (extent < width) {
        mask_s++;
        extent += extent;
    }
    mask_t = 0;
    extent = 1;
    while (extent < height) {
        mask_t++;
        extent += extent;
    }
    wrap_s = 0;
    wrap_t = 0;
    /*
     * Size codes 0 through 3 represent 4, 8, 16 and 32 bits per pixel.
     * The first two pack four or two pixels into each 16 bit load unit.
     */
    switch (image->size) {
    case 0:
        LOAD_TEXTURE(2, 0, width / 16, ((width * height + 3) >> 2) - 1, width >> 1);
        break;
    case 1:
        LOAD_TEXTURE(2, 1, width / 8, ((width * height + 1) >> 1) - 1, width);
        break;
    case 2:
        LOAD_TEXTURE(2, 2, width / 4, width * height - 1, width * 2);
        break;
    case 3:
        LOAD_TEXTURE(3, 3, width / 2, width * height - 1, width * 2);
        break;
    }
    stage_map_setup_texture_palette((u8 *)image);
}

/* Select palette lookup for header format 2 and load a palette only for nonzero img[1]. */
void stage_map_setup_texture_palette(u8 *img)
{
    if (((TextureHeader *)img)->format == 2) {
        if (D_8018F480 < 2) {
            D_8018F480 = 2;
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        }
        if (img[1] != 0) {
            CombatDrawCommand *g = g_display_list_cursor++;
            g->first = 0xFD100000;
            /* Skip the eight byte header and the packed rows to reach the palette. */
            g->second = (u32)(img + (func_0013466C((TextureHeader *)img) + 8));
            COMBAT_DRAW_PAIR(0xE8000000, 0);
            COMBAT_DRAW_PAIR(0xF5000100, 0x7000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF0000000, (img[1] << 14) | 0x7000000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    } else if ((D_8018F480 == 2) | (D_8018F480 == 0)) {
        D_8018F480 = 1;
        COMBAT_DRAW_PAIR(0xE3001001, 0);
    }
}

/* Return pixel bytes, truncating each row before multiplication by height. */
static int func_0013466C(const TextureHeader *image)
{
    return (((u32)image->width << image->size) >> 1) * image->height;
}

/* === Framebuffer snapshots === */
/* Copy 320 * 240 * 2 bytes from the current framebuffer into the existing allocation. */
void stage_map_copy_framebuffer(void)
{
    bcopy(D_800C4BB8, D_801F3620, 0x25800);
}

/* Free the snapshot if present and clear the shared pointer. */
void stage_map_free_framebuffer_copy(void)
{
    if (D_801F3620 != 0) {
        func_000016C4(D_801F3620);
        D_801F3620 = 0;
    }
}

/* Draw the supplied 320 by 240 image between the two fixed display lists. */
void func_001346F0(void *image)
{
    CombatDrawCommand *cmd;
    u32 render, texture, list, filter;
    u32 *filter_word;

    render = 0xE2001E01;
    texture = 0xE3001201;
    cmd = gTitleCardDisplayListCursor;
    list = (u32)D_80186BD0;
    filter = 0x2000;

    cmd[0].first = 0xDE000000;
    cmd[0].second = list;
    cmd[1].first = render;
    cmd[1].second = 0;
    cmd[2].first = texture;
    /* KMC barrier: preserves display-list command scheduling. */
    do {
        filter_word = &cmd[2].second;
    } while (0);
    *filter_word = filter;

    gTitleCardDisplayListCursor = cmd + 1;
    gTitleCardDisplayListCursor = cmd + 2;
    gTitleCardDisplayListCursor = cmd + 3;
    func_0004b7c0(&g_display_list_cursor, image, 0, 2, 320, 240, 40, 40,
                  D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C);

    cmd = g_display_list_cursor++;
    cmd->first = 0xDE000000;
    cmd->second = (u32)D_80186D90;
}
