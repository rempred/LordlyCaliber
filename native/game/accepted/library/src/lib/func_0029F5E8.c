#include "common/types.h"
#include "game/loader_scene.h"
#include "game/cutscene_scene.h"
#include "game/combat_draw.h"
#include "game/loader_2447a0_texture.h"
#include "game/dispatch_view.h"

typedef struct LoaderSpriteEntry {
    u8 channels[16], deltas[16];
    void *callback;
    int x, y, slot, sourceArt, record, delay, frame;
    short field40, sequence, field44, field46, field48;
    u8 layer, field4B, selector;
} SpriteEntry;

typedef union {
    TextureHeader texture;
    struct { u16 tag, type; } words;
} DrawImage;

extern s16 D_80220E70, D_80220E72, D_80220E74;
extern CombatDrawVertex *D_80197178;
typedef struct {
    int a, b, c, d, e, f;
    float sx, sy;
    u8 index;
} KeyOut2A3;

extern int func_002A3030(int owner, int animation, u32 key, int id, KeyOut2A3 *output);
extern void *func_002A2718(int id, u32 *index, u8 *palette, int side, u8 kind);
extern void guScale(void *matrix, float x, float y, float z);

#define WIDTH(img) func_00201E9C((img)->texture.format, (img)->texture.width)
#define FIELD COMBAT_DRAW_FIELD
#define PAIR COMBAT_DRAW_PAIR

