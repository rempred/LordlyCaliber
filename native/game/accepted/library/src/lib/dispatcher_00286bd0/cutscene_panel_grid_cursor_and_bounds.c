/*
 * Subject grid drawing, cursor input and the panel scene's top and bottom bands.
 * PanelCursor views the same allocation as g_cutscene_panel_position_state.
 * The origin is in cells. D_8023DE40 and D_8023DE44 shift the display in pixels.
 * A cell is 60 by 72 pixels. Keep subject placement, hit testing, path geometry
 * and scrolling in sync when changing that size.
 *
 * For cursor speed, edit the digital steps and stick divisors in
 * cutscene_panel_update_grid_cursor. For panel placement, follow the hit
 * quadrant into presets 8 and 10. The script runs before cursor and bounds
 * updates, so its tests see the state from before those updates.
 * D_8023DE38 tracks the bounds separately from cursor and focus state.
 */

#include "common/types.h"
#include "game/army_org_list_cursor.h"
#include "game/chapter_card.h"
#include "game/character_record.h"
#include "game/class_comparison.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panel_grid.h"
#include "game/cutscene_panels.h"
#include "game/cutscene_sprite_rect.h"
#include "game/cutscene_sprite_subject.h"
#include "game/scenario_panel_rect.h"
#include "game/title_image_header.h"

/* History sample 1 holds the latest clamped position. The view limits start at +0x240. */
typedef struct {
    u8 unk00[0x1B4];
    s32 x_history[8];
    u8 unk1D4[8];
    s32 y_history[8];
    u8 unk1FC[0x34];
    s32 x, y;
    /* Grid draw suppression, animation tick, scroll bits and cursor suppression. */
    u8 field_238, frame, field_23A, field_23B;
    /* Hit state followed by the focus slot, hit slot and panel placement quadrant. */
    u8 field_23C, unk23D[3];
    u8 left, top, right, bottom;
    u8 origin_x, origin_y;
} PanelCursor;

#define PANEL_CURSOR ((PanelCursor *)g_cutscene_panel_position_state)

/* Each marker group stores parallel columns, rows and directions. A zero direction ends it. */
typedef struct {
    u8 columns[20];
    u8 rows[20];
    u8 pad28[40];
    u8 directions[20];
    u8 intensity;
} PathMarkers;

typedef struct {
    /* Original cell bounds survive each clip. The four named edges hold the intersection. */
    u8 field00[4];
    u8 left, top, right, bottom;
    u8 image;
    u8 intensity;
} GridArea;

/* Chapter image slots precede the panel and grid state. */
static u32 s_card_padding[3] = { 0 };
TitleImageHeader *D_8023DE10 = 0;
TitleImageHeader *D_8023DE14 = 0;
static u32 s_card_reserved[2] = { 0 };
ChapterCard *D_8023DE20 = 0;
static u32 s_panel_reserved[3] = { 0 };
PanelPositionState *g_cutscene_panel_position_state = 0;
PanelParameters *g_cutscene_panel_params = 0;
PanelBoundsTransition *D_8023DE38 = 0;
u8 D_8023DE3C = 0;
s32 D_8023DE40 = 52;
s32 D_8023DE44 = 54;

/* The age lookup selects individual dates as well as rows indexed by subject ID. */
static Date28 D_8023DE48[15] = {
    { 232, 5, 24 }, { 232, 5, 24 }, { 234, 4, 4 }, { 234, 4, 4 },
    { 224, 10, 23 }, { 219, 15, 8 }, { 200, 1, 19 }, { 232, 5, 3 },
    { 190, 5, 18 }, { 222, 15, 14 }, { 226, 13, 1 }, { 221, 11, 9 },
    { 221, 11, 9 }, { 207, 6, 19 }, { 234, 15, 8 },
};
Date28 D_8023DE84 = { 223, 2, 23 };
static Date28 D_8023DE88[9] = {
    { 223, 2, 23 }, { 192, 12, 4 }, { 208, 14, 10 }, { 213, 8, 19 },
    { 195, 1, 16 }, { 228, 9, 5 }, { 216, 14, 9 }, { 220, 2, 9 },
    { 199, 10, 4 },
};
Date28 D_8023DEAC = { 206, 7, 15 };
static Date28 D_8023DEB0[17] = {
    { 202, 3, 6 }, { 214, 6, 1 }, { 219, 1, 3 }, { 251, 1, 1 },
    { 251, 1, 1 }, { 251, 1, 1 }, { 251, 1, 1 }, { 235, 8, 6 },
    { 213, 6, 15 }, { 236, 11, 11 }, { 229, 14, 12 }, { 173, 10, 14 },
    { 232, 13, 7 }, { 234, 4, 13 }, { 223, 4, 17 }, { 186, 14, 11 },
    { 205, 11, 13 },
};
Date28 D_8023DEF4 = { 180, 7, 10 };
static Date28 D_8023DEF8[2] = {
    { 235, 13, 3 }, { 212, 1, 1 },
};
Date28 D_8023DF00 = { 232, 5, 24 };
static Date28 D_8023DF04 = { 233, 1, 1 };
Date28 D_8023DF08 = { 211, 12, 24 };
u8 D_8023DF0C = 0;

TimeStamp D_8023DF10 = { { 0, 0 }, 251, 12, 12 };
s16 D_8023DF16 = -1;
/* The final three IDs and the terminator share the next ROM row with the display lists. */
u8 D_8023DF18[48] = {
    0x81, 0x86, 0x71, 0x4D, 0x66, 0x68, 0x67, 0x69, 0x7C, 0x65, 0x64, 0x62,
    0x63, 0x6A, 0x6B, 0x6C, 0x80, 0x70, 0x96, 0x6F, 0x61, 0x5F, 0x6E, 0x6D,
    0x5D, 0x51, 0x54, 0x7F, 0x7E, 0x7D, 0x56, 0x7A, 0x5E, 0x76, 0x77, 0x75,
    0x78, 0x58, 0x59, 0x5B, 0x5A, 0x5C, 0x79, 0x7B, 0xB7, 0xDC, 0xDD, 0xFF,
};

