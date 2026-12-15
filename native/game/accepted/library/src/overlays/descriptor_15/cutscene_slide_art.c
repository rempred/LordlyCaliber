/*
 * Slide artwork, placement lists and position based color for descriptor 15.
 *
 * D_801BA6B0 owns resource 0x315736. Its directories at header indices 9 and 10 supply
 * two different placement formats. Directory 6 holds two RGB triples per selector. The
 * renderer passes the low selector byte D_801BA70D to the row readers and uses it again
 * for color.
 *
 * When editing placement lists, keep the byte offsets relative to each directory,
 * preserve the full row stride and terminate each list with ID -1. The renderer counts
 * entries using null outputs before it allocates and fills them.
 */

#include "common/bcopy.h"
#include "common/types.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/descriptor_10_resource_header.h"
#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_indexed_pixels.h"

/*
 * A B5 part occupies 16 bytes before its pixels. The first eight include width and
 * height.
 */
typedef struct ImageRecord {
    Descriptor10ResourceHeader header;
    u32 field08;
    struct ImageRecord *next;
} ImageRecord;

typedef float f32;

static s32 *D_801BA6B0;
static s16 *D_801BA6B4;
static u8 *D_801BA6B8;
static u8 *D_801BA6BC;

extern u8 D_801BA70D;

u32 resource_read_header_size(u32 handle);
void *resource_dma_read(void *destination, u32 handle);

/* === Vertex and image layout === */

/* Write a 16 byte vertex with texture coordinates scaled by 64 and alpha 255. */
void cutscene_write_textured_vertex(CombatDrawVertex *vertex, int xInput, int yInput, int uInput, int vInput)
{
    short x = xInput;
    short y = yInput;
    short u = uInput;
    short v = vInput;
    bzero(vertex, 16);
    vertex->x = x;
    vertex->y = y;
    vertex->u = (unsigned int)u << 6;
    vertex->v = (unsigned int)v << 6;
    vertex->field_0C[3] = 255;
}

/*
 * B5 type 1 uses size 2 rows, type 3 uses size 3 rows and the remaining types store two
 * planes with size codes 2 and 1.
 */
/* Keep the width loads in each format branch for the retail call schedule. */
#define MEASURE_RECORD(out, type, item) { \
    if ((type) == 1) { \
        (out) = (int)campaign_image_row_bytes(2, (item)->header.width) * (item)->header.height; \
    } else if ((type) == 3) { \
        (out) = (int)campaign_image_row_bytes(3, (item)->header.width) * (item)->header.height; \
    } else { \
        (out) = (int)(campaign_image_row_bytes(2, (item)->header.width) + \
                      campaign_image_row_bytes(1, (item)->header.width)) * (item)->header.height; \
    } \
}

/*
 * Copy an unpacked image into new storage and free the input. Return either a single
 * image or a B5 header with linked parts. A B5 bank must contain at least one part.
 */
void *cutscene_slide_unpack_image(void *input)
{
    Descriptor10ResourceHeader *header = input;
    ImageRecord *record, **link;
    int payload, bytes;
    unsigned int index;
    Descriptor10ResourceHeader *copy;

    if (*(u16 *)header == 0x4235) {
        /*
         * Byte 3 counts parts. The first allocation includes the outer eight byte
         * header and the first 16 byte record.
         */
        record = (ImageRecord *)(header + 1);
        MEASURE_RECORD(payload, header->field_02, record);
        bytes = payload + 24;
        copy = resource_alloc(bytes);
        memcpy_aligned(copy, header, bytes);
        link = &((ImageRecord *)(copy + 1))->next;
        *link = 0;
        for (index = 1; index < header->flags; index++) {
            /*
             * Walk the packed source using the previous payload length. Each successor
             * gets its own allocation and a new link.
             */
            record = (ImageRecord *)((u8 *)record + (payload + 16));
            MEASURE_RECORD(payload, header->field_02, record);
            bytes = payload + 16;
            *link = resource_alloc(bytes);
            memcpy_aligned(*link, record, bytes);
            link = &(*link)->next;
            *link = 0;
        }
        resource_free(header);
        return copy;
    }
    {
        Descriptor10ResourceHeader *image = input;
        void *single;
        /* For a single image, byte 3 selects the padded row stride. */
        payload = 8 + (int)campaign_image_row_bytes(image->flags, image->width) * image->height;
        single = resource_alloc(payload);
        memcpy_aligned(single, input, payload);
        resource_free(input);
        return single;
    }
}

/* === Slide placement and color tables === */

