#include "common/types.h"
#include "game/boot_memory_copy.h"
#include "game/camera_f63_view.h"
#include "game/combat_draw_commands.h"
#include "game/dispatch_transform.h"
#include "game/dispatch_view.h"
#include "game/loader_2447a0_texture.h"
#include "game/ovl00_image_layout.h"
#include "game/resource_dispatcher_types.h"

typedef struct {
    DispatchMatrix matrix;
    DispatchMatrix *history[3];
    u8 *image;
    TextureHeader *source;
    u8 fields54[0x820 - 0x54], opacity[3], field823;
    s32 next, elapsed, duration;
    u8 fields830[11], reversed, mode, alpha;
} DispatchImages;

extern const double D_80243C90;
extern u8 *D_8022A970;
extern DispatchImages *g_cutscene_dispatch_state;
extern void *D_80197178;
extern u8 D_8022A9F0[];
extern const double D_80243C98;
extern const double D_80243CA0;
extern const double D_80243CA8;
extern float D_8022A984;
extern float D_8022A988;
extern float D_8022A98C;

void *resource_alloc(u32 bytes);
void func_002B5044(void *image, s8 format, s8 size, s16 width, u16 height);
s32 func_0029BA30(s32 pixel);
void func_001FA714(u8 *image, s16 x, s16 y, s16 size, void *commands, void *matrices, void *vertices);
void func_0029A930(s16 layer, u8 front);
void func_002B555C(void);
void guScale(void *matrix, float x, float y, float z);
float func_0002d3e0(float, float);

static void func_002B24F0(u32 *pixel, s32 width, s32 height);
static void func_002B25DC(u32 *pixel, s32 width, s32 height, s32 radius_x, s32 radius_y,
                   s32 center_alpha, s32 max_alpha);

void func_002B2174(s16 *pixels, s32 width, s32 height)
{
    s32 count = width * height;
    s32 index;

    for (index = 0; index < count; index++, pixels++) {
        s32 value = *pixels;
        *pixels = value | 1;
    }
}

void func_002B21B4(s16 left, s16 top, s16 right, s16 bottom, s16 *pixels, s16 *destination)
{
    s16 width = right - left;
    s16 row;
    s32 index;
    s16 *output = destination;
    s32 pixel_count = 320;
    index = 0;
    pixel_count *= 240;
    for (; index < pixel_count; index++) {
        s32 pixel = pixels[index];
        pixels[index] = pixel | 1;
    }
    pixels += top * 320;
    for (row = 0; row < bottom - top; row++) {
        memcpy_aligned(output, pixels + left, width * 2);
        output += width;
        pixels += 320;
    }
}

void *func_002B22A4(s32 unused, s32 alpha)
{
    TextureHeader *source;
    TextureHeader *image;
    s32 width;
    s32 height;
    s32 row;
    s32 column;
    const u8 *source_pixels;
    u32 *pixels;
    s32 texture_width;
    double scaled_width;
    float radius_x;
    float radius_y;

    D_8022A970[0x83D] = alpha;
    source = (TextureHeader *)((DispatchImages *)D_8022A970)->image;
    ((DispatchImages *)D_8022A970)->source = source;
    width = source->width >> 1;
    height = source->height >> 1;
    image = resource_alloc(height * func_00201E38(3, width) + 8);
    ((DispatchImages *)D_8022A970)->image = (u8 *)image;
    func_002B5044(image, 0, 3, width, height);
    pixels = (u32 *)(image + 1);
    image->first[0] = '7';
    source_pixels = (const u8 *)(source + 1);

    for (row = 0; row < height; row++) {
        u32 *out;
        const u16 *in;
        u32 stride;

        column = 0;
        out = pixels + ((row * func_00201E38(3, width)) >> 2);
        stride = func_00201E38(2, source->width) << 1;
        /* Both scopes affect how KMC weights the input cursor across calls. */
        do {
            do {
                in = (const u16 *)(source_pixels + row * stride);
                for (; column < width; column++) {
                    *out++ = func_0029BA30(*in);
                    in += 2;
                }
            } while (0);
        } while (0);
    }

    pixels = (u32 *)(image + 1);
    texture_width = func_00201E9C(3, width);
    scaled_width = texture_width;
    if (texture_width < 0)
        scaled_width += D_80243C90;
    radius_x = (float)scaled_width * 0.5f;
    radius_y = (float)height * 0.58f;
    func_002B25DC(pixels, func_00201E9C(3, width), height, radius_x, radius_y, 400, alpha);

    /* End the first use so KMC recomputes the pixel address for this call. */
    pixels = 0;
    pixels = (u32 *)(image + 1);
    func_002B24F0(pixels, func_00201E9C(3, width), height);
    return image;
}