CombatDrawCommand D_8023DF48[14] = {
    { 0xE7000000, 0x00000000 }, { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 }, { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 }, { 0xD9FFFFFF, 0x00000404 },
    { 0xE200001C, 0x0F0A7008 }, { 0xFB000000, 0x01010101 },
    { 0xFC119623, 0xFF2EFB7D }, { 0xE3000C00, 0x00000000 },
    { 0xE3001001, 0x00008000 }, { 0xE3001201, 0x00000000 },
    { 0xE7000000, 0x00000000 }, { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_8023DFB8[10] = {
    { 0xE7000000, 0x00000000 }, { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 }, { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 }, { 0xFA000000, 0x000000FF },
    { 0xFCFFFFFF, 0xFFFDF6FB }, { 0xE200001C, 0x0F0A4000 },
    { 0xE7000000, 0x00000000 }, { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_8023E008[6] = {
    { 0xE7000000, 0x00000000 }, { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 }, { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 }, { 0xDF000000, 0x00000000 },
};
static u32 s_grid_tail[2] = { 0 };

extern u8 *D_800C47F0[];
extern u8 D_8022A980;

void bzero(void *destination, s32 size);
void cutscene_panel_draw_subject_border(s32 left, s32 top, s32 right, s32 bottom);
void cutscene_panel_draw_grid_paths(u8 mode);
void func_002878C0(TitleImageHeader *img, s32 x, s32 y);
void *resource_alloc(unsigned int size);
void *resource_free(void *p);
s32 func_00283D94(s32 end, s32 start, s32 step, s32 duration);
u8 func_00042c30(void);

static void func_00290A78(u8 slot);

/* === Subject sprites and visible areas === */
#define PAIR COMBAT_DRAW_PAIR
#define SYNC() PAIR(pipe_sync, 0)

/* Map subject intensity to equal RGB channels from 0 to 200 and keep alpha at 255. */
static inline u32 subject_color(const PanelSpriteSubject *subject) {
    u32 shade = (u8)(subject->subject.pad00[1] * 200 / 255);
    return (shade << 24) | (shade << 16) | (shade << 8) | 255;
}

#define DRAW_STRIP_RECT(x0, y0, x1, y1, step) { \
    SYNC(); \
    PAIR((CUTSCENE_RECT_FIELD(x1, 12) | 0xE4000000) | CUTSCENE_RECT_FIELD(y1, 0), \
         CUTSCENE_RECT_FIELD(x0, 12) | CUTSCENE_RECT_FIELD(y0, 0)); \
    PAIR(0xE1000000, COMBAT_DRAW_FIELD(-CUTSCENE_RECT_ORIGIN(x0, (s16)(x0), step), 16, 16) | \
                 COMBAT_DRAW_FIELD(-CUTSCENE_RECT_ORIGIN(y0, y0, step), 0, 16)); \
    PAIR(0xF1000000, COMBAT_DRAW_FIELD(step, 16, 16) | COMBAT_DRAW_FIELD(step, 0, 16)); \
    SYNC(); \
}
#define TILE_PACKET(high, low) { \
    u32 first = (high); \
    u32 second = (low); \
    CombatDrawCommand *packet = g_display_list_cursor++; \
    packet->first = first; \
    packet->second = second; \
}
#define LOAD_STRIP(address, format, block) { \
    PAIR(image_format, (u32)(address)); \
    TILE_PACKET(format, load_tile); \
    PAIR(tile_sync, 0); \
    TILE_PACKET(block, block_extent); \
    SYNC(); \
    PAIR(tile_word, 0); \
    PAIR(0xF2000000, 0x0009C03C); \
}

/* Draw each subject in three strips, retaining its cell rectangle for the later border pass. */
void cutscene_panel_draw_grid_subjects(void) {
    s32 left[50], top[50], right[50], bottom[50];
    s32 i;
    PanelSpriteSubject *subject;
    s16 scale;
    PanelPositionState *state;
    u32 pipe_sync, load_tile;
    u32 block_extent;
    u32 tile_sync, image_format, tile_word, load_format, load_block;

    scale = 0x2AA;
    bzero(left, sizeof(left));
    bzero(top, sizeof(top));
    bzero(right, sizeof(right));
    bzero(bottom, sizeof(bottom));
    PAIR(0xDE000000, (u32)D_8023DF48);
    PAIR(0xE200001C, 0x0F0A4000);
    PAIR(0xE7000000, 0);
    state = g_cutscene_panel_position_state;
    if (((PanelCursor *)state)->field_238 == 0) {
        pipe_sync = 0xE7000000;
        load_tile = 0x07000000;
        tile_sync = 0xE6000000;
        image_format = 0xFD500000;
        block_extent = 0x0713F19A;
        tile_word = 0xF5480A00;
        load_format = 0xF5500000;
        load_block = 0xF3000000;

        for (i = 0; i < 50; i++) {
            s32 x, y;
            s32 dx, dy;
            s32 height;
            s32 cell_x, cell_y, origin_x, origin_y;
            s32 first_bottom, second_bottom;
            PanelPositionState *position = g_cutscene_panel_position_state;

            subject = (PanelSpriteSubject *)position->subjects[i];
            if (!subject) {
                continue;
            }

            cell_y = subject->subject.pad00[5];
            cell_x = subject->subject.pad00[4];
            origin_x = ((PanelCursor *)position)->origin_x;
            origin_y = ((PanelCursor *)position)->origin_y;
            /* Convert the cell to screen pixels relative to the current view origin. */
            dx = cell_x - origin_x;
            x = D_8023DE40 + dx * 60;
            right[i] = x + 60;
            dy = cell_y - origin_y;
            /* Allow one extra cell beyond each edge of the 640 by 480 view. */
            if (right[i] < -60) {
                goto clear_bounds;
            }
            y = D_8023DE44 + dy * 72;
            bottom[i] = y + 72;
            if (bottom[i] < -72) {
                goto clear_bounds;
            }
            if ((left[i] = x) > 700 || (top[i] = y) > 552) {
clear_bounds:
                left[i] = top[i] = right[i] = bottom[i] = 0;
                continue;
            }

            {
                u32 color = subject_color(subject);
                PAIR(0xFA000000, color);
            }
            SYNC();
            PAIR(0xFD100000, (u32)subject->pixels);
            PAIR(0xE8000000, 0);
            PAIR(0xF5000100, load_tile);
            PAIR(tile_sync, 0);
            PAIR(0xF0000000, 0x073FC000);
            SYNC();

            /* Each 0x280 byte strip covers 24 screen rows at texture step 0x2AA. */
            height = (bottom[i] - top[i]) / 3;
            first_bottom = top[i] + height;
            second_bottom = first_bottom + height;
            LOAD_STRIP(subject->sprite, load_format, load_block);
            DRAW_STRIP_RECT(left[i] * 4, top[i] * 4, right[i] * 4, first_bottom * 4,
                            scale);
            LOAD_STRIP((u8 *)subject->sprite + 0x280, 0xF5500000, 0xF3000000);
            DRAW_STRIP_RECT(left[i] * 4, first_bottom * 4, right[i] * 4, second_bottom * 4,
                            scale);
            LOAD_STRIP((u8 *)subject->sprite + 0x500, 0xF5500000, 0xF3000000);
            DRAW_STRIP_RECT(left[i] * 4, second_bottom * 4, right[i] * 4, bottom[i] * 4,
                            scale);
            SYNC();
        }
    }
    PAIR(0xE7000000, 0);
    PAIR(0xE200001C, 0x0F0A7008);

    for (i = 0; i < 50; i++) {
        subject = (PanelSpriteSubject *)g_cutscene_panel_position_state->subjects[i];
        if (!subject) {
            continue;
        }
        /* These two IDs skip only the border pass. */
        switch ((u16)subject->subject.field2C) {
        case 0x4D:
        case 0x64:
            continue;
        }
        if (left[i] || top[i] || right[i] || bottom[i]) {
            {
                u32 color = subject_color(subject);
                PAIR(0xFA000000, color);
            }
            cutscene_panel_draw_subject_border(left[i], top[i], right[i], bottom[i]);
        }
    }
}

/*
 * Clip consecutive areas to 13 columns by 9 rows, starting two cells
 * before the view origin (x, y) where possible. Both end cells count.
 * A disjoint area receives 0xFF for every clipped edge.
 */
void cutscene_panel_clip_grid_areas(s16 x, s16 y) {
    u8 x0 = 0;
    u8 y0 = 0;
    u8 i;
    s32 inside;
    if (x >= 2) {
        x0 = x - 2;
    }
    if (y >= 2) {
        y0 = y - 2;
    }
    for (i = 0; i < 10; i++) {
        /* Offset 0x168 is area pointer slot 90. The first vacant slot ends the list. */
        u8 *r = (*(u8 **) ((u8 *)(g_cutscene_panel_position_state) + (0x168 + i * 4)));
        if (r == ((void *)0)) {
            break;
        }
        inside = r[2] >= x0;
        if (r[3] < y0) {
            inside = 0;
        }
        if (x0 + 12 < r[0]) {
            inside = 0;
        }
        if (y0 + 8 < r[1]) {
            inside = 0;
        }
        if (!inside) {
            r[4] = 0xFF;
            r[6] = 0xFF;
            r[5] = 0xFF;
            r[7] = 0xFF;
        } else {
            /* Rebuild bytes 4 to 7 from the original bounds in bytes 0 to 3 on every scroll. */
            r[4] = r[0];
            r[6] = r[2];
            r[5] = r[1];
            r[7] = r[3];
            if (r[0] < x0) {
                r[4] = x0;
            }
            if (r[1] < y0) {
                r[5] = y0;
            }
            if (x0 + 12 < r[2]) {
                r[6] = x0 + 12;
            }
            if (y0 + 8 < r[3]) {
                r[7] = y0 + 8;
            }
        }
    }
}

/* === Area markers and connectors === */

/* Set the indicated axis flags for a direction. The caller clears both outputs first. */
inline void cutscene_panel_set_marker_axis_flags(u8 direction, u8 *horizontal, u8 *vertical) {
    switch (direction) {
    case 3:
        *vertical = 1;
        break;
    case 6:
        *vertical = 1;
        break;
    case 2:
        *horizontal = 1;
        break;
    case 7:
        *horizontal = 1;
        break;
    case 1:
    case 8:
        *horizontal = 1;
        *vertical = 1;
        break;
    }
}

/* Set both markers' axis flags and select a connector tile from their common direction bits. */
static s32 func_0028DE44(u8 first, u8 second, u8 *first_horizontal, u8 *first_vertical,
                 u8 *second_horizontal, u8 *second_vertical) {
    u8 mask = 15;

    cutscene_panel_set_marker_axis_flags(second, second_horizontal, second_vertical);
    cutscene_panel_set_marker_axis_flags(first, first_horizontal, first_vertical);
    /* Only the low nibble survives. Directions 5 to 8 use different masks at each end. */
    switch (first) {
    case 1: mask &= 0xF5; break;
    case 2: mask &= 0xF9; break;
    case 3: mask &= 0xF6; break;
    case 4: mask &= 0xFA; break;
    case 5: mask &= 0x08; break;
    case 6: mask &= 0x02; break;
    case 7: mask &= 0x01; break;
    case 8: mask &= 0x04; break;
    }
    switch (second) {
    case 1: mask &= 0xF5; break;
    case 2: mask &= 0xF9; break;
    case 3: mask &= 0xF6; break;
    case 4: mask &= 0xFA; break;
    case 5: mask &= 0x02; break;
    case 6: mask &= 0x04; break;
    case 7: mask &= 0x08; break;
    case 8: mask &= 0x01; break;
    }
    /* A single remaining bit selects tiles 0 to 3. Ambiguous and empty masks use tile 0. */
    switch (mask) {
    case 1: return 0;
    case 2: return 1;
    case 4: return 2;
    case 8: return 3;
    default: return 0;
    }
}

/* Set the axis flags and texture coordinates. Directions 5 to 8 add 16 to the texture row. */
static void func_0028E000(s16 direction, u8 *horizontal, u8 *vertical, s32 *x, s32 *y) {
    cutscene_panel_set_marker_axis_flags(direction, horizontal, vertical);
    switch (direction) {
    case 1:
        *horizontal = 1;
        *vertical = 1;
        *x = 0;
        *y = 0;
        break;
    case 2:
        *horizontal = 1;
        *x = 8;
        *y = 0;
        break;
    case 3:
        *vertical = 1;
        *x = 0;
        *y = 8;
        break;
    case 4:
        *x = 8;
        *y = 8;
        break;
    case 5:
        *x = 8;
        *y = 0;
        break;
    case 6:
        *vertical = 1;
        *x = 0;
        *y = 0;
        break;
    case 7:
        *x = 8;
        *y = 8;
        *horizontal = 1;
        break;
    case 8:
        *x = 0;
        *y = 8;
        *horizontal = 1;
        *vertical = 1;
        break;
    }
    if (direction >= 5) {
        *y += 16;
    }
}

#define EMIT COMBAT_DRAW_PAIR
#define MARKER_SYNC() EMIT(0xE7000000, 0)
#define MARKER_PALETTE(address) { \
    EMIT(0xFD100000, (u32)(address)); \
    EMIT(0xE8000000, 0); \
    EMIT(0xF5000100, 0x07000000); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF0000000, 0x0703C000); \
    MARKER_SYNC(); \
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
    MARKER_SYNC(); \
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

