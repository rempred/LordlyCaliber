#include "game/ovl06_texture.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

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
typedef struct { void *reserved[4]; Vertex *vertices; } FrameBuffers;
extern FrameBuffers *g_active_frame_buffers;
extern u16 D_800E79E0;
extern u8 D_801B4890[];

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