static void func_002B24F0(u32 *pixel, s32 width, s32 height)
{
    s32 half_width = width / 2;
    s32 half_height = height / 2;
    s32 x, y, inset;

    for (y = -half_height; y < height - half_height; y++) {
        for (x = -half_width; x < width - half_width; x++, pixel++) {
            u32 alpha = *pixel & 255;
            for (inset = 0; inset < 16; inset++) {
                if (half_height - inset < (y >= 0 ? y : -y) ||
                    half_width - inset < (x >= 0 ? x : -x)) {
                    if (inset * 16U < alpha)
                        alpha = inset * 16;
                    break;
                }
            }
            if (inset < 8)
                *pixel = (*pixel & ~255U) + alpha;
        }
    }
}

static void func_002B25DC(u32 *pixel, s32 width, s32 height, s32 radius_x, s32 radius_y,
                   s32 center_alpha, s32 max_alpha)
{
    s32 x, y;
    s32 left = -width / 2, top = -height / 2;
    s32 right = left + width, bottom = top + height;
    s32 alpha = 0;
    s32 squared_x = radius_x * radius_x;
    s32 squared_y = radius_y * radius_y;
    s32 product = radius_x * radius_y;
    float slope = 0.0f;

    for (y = top; y < bottom; y++) {
        for (x = left; x < right; x++) {
            if ((x == 0) & (y == 0))
                alpha = center_alpha;
            else if (x == 0)
                slope = 10000.0f;
            else if (y == 0)
                slope = 0.0f;
            else
                slope = (float)y / x;
            if ((x != 0) | (y != 0)) {
                float distance_squared = y * y + x * x;
                float edge_x = product /
                    __builtin_sqrtf(squared_y + squared_x * slope * slope);
                float edge_y = edge_x * slope;
                float edge_squared = edge_y * edge_y + edge_x * edge_x;
                distance_squared = edge_squared - distance_squared;
                if (distance_squared < 0.0f) {
                    alpha = 0;
                } else {
                    edge_squared = distance_squared / edge_squared;
                    alpha = edge_squared * center_alpha;
                }
            }
            if (alpha > max_alpha)
                alpha = max_alpha;
            *pixel = (alpha & 255) + (*pixel & ~255U);
            pixel++;
        }
    }
}

#define PIPE_SYNC() COMBAT_DRAW_PAIR(0xE7000000, 0)
#define POP_MATRIX() COMBAT_DRAW_PAIR(0xD8380002, 64)
#define WHITE(alpha) COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (alpha))
#define LOAD_MATRIX() COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++)
#define COMBINE_HISTORY() COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF67B)

static __inline__ void draw_image(u8 *data)
{
    SingleImageHeader *image = (SingleImageHeader *)data;
    func_001FA714(data, -(s32)image->width / 2, -(s32)image->height / 2,
                  image->size_code, &g_display_list_cursor, &D_801969B0, &D_80197178);
}