/* Return the padded byte stride used to locate marker rows and the trailing palette. */
static inline s32 marker_row_bytes(s32 format, u32 width)
{
    if (format == 3) return ((width + 3) >> 2) << 4;
    if (format == 2) return ((width + 3) >> 2) << 3;
    if (format == 1) return ((width + 7) >> 3) << 3;
    return ((width + 15) >> 4) << 3;
}

/* Use image 132 to draw the indexed marker group, then connect consecutive markers in a loop. */
static void func_0028E13C(s32 index)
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
    MARKER_SYNC();
    first_slot = 0x07000000;
    shade = (u8)(path->intensity * 200 / 255);
    EMIT(0xFA000000, (shade << 24) | (shade << 16) | (shade << 8) | 255);
    palette_tile = 0xF5000100;
    palette_extent = 0x0703C000;
    MARKER_SYNC();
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
    MARKER_SYNC();

    TILE_IMAGE(source->pixels, width, image->height >> 1, 0, load_slot, width,
               ((width * (image->height >> 1)) >> 2) - 1);
    for (i = 0; path->directions[i]; i++) {
        u8 h = 0, v = 0;
        s32 s, t;
        func_0028E000(path->directions[i], &h, &v, &s, &t);
        state = g_cutscene_panel_position_state;
        /* The vertical flag selects the X edge and the horizontal flag selects the Y edge. */
        x0 = D_8023DE40 + (path->columns[i] - ((PanelCursor *)state)->origin_x + v) * 60 + x_offsets[v];
        if ((u32)(x0 + 15) >= 655) continue;
        y0 = D_8023DE44 + (path->rows[i] - ((PanelCursor *)state)->origin_y + h) * 72 + y_offsets[h];
        if ((u32)(y0 + 15) < 495) {
            MARKER_SYNC();
            EMIT((0xE4000000 | SCREEN_FIELD(x0 + 16, 12)) | SCREEN_FIELD(y0 + 16, 0),
                 SCREEN_FIELD(x0, 12) | SCREEN_FIELD(y0, 0));
            TEXTURE_STEP(x0, y0, s, t);
            MARKER_SYNC();
        }
    }
    MARKER_SYNC();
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
        /* The last marker connects to the first. Leave a zero direction for this lookahead. */
        if (!path->directions[i + 1]) next = 0;
        tile = (u16)func_0028DE44(path->directions[i], path->directions[next], &h, &v, &next_h, &next_v);
        position = g_cutscene_panel_position_state;
        x0 = D_8023DE40 + (path->columns[i] - ((PanelCursor *)position)->origin_x + v) * 60 + x_offsets[v];
        y0 = D_8023DE44 + (path->rows[i] - ((PanelCursor *)position)->origin_y + h) * 72 + y_offsets[h];
        x1 = D_8023DE40 + (path->columns[next] - ((PanelCursor *)position)->origin_x + next_v) * 60 + x_offsets[next_v];
        y1 = D_8023DE44 + (path->rows[next] - ((PanelCursor *)position)->origin_y + next_h) * 72 + y_offsets[next_h];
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
        /* Equal columns give a vertical connector. Other pairs use a horizontal strip. */
        if (path->columns[i] == path->columns[next]) {
            x1 = x0 + 16;
            y0 += 16;
        } else {
            y1 = y0 + 16;
            x0 += 16;
        }
        do {
            /* Connector tiles occupy eight rows each in the second half of the image. */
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
        MARKER_SYNC();
        {
            u32 first, second;
            second = SCREEN_FIELD(x0, 12) | SCREEN_FIELD(y0, 0);
            first = (0xE4000000 | SCREEN_FIELD(x1, 12)) | SCREEN_FIELD(y1, 0);
            EMIT(first, second);
        }
        TEXTURE_STEP(x0, y0, 8, 0);
        MARKER_SYNC();
    }
    MARKER_SYNC();
}

