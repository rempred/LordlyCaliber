#include "game/cutscene_panels.h"
#include "game/scenario_panel_rect.h"
#include "game/title_image_header.h"

extern s32 D_8023DE40;
extern s32 D_8023DE44;
void func_0028E000(s16 direction, u8 *horizontal, u8 *vertical, s32 *s, s32 *t);
s32 func_0028DE44(u8 first, u8 second, u8 *first_h, u8 *first_v, u8 *second_h, u8 *second_v);

typedef struct {
    u8 columns[20];
    u8 rows[20];
    u8 pad28[40];
    u8 directions[20];
    u8 intensity;
} PathMarkers;

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define MARKER_PALETTE(address) { \
    EMIT(0xFD100000, (u32)(address)); \
    EMIT(0xE8000000, 0); \
    EMIT(0xF5000100, 0x07000000); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF0000000, 0x0703C000); \
    SYNC(); \
}

#define TILE_IMAGE(p, w, h, flags, slot, divisor_width, count) { \
    EMIT(0xFD500000, (u32)(p)); \
    EMIT(0xF5500000, (slot) | (flags)); \
    EMIT(0xE6000000, 0); \
    { \
        CombatDrawCommand *packet; \
        s32 words, numerator, last; \
        u32 fields; \
        packet = g_display_list_cursor++; \
        packet->first = 0xF3000000; \
        words = (divisor_width) / 16; \
        numerator = words > 0 ? words + 2047 : 2048; \
        last = (count); \
        last = last < 2047 ? last : 2047; \
        fields = (slot) | COMBAT_DRAW_FIELD(last, 12, 12); \
        packet->second = fields | (words > 0 ? COMBAT_DRAW_FIELD(numerator / words, 0, 12) \
                                             : COMBAT_DRAW_FIELD(numerator, 0, 12)); \
    } \
    SYNC(); \
    EMIT(0xF5400000 | COMBAT_DRAW_FIELD((((w) >> 1) + 7) >> 3, 9, 9), (flags)); \
    EMIT(0xF2000000, COMBAT_DRAW_FIELD(((w) - 1) * 4, 12, 12) | COMBAT_DRAW_FIELD(((h) - 1) * 4, 0, 12)); \
}

#define SCREEN_FIELD(coord, shift) COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(coord)), shift, 12)
#define TEXTURE_STEP(x0, y0, s, t) { \
    EMIT(0xE1000000, COMBAT_DRAW_FIELD(((u32)(s) << 5) - PANEL_CLIP(x0, PANEL_QUARTER(x0), 512), 16, 16) | \
                     COMBAT_DRAW_FIELD(((u32)(t) << 5) - PANEL_CLIP(y0, ((s32)((u32)(y0) << 2)), 512), 0, 16)); \
    EMIT(0xF1000000, COMBAT_DRAW_FIELD(512, 16, 16) | COMBAT_DRAW_FIELD(512, 0, 16)); \
}

#define MARKER_BYTE_OFFSET(out, row, stride) do { \
    (out) = (u16)((row) * (stride)); \
} while (0)

static inline s32 marker_row_bytes(s32 format, u32 width)
{
    if (format == 3) return ((width + 3) >> 2) << 4;
    if (format == 2) return ((width + 3) >> 2) << 3;
    if (format == 1) return ((width + 7) >> 3) << 3;
    return ((width + 15) >> 4) << 3;
}