s32 func_002B2868(u8 *image)
{
    s32 index;
    if (!g_cutscene_dispatch_state) return 0;
    PIPE_SYNC();
    if (g_cutscene_dispatch_state->next > 0 && !g_cutscene_dispatch_state->reversed) {
        PIPE_SYNC();
        COMBINE_HISTORY();
        PIPE_SYNC();
        for (index = 0; index < g_cutscene_dispatch_state->next; index++) {

            if (index >= g_cutscene_dispatch_state->next - 3 && g_cutscene_dispatch_state->history[index % 3]) {
                PIPE_SYNC();
                WHITE(g_cutscene_dispatch_state->opacity[index % 3]);
                PIPE_SYNC();
                memcpy_aligned(D_801969B0, g_cutscene_dispatch_state->history[index % 3], sizeof(DispatchMatrix));
                PIPE_SYNC();
                LOAD_MATRIX();
                PIPE_SYNC();
                draw_image(image);
                PIPE_SYNC();
                POP_MATRIX();
                PIPE_SYNC();
            }
        }
    }
    PIPE_SYNC();
    WHITE(255);
    PIPE_SYNC();

    if (g_cutscene_dispatch_state->duration > 0) {
        s32 opacity;
        DispatchImages *state = g_cutscene_dispatch_state;
        if (state->reversed) {
            opacity = (255 - state->alpha) * (state->duration - state->elapsed) / state->duration + state->alpha;
        } else {
            opacity = (255 - state->alpha) * state->elapsed / state->duration + state->alpha;
        }
        PIPE_SYNC();
        WHITE(opacity);
        PIPE_SYNC();
    } else if (g_cutscene_dispatch_state->duration == -1 && g_cutscene_dispatch_state->reversed) {
        PIPE_SYNC();
        WHITE(g_cutscene_dispatch_state->alpha);
        PIPE_SYNC();
    }
    memcpy_aligned(D_801969B0, g_cutscene_dispatch_state, 64);
    PIPE_SYNC();
    LOAD_MATRIX();
    PIPE_SYNC();
    WHITE(1);
    PIPE_SYNC();
    COMBAT_DRAW_PAIR(0xFCFFE7FF, 0xFFCCF279);
    PIPE_SYNC();
    PIPE_SYNC();
    if (g_cutscene_dispatch_state->image == image) {
        PIPE_SYNC();
        guScale(D_801969B0, 2.0f, 2.0f, 2.0f);
        PIPE_SYNC();
        LOAD_MATRIX();
        PIPE_SYNC();
        draw_image(image);
        PIPE_SYNC();
        POP_MATRIX();
        PIPE_SYNC();
    } else {
        PIPE_SYNC();
        draw_image(image);
        PIPE_SYNC();
    }
    PIPE_SYNC();
    WHITE(255);
    PIPE_SYNC();
    COMBINE_HISTORY();

    if (g_cutscene_dispatch_state->next > 0 && g_cutscene_dispatch_state->reversed) {
        for (index = g_cutscene_dispatch_state->next; index >= 0; index--) {

            if (index == g_cutscene_dispatch_state->next - 4) break;
            if (g_cutscene_dispatch_state->history[index % 3]) {
                PIPE_SYNC();
                POP_MATRIX();
                PIPE_SYNC();
                WHITE(g_cutscene_dispatch_state->opacity[index % 3]);
                memcpy_aligned(D_801969B0, g_cutscene_dispatch_state->history[index % 3], sizeof(DispatchMatrix));
                PIPE_SYNC();
                LOAD_MATRIX();
                PIPE_SYNC();
                draw_image(image);
            }
        }
    }
    PIPE_SYNC();
    POP_MATRIX();
    PIPE_SYNC();
    func_0029A930(1, 1);
    PIPE_SYNC();
    memcpy_aligned(D_801969B0, g_cutscene_dispatch_state, 64);
    PIPE_SYNC();
    LOAD_MATRIX();
    PIPE_SYNC();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A9F0);
    PIPE_SYNC();
    func_002B555C();
    PIPE_SYNC();
    POP_MATRIX();
    return 0;
}

void func_002B3300(CamF63 *camera)
{
    float x = camera->eye[0] - camera->at[0];
    float y = camera->eye[1] - camera->at[1];
    float z = camera->eye[2] - camera->at[2];
    float xy = __builtin_sqrtf(y * y + x * x);
    float zy = __builtin_sqrtf(z * z + y * y);
    float xz = __builtin_sqrtf(x * x + z * z);

    double scale;

    scale = D_80243C98;
    D_8022A984 = func_0002d3e0(xy, z) * scale / D_80243CA0 + D_80243CA8;
    D_8022A988 = func_0002d3e0(zy, x) * scale / D_80243CA0 + D_80243CA8;
    D_8022A98C = func_0002d3e0(xz, y) * scale / D_80243CA0 + D_80243CA8;
}