#define CAP_EDGE(value, limit) do { if ((value) > (limit)) (value) = (limit); } while (0)
#define RECT_FIELD(pixel, shift) CUTSCENE_RECT_FIELD((pixel) * 4, shift)

/* Draw clipped area fills and their marker groups, inserting box paths before area slot 1. */
void cutscene_panel_draw_grid_areas(void) {
    s32 slot;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8023DF48);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);

    for (slot = 0; slot < 10; slot++) {
        GridArea *area;
        u8 *state;
        s32 left, top, right, bottom;
        s32 s, t;
        s32 origin_x;
        s32 edge_x, edge_y;
        s32 column;
        u32 intensity;

        area = (GridArea *)g_cutscene_panel_position_state->subjects[90 + slot];
        if (!area) {
            break;
        }
        /* Box paths draw only if this loop reaches a populated second area. */
        if (slot == 1) {
            cutscene_panel_draw_grid_paths(1);
        }
        {
            CombatDrawCommand *shade = g_display_list_cursor++;
            CombatDrawCommand *sync;

            shade->first = 0xFA000000;
            intensity = area->intensity;
            sync = g_display_list_cursor++;
            sync->first = 0xE7000000;
            sync->second = 0;
            shade->second = (intensity << 24) | (intensity << 16) | (intensity << 8) | 255;
        }

        /* KMC uses these block boundaries when allocating the four screen edges
         * and scheduling the image load against the signed texture remainders. */
        do {
            column = area->left;
            state = (u8 *)g_cutscene_panel_position_state;
            origin_x = ((PanelCursor *)state)->origin_x;
            /* Extend the inclusive cell rectangle by 12 pixels on each side and 10 above and below. */
            left = D_8023DE40 + (column - origin_x) * 60 - 12;
            top = D_8023DE44 + (area->top - ((PanelCursor *)state)->origin_y) * 72 - 10;
            edge_x = D_8023DE40;
            edge_x += (area->right - (s16)(origin_x - 1)) * 60;
            right = edge_x + 12;
            edge_y = D_8023DE44;
            edge_y += (area->bottom - (s16)(((PanelCursor *)state)->origin_y - 1)) * 72;
            bottom = edge_y + 10;
        } while (0);

        do {
            /* An offscreen fill still reaches the marker pass for this slot. */
            if (left > 640) goto draw_markers;
            if (top > 480) goto draw_markers;
            if (right < -16) goto draw_markers;
            if (bottom < -16) goto draw_markers;
        } while (0);

        do {
wrap_left:
            if (left <= -64) {
                left += 64;
                goto wrap_left;
            }
        } while (0);
wrap_top:
        if (top <= -64) {
            top += 64;
            goto wrap_top;
        }
        CAP_EDGE(right, 640);
        CAP_EDGE(bottom, 480);

        do {
            /* Anchor the repeating texture to grid coordinates so scrolling preserves its alignment. */
            s = area->left * 60 - 12;
            t = area->top * 72 - 10;
            s %= 64;
            t %= 64;
            func_00290A78(area->image);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE4000000 | RECT_FIELD(right, 12) | RECT_FIELD(bottom, 0),
                             RECT_FIELD(left, 12) | RECT_FIELD(top, 0));
            COMBAT_DRAW_PAIR(0xE1000000,
                             COMBAT_DRAW_FIELD(s * 16 - CUTSCENE_RECT_ORIGIN(left * 4, (s16)(left * 4), 512), 16, 16) |
                             COMBAT_DRAW_FIELD(t * 16 - CUTSCENE_RECT_ORIGIN(top * 4, top * 4, 512), 0, 16));
            COMBAT_DRAW_PAIR(0xF1000000, 0x02000200);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        } while (0);

draw_markers:
        func_0028E13C(slot);
    }
}

/* === Cursor image === */
#define PIPE_SYNC() PAIR(0xE7000000, 0)
#define LOAD_PALETTE(address) { \
    PAIR(0xFD100000, (u32)(address)); \
    PAIR(0xE8000000, 0); \
    PAIR(palette_tile, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF0000000, 0x0703C000); \
    PIPE_SYNC(); \
}
/* The CI4 load count and the DXT fraction occupy separate 12-bit fields. */
#define LOAD_BLOCK(count, width) { \
    CombatDrawCommand *packet = g_display_list_cursor++; \
    s32 last_texel, numerator; \
    u32 fields; \
    packet->first = 0xF3000000; \
    numerator = (width) / 16 > 0 ? (width) / 16 + 2047 : 2048; \
    last_texel = (count); \
    fields = 0x07000000 | COMBAT_DRAW_FIELD(last_texel < 2047 ? last_texel : 2047, 12, 12); \
    if ((width) / 16 > 0) { \
        packet->second = fields | COMBAT_DRAW_FIELD(numerator / ((width) / 16), 0, 12); \
    } else { \
        packet->second = fields | COMBAT_DRAW_FIELD(numerator, 0, 12); \
    } \
}
#define SET_LINE(w) (0xF5400000 | COMBAT_DRAW_FIELD((((w) >> 1) + 7) >> 3, 9, 9))
#define STRIP_SIZE(w) (COMBAT_DRAW_FIELD(((w) - 1) * 4, 12, 12) | 28)
#define TOP_LEFT(x, y) (COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x)), 12, 12) | \
                        COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y)), 0, 12))