void func_0028E13C(s32 index)
{
    u32 first_slot, palette_tile, palette_extent;
    u32 load_slot;
    s32 format;
    u32 columns;
    s8 x_offsets[2] = {8, -24}, y_offsets[2] = {6, -22};
    PanelPositionState *state;
    PathMarkers *path;
    TitleImageHeader *image, *source;
    u8 *pixels, *palette;
    u32 shade;
    s32 stride, width, tile_row, atlas_row, i;
    u32 image_rows;
    s32 x0, x1, y0, y1;

    path = (PathMarkers *)g_cutscene_panel_position_state->subjects[index + 100];
    if (!path) return;
    image = (TitleImageHeader *)g_cutscene_panel_position_state->subjects[132];
    stride = marker_row_bytes(image->field03, image->width);
    format = image->field03;
    columns = image->width;
    if (format == 3) width = ((columns + 3) >> 2) << 2;
    else if (format == 2) width = ((columns + 3) >> 2) << 2;
    else if (format == 1) width = ((columns + 7) >> 3) << 3;
    else width = ((columns + 15) >> 4) << 4;

    image_rows = image->height;
    load_slot = 0x07000000;
    source = (TitleImageHeader *)g_cutscene_panel_position_state->subjects[132];
    palette = (u8 *)source + (stride * image_rows + 8);
    SYNC();
    first_slot = 0x07000000;
    shade = (u8)(path->intensity * 200 / 255);
    EMIT(0xFA000000, (shade << 24) | (shade << 16) | (shade << 8) | 255);
    palette_tile = 0xF5000100;
    palette_extent = 0x0703C000;
    SYNC();
    pixels = source->pixels;
    EMIT(0xFD100000, (u32)palette);
    EMIT(0xE8000000, 0);
    EMIT(palette_tile, first_slot);
    EMIT(0xE6000000, 0);
    {
        CombatDrawCommand *load = g_display_list_cursor++;
        load->second = palette_extent;
        load->first = 0xF0000000;
    }
    SYNC();

    TILE_IMAGE(source->pixels, width, image->height >> 1, 0, load_slot, width,
               ((width * (image->height >> 1)) >> 2) - 1);
    for (i = 0; path->directions[i]; i++) {
        u8 h = 0, v = 0;
        s32 s, t;
        func_0028E000(path->directions[i], &h, &v, &s, &t);
        state = g_cutscene_panel_position_state;
        x0 = D_8023DE40 + (path->columns[i] - ((u8 *)state)[0x244] + v) * 60 + x_offsets[v];
        if ((u32)(x0 + 15) >= 655) continue;
        y0 = D_8023DE44 + (path->rows[i] - ((u8 *)state)[0x245] + h) * 72 + y_offsets[h];
        if ((u32)(y0 + 15) < 495) {
            SYNC();
            EMIT((0xE4000000 | SCREEN_FIELD(x0 + 16, 12)) | SCREEN_FIELD(y0 + 16, 0),
                 SCREEN_FIELD(x0, 12) | SCREEN_FIELD(y0, 0));
            TEXTURE_STEP(x0, y0, s, t);
            SYNC();
        }
    }
    SYNC();
    MARKER_PALETTE(palette);
    for (i = 0; path->directions[i]; i++) {
        u8 h, v, next_h, next_v;
        u8 next;
        s32 within_right;
        u16 tile;
        s32 swap;
        PanelPositionState *position;
        h = 0;
        next_h = 0;
        v = 0;
        next_v = 0;
        next = i + 1;
        if (!path->directions[i + 1]) next = 0;
        tile = (u16)func_0028DE44(path->directions[i], path->directions[next], &h, &v, &next_h, &next_v);
        position = g_cutscene_panel_position_state;
        x0 = D_8023DE40 + (path->columns[i] - ((u8 *)position)[0x244] + v) * 60 + x_offsets[v];
        y0 = D_8023DE44 + (path->rows[i] - ((u8 *)position)[0x245] + h) * 72 + y_offsets[h];
        x1 = D_8023DE40 + (path->columns[next] - ((u8 *)position)[0x244] + next_v) * 60 + x_offsets[next_v];
        y1 = D_8023DE44 + (path->rows[next] - ((u8 *)position)[0x245] + next_h) * 72 + y_offsets[next_h];
        if (x1 < x0) {
            swap = x0;
            x0 = x1;
            x1 = swap;
        }
        if (y1 < y0) {
            swap = y0;
            y0 = y1;
            y1 = swap;
        }
        if (path->columns[i] == path->columns[next]) {
            x1 = x0 + 16;
            y0 += 16;
        } else {
            y1 = y0 + 16;
            x0 += 16;
        }
        do {
            atlas_row = image->height >> 1;
            tile_row = (u16)tile * 8;
            atlas_row += tile_row;
            within_right = x0 <= 640;
            MARKER_BYTE_OFFSET(tile, atlas_row, stride);
        } while (0);
        if (!within_right) continue;
        if (y0 > 480) continue;
        if (x1 < 0) continue;
        if (y1 < 0) continue;
        if (x1 > 640) x1 = 640;
        if (y1 > 480) y1 = 480;
        TILE_IMAGE(pixels + tile, width, 8, 0x90240, 0x07000000, width, width * 2 - 1);
        SYNC();
        {
            u32 first, second;
            second = SCREEN_FIELD(x0, 12) | SCREEN_FIELD(y0, 0);
            first = (0xE4000000 | SCREEN_FIELD(x1, 12)) | SCREEN_FIELD(y1, 0);
            EMIT(first, second);
        }
        TEXTURE_STEP(x0, y0, 8, 0);
        SYNC();
    }
    SYNC();
}