/* Read the shared resource once and resolve its three directory addresses. */
void cutscene_slide_load_art_tables(void)
{
    u16 *header = resource_alloc(resource_read_header_size(0x315736));
    s32 color_offset;
    s32 sequence_offset;
    s32 table_offset;

    resource_dma_read(header, 0x315736);
    /* These unsigned halfwords are byte offsets from the start of the resource. */
    color_offset = header[6];
    sequence_offset = header[9];
    table_offset = header[10];
    D_801BA6B0 = (s32 *)header;
    D_801BA6BC = (u8 *)header + color_offset;
    D_801BA6B4 = (s16 *)((u8 *)header + sequence_offset);
    D_801BA6B8 = (u8 *)header + table_offset;
}

/* Release the backing allocation. The directory pointers still refer to it. */
void cutscene_slide_free_art_tables(void)
{
    resource_free(D_801BA6B0);
}

/*
 * Read a unit row by sequence and zero based index. Return its ID and optionally write
 * selector, pose sequence, X, Y and Z in order. ID -1 leaves every output alone.
 */
s16 cutscene_slide_read_unit_row(s32 sequence, s32 index, s32 *out1, s32 *out2, s32 *out3,
                  s32 *out4, s32 *out5)
{
    s16 *record = (s16 *)((u8 *)D_801BA6B4 + D_801BA6B4[sequence]);
    /* Each row spans 11 halfwords even though the renderer uses only the first six. */
    record += index * 11;

    if (record[0] != -1) {
        if (out1) *out1 = record[1];
        if (out2) *out2 = record[2];
        if (out3) *out3 = record[3];
        if (out4) *out4 = record[4];
        if (out5) *out5 = record[5];
    }
    return record[0];
}

/*
 * Read a 13 halfword object row for a temporary roster entry. Return the body key or -1
 * at the terminator. Optional outputs give the secondary class word, sequence, X, Y, Z,
 * flags and two screen coordinates.
 */
s32 cutscene_slide_read_object_row(s32 sequence, s32 index, s32 *out1, s32 *out2, s32 *out3, s32 *out4,
                  s32 *out5, s32 *out6, s32 *out7, s32 *out8)
{
    /*
     * As in the unit list, the signed sequence offset is in bytes and the row stride is
     * in halfwords.
     */
    s16 *record = (s16 *)(D_801BA6B8 + ((s16 *)D_801BA6B8)[sequence]);
    record += index * 13;
    if (record[0] != -1) {
        if (out1) {
            *out1 = record[1];
        }
        if (out2) {
            *out2 = record[2];
        }
        if (out3) {
            *out3 = record[3];
        }
        if (out4) {
            /* Only the Y field expands the 0x8000 bit pattern to 0x80000000. */
            if ((u16)record[4] == 0x8000) {
                *out4 = 0x80000000;
            } else {
                *out4 = record[4];
            }
        }
        if (out5) {
            *out5 = record[5];
        }
        if (out6) {
            *out6 = record[6];
        }
        if (out7) {
            *out7 = record[7];
        }
        if (out8) {
            *out8 = record[8];
        }
    }
    return record[0];
}

/*
 * Write the slide tint to three floating point outputs. A coordinate sum of -190 or
 * less selects the second RGB triple. A sum of 190 or more selects the first. Values
 * between them interpolate linearly.
 */
void cutscene_slide_interpolate_rgb(u8 *data, f32 *red, f32 *green, f32 *blue)
{
    s16 *values = (s16 *)data;
    /* Entry offsets 0x16 and 0x1A are position[0] and position[2]. */
    s32 y = values[11];
    s32 height = values[13];
    f32 position = height + y + 190;
    u8 *colors = D_801BA6BC + D_801BA70D * 6;
    f32 weight;
    if (position < 0.0f) {
        position = 0.0f;
    } else if (380.0f < position) {
        position = 380.0f;
    }
    /* The second triple's weight falls from 380 to zero across the clamped interval. */
    weight = 380.0f - position;
    *red = weight * ((f32)colors[3] - (f32)colors[0]) / 380.0f + (f32)colors[0];
    *green = weight * ((f32)colors[4] - (f32)colors[1]) / 380.0f + (f32)colors[1];
    *blue = weight * ((f32)colors[5] - (f32)colors[2]) / 380.0f + (f32)colors[2];
}
/* === Texture tile commands === */