#define DRAW_STRIP(left, top, right, bottom_field, texture_s, origin_t) { \
    PIPE_SYNC(); \
    PAIR((CUTSCENE_RECT_FIELD((right) * 4, 12) | 0xE4000000) | (bottom_field), TOP_LEFT(left, top)); \
    PAIR(0xE1000000, COMBAT_DRAW_FIELD(((texture_s) << 5) - PANEL_CLIP(left, PANEL_QUARTER(left), 512), 16, 16) | \
                     COMBAT_DRAW_FIELD(-(origin_t), 0, 16)); \
    PAIR(0xF1000000, 0x02000200); \
    PIPE_SYNC(); \
}

/* Draw the current frame of image 131 as two 32 by 16 strips unless suppression equals 1. */
void cutscene_panel_draw_grid_cursor(void) {
    u32 render_opcode, render_mode, palette_tile;
    PanelPositionState *state = g_cutscene_panel_position_state;
    TitleImageHeader *image = (TitleImageHeader *)state->subjects[131];
    PanelPositionState *position;
    s32 cell_x, world_x, world_y, scroll_x;
    u32 columns, height, groups;
    u8 *palette, *base, *pixels;
    u32 row_bytes;
    s32 width, x, y;
    s16 frame;
    s32 texture_s;
    u16 strip_y;

    if (((PanelCursor *)state)->field_23B == 1) {
        return;
    }
    render_opcode = 0xE200001C;
    render_mode = 0x00504240;
    palette_tile = 0xF5000100;

    PAIR(0xDE000000, (u32)D_8023DF48);
    PAIR(render_opcode, render_mode);
    PIPE_SYNC();

    columns = image->width;
    height = image->height;
    /* Each group of 16 texels occupies eight bytes including row padding. */
    groups = (columns + 15U) >> 4;
    row_bytes = groups * 8;
    width = groups << 4;
    base = (u8 *)state->subjects[131];
    PAIR(0xFA000000, 0xFFFFFFFF);
    PIPE_SYNC();
    palette = base + (row_bytes * height + 8);
    pixels = base + sizeof(TitleImageHeader);
    LOAD_PALETTE(palette);

    PAIR(0xFD500000, (u32)pixels);
    PAIR(0xF5500000, 0x07000000);
    PAIR(0xE6000000, 0);
    LOAD_BLOCK((s32)(groups * 32) - 1, width);
    PIPE_SYNC();
    PAIR(SET_LINE(width), 0);
    PAIR(0xF2000000, STRIP_SIZE(width));

    position = g_cutscene_panel_position_state;
    world_x = ((PanelCursor *)position)->x_history[1];
    cell_x = ((PanelCursor *)position)->origin_x;
    world_y = ((PanelCursor *)position)->y_history[1];
    scroll_x = D_8023DE40;
    /* Remove the cursor bias and apply the same origin and pixel offsets as the subjects. */
    x = world_x - cell_x * 60 + scroll_x - 52;
    y = world_y - ((PanelCursor *)position)->origin_y * 72 + D_8023DE44 - 54;
    /* Four ticks per frame, with frames spaced 16 texels apart horizontally. */
    frame = ((PanelCursor *)position)->frame >> 2;
    /* Both strips use the low halfword of Y for the texture-origin test. */
    strip_y = (u16)y;
    texture_s = frame * 16;
    DRAW_STRIP(x, y, x + 32, CUTSCENE_RECT_FIELD((y + 16) * 4, 0), frame * 16,
               CUTSCENE_RECT_ORIGIN(strip_y * 4, (s16)strip_y, 512));

    PAIR(0xFD500000, (u32)(pixels + 8 * row_bytes));
    PAIR(0xF5500000, 0x07000000);
    PAIR(0xE6000000, 0);
    LOAD_BLOCK(width * 2 - 1, width);
    PIPE_SYNC();
    PAIR(SET_LINE(width), 0);
    PAIR(0xF2000000, STRIP_SIZE(width));
    DRAW_STRIP(x, strip_y + 16, x + 32, COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(strip_y + 32)), 0, 12),
               texture_s, PANEL_CLIP(strip_y + 16, ((s16)strip_y + 16) * 4, 512));
    PIPE_SYNC();
}

/* === Focus and subject selection === */
#define STATE g_cutscene_panel_position_state

/* Read the halfword key paired with the path index at byte 8 + index. */
static inline u16 subject_key(PanelSubject *subject, s32 index) {
    return ((u16 *)(subject->pad00 + 0x14))[index];
}

/*
 * Mode 0 restores full intensity and path alpha. Mode 1 highlights the
 * subject at field23D and its links. Other values suppress the grid draw
 * pass, dim subjects and areas, and clear path alpha. Cursor input has its
 * own suppression byte. Cutscene command 0x94 applies this in scene mode 2.
 */