int func_0029F5E8(SpriteEntry *entry, u8 alpha, u8 slot)
{
    KeyOut2A3 decoded;
    int index;
    SpriteEntry *actor = entry;
    int frame, sourceArt;
    DrawImage *image, *companion;
    int u0, u1, strip, row;
    int nextAccumulated, nextRow, nextRemaining;
    int xStart, xEnd;

    frame = actor->frame;
    sourceArt = actor->sourceArt;
    /* Keep strip state local to the draw loop so KMC preserves its spill layout. */
    {
        int stride, remaining, top, flags, capacity, accumulated;
        u8 *pixels;
        for (index = 0; index < 0xFFFFFF; index++) {
            companion = 0;
            if (!func_002A3030(sourceArt, frame, index, actor->selector, &decoded)) {
                return 0;
            }
            pixels = func_002A2718(sourceArt, (u32 *)&decoded.a, 0, actor->slot, actor->selector);
            image = (DrawImage *)pixels;
            stride = func_00201E38(image->texture.format, image->texture.width);
            PAIR(0xE7000000, 0);
            if (image->words.type == 2) {
                companion = (DrawImage *)((pixels + sizeof(*image)) + stride * image->texture.height);
                capacity = 4096 / (int)(stride + func_00201E38(companion->texture.format, companion->texture.width));
            } else {
                capacity = 4096 / stride;
                PAIR(0xFC62FE03, 0x1F0CF3FD);
            }

            {
                u8 *color = g_cutscene_scene_manager->field_1BB4[slot];
                u16 intensity, opacity;
                u16 product = alpha * actor->channels[index];
                intensity = product;
                opacity = (u32)intensity / 255u;
                intensity = opacity;
                if (color) {
                    intensity = color[4];
                }
                if (color) {
                    int red, green, blue;
                    u32 packed;
                    red = (int)intensity * D_80220E70 / 255;
                    green = (int)intensity * D_80220E72 / 255;
                    blue = (int)intensity * D_80220E74 / 255;
                    packed = FIELD(red, 24, 8) |
                             FIELD(green, 16, 8) |
                             FIELD(blue, 8, 8) | (opacity & 255);
                    PAIR(0xFA000000, packed);
                } else {
                    CombatDrawCommand *command = g_display_list_cursor;
                    u32 red, green, blue;
                    /* KMC barrier: preserve the command and color load order. */
                    do { command->first = 0xFA000000; } while (0);
                    red = (u8)D_80220E70;
                    /* KMC barrier: preserve the command and color load order. */
                    do { g_display_list_cursor = command + 1; } while (0);
                    green = (u8)D_80220E72;
                    blue = (u8)D_80220E74;
                    command->second = (((red << 24) | (green << 16)) | (blue << 8)) | (u8)intensity;
                }
            }
            remaining = image->texture.height;
            xStart = decoded.b;
            top = -decoded.c;
            xEnd = decoded.d + xStart;
            flags = decoded.f;
            if (flags & 1) {
                u0 = decoded.d - 1;
                u1 = 0;
            } else {
                u0 = 0;
                u1 = decoded.d - 1;
            }
            accumulated = 0;
            guScale(D_801969B0, decoded.sx, decoded.sy, 1.0f);
            PAIR(0xDA380000, (u32)D_801969B0++);
            strip = capacity;
            if (remaining < strip) strip = remaining;
            if (!(flags & 2)) row = 0;
            else row = remaining - strip;
            for (;;) {
                if (!(flags & 2)) {
                    int y = top - accumulated;
                    int bottomY, nextY;
                    func_002103EC(D_80197178, (short)xStart, (short)y, (short)u0, (short)row);
                    func_002103EC(D_80197178 + 1, (short)(xEnd - 1), (short)y, (short)u1, (short)row);
                    nextY = y + 1;
                    bottomY = (short)(nextY - strip);

                    func_002103EC(D_80197178 + 2, (short)xStart, bottomY, (short)u0, (short)(row + strip - 1));
                    func_002103EC(D_80197178 + 3, (short)(xEnd - 1), bottomY, (short)u1, (short)(row + strip - 1));
                } else {
                    int y = top - accumulated;
                    int bottomY, nextY;

                    func_002103EC(D_80197178, (short)xStart, (short)y, (short)u0, (short)(row + strip - 1));
                    func_002103EC(D_80197178 + 1, (short)(xEnd - 1), (short)y, (short)u1, (short)(row + strip - 1));
                    nextY = y + 1;
                    bottomY = (short)(nextY - strip);

                    func_002103EC(D_80197178 + 2, (short)xStart, bottomY, (short)u0, (short)row);
                    func_002103EC(D_80197178 + 3, (short)(xEnd - 1), bottomY, (short)u1, (short)row);
                }

                PAIR(0x01004008, (u32)D_80197178);
                D_80197178 += 4;
                if (!companion) {
                    int width = WIDTH(image);
                    func_001FCB28(pixels + 8, image->texture.type, image->texture.format,
                                  width, strip, 0, row, WIDTH(image) - 1, row + strip - 1,
                                  0, 0, 0, 0, 0, 0, 0);
                } else {
                    int width = WIDTH(companion);
                    int end = WIDTH(companion) - 1;
                    func_001FD56C(companion + 1, capacity * stride / 8, 0,
                                  companion->texture.type, companion->texture.format,
                                  width, companion->texture.height, 0, row, end, row + strip - 1,
                                  0, 0, 0, 0, 0, 0, 0);
                    PAIR(0xFD100000 | FIELD(WIDTH(image) - 1, 0, 12), (u32)(pixels + 8));
                    PAIR(0xF5100000 | FIELD((WIDTH(image) * 2 + 7) >> 3, 9, 9), 0x07000000);
                    PAIR(0xE6000000, 0);
                    PAIR(0xF4000000 | FIELD(row * 4, 0, 12),
                             FIELD((WIDTH(image) - 1) * 4, 12, 12) | 0x07000000 | FIELD((row + strip - 1) * 4, 0, 12));
                    PAIR(0xE7000000, 0);
                    PAIR(0xF5100000 | FIELD((WIDTH(image) * 2 + 7) >> 3, 9, 9), 0x01000000);
                    PAIR(0xF2000000 | FIELD(row * 4, 0, 12),
                             FIELD((WIDTH(image) - 1) * 4, 12, 12) | 0x01000000 | FIELD((row + strip - 1) * 4, 0, 12));
                }
                PAIR(0x06000602, 0x00000406);
                nextAccumulated = accumulated - 1;
                accumulated = nextAccumulated + strip;
                if (!(flags & 2)) {
                    nextRow = row - 1;
                    row = nextRow + strip;
                } else {
                    nextRow = row + 1;
                    row = nextRow - strip;
                    if (row < 0) row = 0;
                }
                nextRemaining = remaining + 1;
                remaining = nextRemaining - strip;
                if (remaining < 2) break;
                if (strip >= remaining) strip = remaining;
            }
            PAIR(0xE7000000, 0);
            PAIR(0xD8380002, 0x40);
        }
    }
    return 0;
}