/* Same code as func_001FCB28 apart from placement-relative jumps. */
#define PAIR COMBAT_DRAW_PAIR
#define LOAD_FLAGS \
    (COMBAT_DRAW_FIELD(7, 24, 3) | COMBAT_DRAW_FIELD(cmt, 18, 2) | \
     COMBAT_DRAW_FIELD(maskt, 14, 4) | COMBAT_DRAW_FIELD(shiftt, 10, 4) | \
     COMBAT_DRAW_FIELD(cms, 8, 2) | COMBAT_DRAW_FIELD(masks, 4, 4) | \
     COMBAT_DRAW_FIELD(shifts, 0, 4))
#define RENDER_FLAGS \
    (COMBAT_DRAW_FIELD(palette, 20, 4) | COMBAT_DRAW_FIELD(cmt, 18, 2) | \
     COMBAT_DRAW_FIELD(maskt, 14, 4) | COMBAT_DRAW_FIELD(shiftt, 10, 4) | \
     COMBAT_DRAW_FIELD(cms, 8, 2) | COMBAT_DRAW_FIELD(masks, 4, 4) | \
     COMBAT_DRAW_FIELD(shifts, 0, 4))
#define COORD(x, y, shift, prefix) \
    ((prefix) | COMBAT_DRAW_FIELD((u32)(x) << (shift), 12, 12) | COMBAT_DRAW_FIELD((u32)(y) << 2, 0, 12))
#define TEXTURE(imageWord, loadWord, renderWord, imageWidth, line, xshift) { \
    PAIR((imageWord) | (((imageWidth) - 1) & 0xFFF), (u32)image); \
    PAIR((loadWord) | (((line) & 0x1FF) << 9), LOAD_FLAGS); \
    PAIR(0xE6000000, 0); \
    PAIR(COORD(x0, y0, xshift, 0xF4000000), COORD(x1, y1, xshift, 0x07000000)); \
    PAIR(0xE7000000, 0); \
    PAIR((renderWord) | (((line) & 0x1FF) << 9), RENDER_FLAGS); \
    PAIR(COORD(x0, y0, 2, 0xF2000000), COORD(x1, y1, 2, 0)); \
}

/* Emit tiles only for types 0 (formats 2, 3), 3 (0, 1, 2) and 4 (0, 1). */
/* The height argument is an unused ABI slot. End coordinates are inclusive.
 * Signed shifts in the line calculations retain the original negative-input
 * rounding. Coordinate packing uses unsigned shifts before masking.
 * Plain compound command macros and prefix-first field packing preserve the
 * compiler's command scheduling. The do/while wrappers retain extra loop notes.
 */
void cutscene_slide_load_texture_tile(void *image, int type, int format, int width, int height,
                   int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt,
                   u32 shifts, u32 shiftt)
{
    switch (type) {
    case 0:
        switch (format) {
        case 2:
            TEXTURE(0xFD100000, 0xF5100000, 0xF5100000, width,
                    (int)(((u32)x1 - (u32)x0) * 2 + 9) >> 3, 2);
            return;
        case 3:
            TEXTURE(0xFD180000, 0xF5180000, 0xF5180000, width,
                    (int)(((u32)x1 - (u32)x0) * 2 + 9) >> 3, 2);
            return;
        }
        return;
    case 3:
        switch (format) {
        case 0:
            TEXTURE(0xFD680000, 0xF5680000, 0xF5600000, width >> 1,
                    (((int)((u32)x1 - (u32)x0 + 1) >> 1) + 7) >> 3, 1);
            return;
        case 1:
            TEXTURE(0xFD680000, 0xF5680000, 0xF5680000, width,
                    (int)((u32)x1 - (u32)x0 + 8) >> 3, 2);
            return;
        case 2:
            TEXTURE(0xFD700000, 0xF5700000, 0xF5700000, width,
                    (int)(((u32)x1 - (u32)x0) * 2 + 9) >> 3, 2);
            return;
        }
        return;
    case 4:
        switch (format) {
        case 0:
            TEXTURE(0xFD880000, 0xF5880000, 0xF5800000, width >> 1,
                    (((int)((u32)x1 - (u32)x0 + 1) >> 1) + 7) >> 3, 1);
            return;
        case 1:
            TEXTURE(0xFD880000, 0xF5880000, 0xF5880000, width,
                    (int)((u32)x1 - (u32)x0 + 8) >> 3, 2);
            return;
        }
        return;
    }
}

const char D_801B9B88[4] = "";
const char D_801B9B8C[12] = "%s Scene %d";
const char D_801B9B98[12] = "999:59:59";
const char D_801B9BA4[20] = "%d:%02d:%02d";