void cutscene_panel_set_grid_focus_mode(u8 mode) {
    s32 slot, entry;
    if (mode == 1) {
        PanelSubject *focus;
        PANEL_CURSOR->field_238 = 0;
        /* Presets 8 and 10 copy the hit slot into field23D before entering mode 1. */
        focus = STATE->subjects[STATE->field23D];
        for (slot = 0; slot < 50; slot++) {
            PanelSubject *subject = STATE->subjects[slot];
            if (!subject) continue;
            /*
             * Each occupied slot resets the focus intensity to 255. A key
             * matching the focus itself can leave it at 150 on the last slot.
             */
            focus->pad00[1] = 255;
            for (entry = 0; entry < focus->pad00[7]; entry++) {
                u16 key = subject_key(focus, entry);
                /*
                 * A nonzero high nibble selects group bits 12 to 14.
                 * Otherwise compare the whole key to the subject ID.
                 */
                if (key & 0xF000) {
                    if (subject->pad00[0] == ((key >> 12) & 7)) {
                        subject->pad00[1] = 150;
                        break;
                    }
                } else if ((u16)subject->field2C == key) {
                    subject->pad00[1] = 150;
                    break;
                }
            }
            if (entry < focus->pad00[7]) continue;
            /* Unrelated subjects get 60. After RGB scaling, 255, 150 and 60 give 200, 117 and 47. */
            if (subject != focus) subject->pad00[1] = 60;
        }
        for (slot = 0; slot < 40; slot++) {
            u8 *path = (u8 *)STATE->subjects[50 + slot];
            if (!path) continue;
            /* Only the byte indices in the focus link list select opaque paths. */
            for (entry = 0; entry < focus->pad00[7]; entry++) {
                if (slot == focus->pad00[8 + entry]) {
                    path[0x80] = 255;
                    break;
                }
            }
            if (entry >= focus->pad00[7]) path[0x80] = 0;
        }
        for (slot = 0; slot < 10; slot++) {
            u8 *area = (u8 *)STATE->subjects[90 + slot];
            u8 *markers = (u8 *)STATE->subjects[100 + slot];
            if (!area) break;
            /*
             * An area and its markers share intensity. Match either the
             * focus subject's nonzero group or one of its group keys.
             */
            if (focus->pad00[0] == area[8] && focus->pad00[0] != 0) {
                area[9] = 255;
                if (markers) markers[0x64] = 255;
            } else {
                for (entry = 0; entry < focus->pad00[7]; entry++) {
                    u16 key = subject_key(focus, entry);
                    if ((key & 0xF000) && area[8] == ((key >> 12) & 7)) {
                        area[9] = 255;
                        if (markers) markers[0x64] = 255;
                        break;
                    }
                }
                if (entry >= focus->pad00[7]) {
                    area[9] = 60;
                    if (markers) markers[0x64] = 60;
                }
            }
        }
    } else if (!mode) {
        PANEL_CURSOR->field_238 = 0;
        for (slot = 0; slot < 50; slot++) {
            PanelSubject *subject = STATE->subjects[slot];
            if (subject) subject->pad00[1] = 255;
        }
        for (slot = 0; slot < 40; slot++) {
            u8 *path = (u8 *)STATE->subjects[50 + slot];
            if (path) path[0x80] = 255;
        }
        for (slot = 0; slot < 10; slot++) {
            u8 *area = (u8 *)STATE->subjects[90 + slot];
            u8 *markers;
            if (!area) break;
            area[9] = 255;
            markers = (u8 *)STATE->subjects[100 + slot];
            if (markers) markers[0x64] = 255;
        }
    } else {
        PANEL_CURSOR->field_238 = 1;
        for (slot = 0; slot < 50; slot++) {
            PanelSubject *subject = STATE->subjects[slot];
            if (subject) subject->pad00[1] = 60;
        }
        for (slot = 0; slot < 40; slot++) {
            u8 *path = (u8 *)STATE->subjects[50 + slot];
            if (path) path[0x80] = 0;
        }
        for (slot = 0; slot < 10; slot++) {
            u8 *area = (u8 *)STATE->subjects[90 + slot];
            u8 *markers;
            if (!area) break;
            area[9] = 60;
            markers = (u8 *)STATE->subjects[100 + slot];
            if (markers) markers[0x64] = 60;
        }
    }
}

/*
 * Return 1 for the first occupied cell containing the cursor, or 0 on
 * a miss. Both edges count, so earlier slots win on shared boundaries.
 * test_only == 1 skips all writes. Hit state 1 also preserves the old
 * slot and quadrant. State 2 still allows both to change.
 */
static s32 func_0028FCE8(s32 test_only) {
    s32 x = PANEL_CURSOR->x - 52;
    s32 y = PANEL_CURSOR->y - 54;
    s32 slot;

    for (slot = 0; slot < 50; slot++) {
        PanelPositionState *state = g_cutscene_panel_position_state;
        PanelSubject *subject = state->subjects[slot];
        s32 left, top;

        if (subject == 0) {
            continue;
        }
        /* Test in grid pixels. Screen scrolling does not change these cell bounds. */
        left = subject->pad00[4] * 60;
        top = subject->pad00[5] * 72;
        if (x < left || left + 60 < x) {
            continue;
        }
        if (y < top || top + 72 < y) {
            continue;
        }
        if (test_only == 1) {
            return 1;
        }
        if (state->field23C != 1) {
            PanelPositionState *cursor;
            state->field23E = slot;
            cursor = g_cutscene_panel_position_state;
            left = subject->pad00[4] - ((PanelCursor *)cursor)->origin_x;
            top = subject->pad00[5] - ((PanelCursor *)cursor)->origin_y;
            /* After the hit, the saved slot index is free to hold the quadrant. */
            slot = 0;
            /*
             * Set bit 0 for column > 4 and bit 1 for row > 2. On either
             * dividing line, set that bit if the older sample is greater
             * than the latest one on the corresponding axis.
             */
            if ((left == 4) | (top == 2)) {
                x = ((PanelCursor *)cursor)->x_history[4] - ((PanelCursor *)cursor)->x_history[1];
                y = ((PanelCursor *)cursor)->y_history[4] - ((PanelCursor *)cursor)->y_history[1];
                if (left < 4) {
                    x = 0;
                }
                if (left > 4) {
                    x = 1;
                }
                if (top < 2) {
                    y = 0;
                }
                if (top > 2) {
                    y = 1;
                }
                if (y > 0) {
                    slot = 2;
                }
                slot += x > 0;
            } else {
                if (top > 2) {
                    slot = 2;
                }
                slot += left > 4;
            }
            /*
             * Presets 8 and 10 use X 28 when bit 0 is set and 158 otherwise.
             * They use Y 29 when bit 1 is set and 155 otherwise.
             */
            g_cutscene_panel_position_state->position = slot;
        }
        return 1;
    }
    return 0;
}

/* === Scrolling and cursor input === */

/*
 * Shift the origin one cell left, right, up or down for dir 4, 5, 6 or 7.
 * Compensate in pixels to keep the grid in place. The guards split at
 * 53 on X and 55 on Y, one pixel above the initial offsets.
 */
inline void cutscene_panel_shift_grid_origin(u8 dir) {
    switch (dir) {
        case 4:
            if (D_8023DE40 >= 0x35) {
                PANEL_CURSOR->origin_x--;
                D_8023DE40 -= 60;
            }
            break;
        case 5:
            if (D_8023DE40 < 0x35) {
                PANEL_CURSOR->origin_x++;
                D_8023DE40 += 60;
            }
            break;
        case 6:
            if (D_8023DE44 >= 0x37) {
                PANEL_CURSOR->origin_y--;
                D_8023DE44 -= 72;
            }
            break;
        case 7:
            if (D_8023DE44 < 0x37) {
                PANEL_CURSOR->origin_y++;
                D_8023DE44 += 72;
            }
            break;
    }
}

/*
 * Start scrolling outside the margin defined by columns 1 and 8 and
 * rows 1 and 4 relative to the origin. An active direction blocks its
 * opposite. After any whole cell shift, each remaining bit applies the
 * previous cursor position minus the latest one to its screen offset.
 */
void cutscene_panel_update_grid_scroll(void) {
    u8 f = PANEL_CURSOR->field_23A;
    s32 sy = PANEL_CURSOR->origin_y;
    u32 sx = PANEL_CURSOR->origin_x;
    s16 y = PANEL_CURSOR->y - 0x36;
    s16 x = PANEL_CURSOR->x - 0x34;
    s16 top = (sy + 1) * 72;
    s16 right = (sx + 8) * 60;
    s16 bot = (sy + 4) * 72;
    s16 left = (sx + 1) * 60;
    /* Masks 0x01 and 0x02 track left and right. The right limit permits equality. */
    if (x < (s16)left && !(f & 2)) {
        if (PANEL_CURSOR->left < sx) {
            f |= 1;
        }
    } else if ((s16)right < x && !(f & 1)) {
        if (PANEL_CURSOR->origin_x <= PANEL_CURSOR->right) {
            f |= 2;
        }
    }
    /* Masks 0x04 and 0x08 track up and down. The bottom limit also permits equality. */
    if ((s16)top > y && !(f & 8)) {
        if (PANEL_CURSOR->origin_y > PANEL_CURSOR->top) {
            f |= 4;
        }
    } else if ((s16)bot < y && !(f & 4)) {
        if (PANEL_CURSOR->origin_y <= PANEL_CURSOR->bottom) {
            f |= 8;
        }
    }
    /*
     * Shift left at offset 113 or higher and right below -7.
     * A reversal can clear the bit at a shift or back across the 53 split.
     */
    if (f & 1) {
        if (D_8023DE40 >= 0x71) {
            cutscene_panel_shift_grid_origin(4);
            if (PANEL_CURSOR->x_history[2] - PANEL_CURSOR->x_history[1] < 0) {
                f &= 0xE;
            }
        } else if (D_8023DE40 < 0x35) {
            if (PANEL_CURSOR->x_history[2] - PANEL_CURSOR->x_history[1] < 0) {
                f &= 0xE;
            }
        }
        if (f & 1) {
            D_8023DE40 += PANEL_CURSOR->x_history[2] - PANEL_CURSOR->x_history[1];
        }
    }
    if (f & 2) {
        if (D_8023DE40 < -7) {
            cutscene_panel_shift_grid_origin(5);
            if (PANEL_CURSOR->x_history[2] - PANEL_CURSOR->x_history[1] > 0) {
                f &= 0xD;
            }
        } else if (D_8023DE40 >= 0x35) {
            if (PANEL_CURSOR->x_history[2] - PANEL_CURSOR->x_history[1] > 0) {
                f &= 0xD;
            }
        }
        if (f & 2) {
            D_8023DE40 += PANEL_CURSOR->x_history[2] - PANEL_CURSOR->x_history[1];
        }
    }
    /* Shift up at offset 127 or higher and down below -17, with a split at 55. */
    if (f & 4) {
        if (D_8023DE44 >= 0x7F) {
            cutscene_panel_shift_grid_origin(6);
            if (PANEL_CURSOR->y_history[2] - PANEL_CURSOR->y_history[1] < 0) {
                f &= 0xB;
            }
        } else if (D_8023DE44 < 0x37) {
            if (PANEL_CURSOR->y_history[2] - PANEL_CURSOR->y_history[1] < 0) {
                f &= 0xB;
            }
        }
        if (f & 4) {
            D_8023DE44 += PANEL_CURSOR->y_history[2] - PANEL_CURSOR->y_history[1];
        }
    }
    if (f & 8) {
        if (D_8023DE44 < -0x11) {
            cutscene_panel_shift_grid_origin(7);
            if (PANEL_CURSOR->y_history[2] - PANEL_CURSOR->y_history[1] > 0) {
                f &= 7;
            }
        } else if (D_8023DE44 >= 0x37) {
            if (PANEL_CURSOR->y_history[2] - PANEL_CURSOR->y_history[1] > 0) {
                f &= 7;
            }
        }
        if (f & 8) {
            D_8023DE44 += PANEL_CURSOR->y_history[2] - PANEL_CURSOR->y_history[1];
        }
    }
    PANEL_CURSOR->field_23A = f;
    /* Reclip using the updated origin only while a scroll bit remains set. */
    if (f) {
        cutscene_panel_clip_grid_areas(PANEL_CURSOR->origin_x, PANEL_CURSOR->origin_y);
    }
}

/*
 * Advance the animation, apply held directions or stick input, clamp and
 * record the cursor, then test idle hits and update scrolling. Movement
 * clears the hit state even when the resulting position stays unchanged.
 */
void cutscene_panel_update_grid_cursor(void) {
    s8 *stick = (s8 *)D_800C47F0[0];
    float x = 0.0f, y = 0.0f;
    s32 digital_move = 0;
    u8 sample_index;
    u16 *buttons;
    PanelPositionState *history;

    if (!STATE) {
        return;
    }
    /* Cycle ticks 0 to 15 before checking suppression so the animation clock keeps running. */
    PANEL_CURSOR->frame++;
    if ((PANEL_CURSOR->frame >> 2) >= 4) {
        PANEL_CURSOR->frame = 0;
    }
    if (PANEL_CURSOR->field_23B == 1) {
        return;
    }

    /*
     * The four independent 15 pixel steps allow diagonals. Opposite
     * directions cancel displacement but still block the analog stick.
     */
    buttons = &D_800E79B0;
    if (*buttons & 0x800) {
        PANEL_CURSOR->y -= 15;
        digital_move = 1;
    }
    if (*buttons & 0x400) {
        PANEL_CURSOR->y += 15;
        digital_move = 1;
    }
    if (*buttons & 0x100) {
        PANEL_CURSOR->x += 15;
        digital_move = 1;
    }
    if (*buttons & 0x200) {
        PANEL_CURSOR->x -= 15;
        digital_move = 1;
    }
    if ((stick != 0) & (digital_move != 1)) {
        /* Unsigned wrap admits values below -4 as well as above 4 on each axis. */
        if ((u8)(stick[2] + 4) >= 9) {
            x = stick[2] / 3.0f;
        }
        if ((u8)(stick[3] + 4) >= 9) {
            y = stick[3] / 3.0f;
        }
        /* Truncate the scaled axes toward zero and invert Y. A stick Y of 9 moves up 3 pixels. */
        if (x > 0) {
            PANEL_CURSOR->x += (s16)x;
        }
        if (x < 0) {
            PANEL_CURSOR->x += (s16)x;
        }
        if (y < 0) {
            PANEL_CURSOR->y -= (s16)y;
        }
        if (y > 0) {
            PANEL_CURSOR->y -= (s16)y;
        }
    }
    /* Include the far edge of the last cell and retain the (52, 54) cursor bias. */
    if (PANEL_CURSOR->x <= PANEL_CURSOR->left * 60 + 52) {
        PANEL_CURSOR->x = PANEL_CURSOR->left * 60 + 52;
    } else if (PANEL_CURSOR->x > (PANEL_CURSOR->right + 1) * 60 + 52) {
        PANEL_CURSOR->x = (PANEL_CURSOR->right + 1) * 60 + 52;
    }
    if (PANEL_CURSOR->y <= PANEL_CURSOR->top * 72 + 54) {
        PANEL_CURSOR->y = PANEL_CURSOR->top * 72 + 54;
    } else if (PANEL_CURSOR->y > (PANEL_CURSOR->bottom + 1) * 72 + 54) {
        PANEL_CURSOR->y = (PANEL_CURSOR->bottom + 1) * 72 + 54;
    }

    /*
     * Shift X and Y samples from 6 through 0 into 7 through 1. The new
     * position replaces sample 1, leaving the prior position in sample 2.
     */
    sample_index = 7;
    history = STATE;
    do {
        u8 *sample = (u8 *)history + sample_index * 4;
        *(s32 *)(sample + 0x1B4) = *(s32 *)(sample + 0x1B0);
        *(s32 *)(sample + 0x1DC) = *(s32 *)(sample + 0x1D8);
        sample_index--;
    } while (sample_index != 0);

    PANEL_CURSOR->x_history[1] = PANEL_CURSOR->x;
    PANEL_CURSOR->y_history[1] = PANEL_CURSOR->y;
    /*
     * An idle miss leaves the old state. A hit in state 2 can update
     * the slot and placement without changing that state to 1.
     */
    if (((digital_move != 1) & (x == 0.0f)) && y == 0.0f) {
        if ((u8)func_0028FCE8(0) && STATE->field23C != 2) {
            STATE->field23C = 1;
        }
    } else {
        STATE->field23C = 0;
    }
    cutscene_panel_update_grid_scroll();
}

/* === Script access to the grid cursor === */

/* Command 0x88 stores the low byte. Exactly 1 suppresses cursor drawing and movement. */
void cutscene_panel_set_cursor_suppression(int value)
{
    PanelCursor *state = PANEL_CURSOR;

    state->field_23B = value;
}

/* Command 0x87 returns 0 for hit state 1 and 1 for every other state. */
int cutscene_panel_cursor_hit_is_not_ready(void) {
    return PANEL_CURSOR->field_23C != 1;
}

/* Command 0x8C writes the low byte directly. Setting 1 bypasses fresh slot selection. */
void cutscene_panel_set_cursor_hit_state(int value)
{
    PanelCursor *state = PANEL_CURSOR;

    state->field_23C = value;
}

/* === Roster query and background images === */
/* Check HP and status bit 2 for the first matching class. */
s32 cutscene_first_class_match_is_petrified_or_at_zero_hp(u8 class_id) {
    u8 character_index;
    for (character_index = 0; character_index < 100; character_index++) {
        /*
         * class_ids_are_equivalent accepts equivalent primary classes. Return 1 for petrification
         * or zero HP on the first match. Otherwise return 0, including on a miss.
         */
        if (class_ids_are_equivalent(g_player_character_records[character_index].record.primary_class_id, class_id)) {
            if (g_player_character_records[character_index].record.status_flags & CHARACTER_STATUS_PETRIFIED) {
                return 1;
            }
            return g_player_character_records[character_index].record.hp == 0;
        }
    }
    return 0;
}

/* Locate the palette after the padded image rows and draw the background at (0, 0). */
void cutscene_draw_background_image(struct TitleImageHeader *image) {
    u16 w = image->width;
    s32 row;
    s32 h;
    if (image->field03 == 3) {
        row = ((u32)(w + 3) >> 2) << 4;
    } else if (image->field03 == 2) {
        row = ((u32)(w + 3) >> 2) << 3;
    } else if (image->field03 == 1) {
        row = ((u32)(w + 7) >> 3) << 3;
    } else {
        row = ((u32)(w + 15) >> 4) << 3;
    }
    h = image->height;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8023DF48);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (row * h + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_002878C0(image, 0, 0);
}

/* Load the area texture and palette at grid image index 133 + slot, starting at offset 0x214. */
static void func_00290A78(u8 slot) {
    TitleImageHeader *image = *(TitleImageHeader **)(0x214 + ((u32)g_cutscene_panel_position_state + ((u32)slot << 2)));
    u32 palette_offset = (((image->width + 15U) >> 4) << 3) * image->height;
    u8 *pixels = image->pixels;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (palette_offset + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)pixels);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07014050);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x070FF400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400400, 0x00014050);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* === Animated panel bounds === */

/*
 * For resource zero, cutscene command 0x3B supplies start edges (a, b),
 * end edges (c, d), duration e and hold f. Values narrow to signed
 * halfwords. Use a positive duration because drawing divides by it.
 * Starting again reuses the record and resets the step to zero.
 */
void cutscene_panel_bounds_start(s32 a, s32 b, s32 c, s32 d, s32 e, s32 f) {
    D_8022A980 = 0x80;
    if (D_8023DE38 == ((void *)0)) {
        /* Seven halfwords hold the two pairs of edges and the three timing fields. */
        D_8023DE38 = resource_alloc(0xE);
    }
    D_8023DE38->start_top = a;
    D_8023DE38->start_bottom = b;
    D_8023DE38->end_top = c;
    D_8023DE38->end_bottom = d;
    D_8023DE38->step = 0;
    D_8023DE38->duration = e;
    D_8023DE38->field0C = f;
}

/*
 * Advance one step per update. On the update after reaching the end,
 * release the record if hold is zero. A nonzero hold keeps the final bands.
 */
void cutscene_panel_bounds_update(void) {
    PanelBoundsTransition *p = D_8023DE38;
    if (p != ((void *)0)) {
        if (p->step == p->duration) {
            if (p->field0C == 0) {
                resource_free(p);
                D_8023DE38 = ((void *)0);
            }
        } else {
            p->step++;
        }
    }
}

#define DRAW_FLAT_BAND(left, top, right, bottom) { \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(right * 4, 12, 12) | \
                     COMBAT_DRAW_FIELD(bottom * 4, 0, 12), \
                     COMBAT_DRAW_FIELD(left * 4, 12, 12) | COMBAT_DRAW_FIELD(top * 4, 0, 12)); \
    COMBAT_DRAW_PAIR(0xE1000000, 0); \
    COMBAT_DRAW_PAIR(0xF1000000, 0); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Draw flat bands in the 320 by 240 view or textured bands in the 640 by 480 view. */
void func_00290D50(void) {
    s32 top;
    s32 bottom;

    if (D_8023DE38 == 0) {
        return;
    }
    /*
     * Each edge uses start + (end - start) * step / duration.
     * Integer division truncates toward zero before the addition.
     */
    top = func_00283D94(D_8023DE38->end_top, D_8023DE38->start_top,
                        D_8023DE38->step, D_8023DE38->duration);
    bottom = func_00283D94(D_8023DE38->end_bottom, D_8023DE38->start_bottom,
                           D_8023DE38->step, D_8023DE38->duration);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8023DFB8);
    if (func_00042c30() == 0) {
        DRAW_FLAT_BAND(0, 0, 319, top);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_FLAT_BAND(0, bottom, 320, 240);
    } else {
        /* The textured branch reads area texture 0 from the grid state. */
        func_00290A78(0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        PANEL_RECT(0, 0, 640, top, 0, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        PANEL_RECT(0, bottom, 640, 480, 0, 0);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8023E008);
}

/*
 * Command 0x3C returns 1 only while the step differs from the duration.
 * A held final position and an absent record both report completion.
 */
s32 cutscene_panel_bounds_is_active(void) {
    PanelBoundsTransition *p = D_8023DE38;
    s32 r = 0;
    if (p != ((void *)0)) {
        r = p->step != p->duration;
    }
    return r;
}

/* Release the transition and clear its pointer regardless of the hold value. */
void cutscene_panel_bounds_free(void) {
    resource_free(D_8023DE38);
    D_8023DE38 = ((void *)0);
}
