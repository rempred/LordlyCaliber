/*
 * Build and display the stored cutscene slides for descriptor 15.
 *
 * Start with cutscene_slide_render_to_buffer. D_801B9520 selects the art and placement
 * path for each slide. D_801B9530 supplies the X and Y translation shared by both
 * layers. D_801BA608 holds the layer transforms and image objects during rendering. A
 * separate queue sorts poses built from temporary BattleRosterRecord entries.
 *
 * To change the cast or its placement, follow the two row readers in func_001E4C74. To
 * change a pose, follow the sequence commands in func_001E8DD8. The renderer steps
 * poses while preparing the image. Playback draws the resulting pixels from D_801BA5E0
 * and uses the timing in cutscene_caption_sequence.c.
 *
 * Seven playback indices share five allocations. Keep a slide available until its last
 * blend finishes. Changing the 320 by 240 image size also affects the target
 * allocation, projection bounds, copy length and strip sizes.
 */

#include "common/bcopy.h"
#include "game/battle_image_strip.h"
#include "game/boot_archive_record.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/descriptor_15_draw_entry.h"
#include "game/descriptor_15_image_resources.h"
#include "game/descriptor_15_image_slots.h"
#include "game/descriptor_15_panel.h"
#include "game/descriptor_15_pose_key.h"
#include "game/descriptor_15_scene_record.h"
#include "game/descriptor_15_sprite.h"
#include "game/descriptor_15_texture.h"
#include "game/dispatch_view.h"
#include "game/loader_2447a0_texture.h"
#include "game/loader_2447a0_vertex.h"
#include "game/ovl00_image_layout.h"
#include "game/ovl16_list.h"

static const ResourceArchiveTemplate D_801BA460 = { { 0 } };
u8 D_801BA604;
extern CombatDrawCommand D_801B9578[];
extern CombatDrawCommand D_801B95C8[];
extern CombatDrawCommand D_801B95D8[];
extern CombatDrawCommand D_801B95E8[];
extern CombatDrawCommand D_801B95F8[];
extern float D_801B956C;
extern float D_801B9570;
extern float D_801B9574;
static const double D_801BA470;
extern u8 D_801BA70D;
extern CombatDrawCommand D_801B9608[];
extern CombatDrawCommand D_801B9618[];
u8 *D_801BA704;
u8 *D_801BA6FC;
CombatDrawCommand *D_801BA700;
Loader244Vertex *D_801BA6E8;
DispatchMatrix *D_801BA708;
extern const CombatDrawCommand D_801869C8[];
extern CombatDrawCommand D_801B9628[];
extern CombatDrawCommand D_801B9698[];
extern CombatDrawCommand D_801B9710[];
extern float D_801B954C;
extern float D_801B9554;
extern float D_801B9558;
extern float D_801B9560;
extern float D_801B9550;
extern float D_801B955C;
extern float D_801B9564;
extern float D_801B9568;
extern float D_801BA60C;
extern float D_801BA610;
extern float D_801BA614;
extern float D_801BA618;
extern float D_801BA61C;
extern float D_801BA620;
extern float D_801BA624;
extern float D_801BA628;
extern float D_801BA62C;
extern s16 D_801B9520[];
extern s16 D_801B9530[][2];
extern const double D_801BA4D0;
extern const double D_801BA4D8;
extern CombatDrawCommand D_801B9770[];
extern CombatDrawCommand D_801B97D8[];

void *resource_dma_read(void *destination, u32 key);
u32 resource_read_header_size(u32 key);
void *resource_free(void *allocation);
void *resource_alloc(u32 bytes);
u32 func_0000ABE0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);
s32 cutscene_background_begin_decode(u8 *data, u8 first, u8 second);
void *cutscene_background_finish_decode(void);
void *cutscene_slide_unpack_image(void *data);
void *resource_load_decompressed(u32 key);
void func_00022e90(float matrix[4][4], float x, float y, float z);
void guMtxF2L(float matrix[4][4], void *fixed);
void cutscene_slide_interpolate_rgb(u8 *entry, float *red, float *green, float *blue);
void guScale(void *matrix, float x, float y, float z);
void cutscene_write_textured_vertex(CombatDrawVertex *vertex, int x, int y, int u, int v);
u32 campaign_image_row_bytes(s32 size, u32 width);
u32 campaign_image_aligned_width(s32 size, u32 width);
void cutscene_slide_load_texture_tile(void *image, int type, int format, int width, int height, int x0, int y0, int x1, int y1,
                   u32 palette, u32 cms, u32 cmt, u32 masks, u32 maskt, u32 shifts, u32 shiftt);
s16 cutscene_slide_read_unit_row(s32 sequence, s32 index, s32 *, s32 *, s32 *, s32 *, s32 *);
s32 cutscene_slide_read_object_row(s32 sequence, s32 index, s32 *, s32 *, s32 *, s32 *, s32 *, s32 *, s32 *, s32 *);
void func_000225d0(void *matrix, float left, float right, float bottom, float top,
                   float near_plane, float far_plane, float scale);
void guTranslate(void *matrix, float x, float y, float z);
void func_00023018(void *, float, float, float);
void campaign_load_texture_tile(void *image, u32 texture_memory, u32 tile, int type, int format,
                   int width, int height, int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt, u32 shifts, u32 shiftt);
u32 os_virtual_to_physical(void *address);
extern void *memcpy_00023884(void *, const void *, unsigned int);
void func_00020d40(float view[4][4], float, float, float, float, float, float, float, float, float);
u8 campaign_read_sprite_sequence_command(s32 id, s32 sequence, u32 command, u8 *first, u8 *second, u8 *third);
void campaign_reset_scene_resource_arena(void);
void func_001CF9C0(void);
float __builtin_sqrtf(float value);
float func_0002d3e0(float horizontal, float depth);
void cutscene_slide_load_art_tables(void);
void cutscene_slide_free_art_tables(void);
void campaign_init_sprite_pool(void);
void func_001D143C(void);
void func_00019c04(void *start, u32 length, u32 ucode, u32 flags);
void func_00019e10(void);

s32 cutscene_slide_draw_entry(Descriptor15DrawEntry *entry);

/* === Base layer and sprite resources === */

/*
 * Return the first layer image for the low selector byte. D_801BA604 chooses between
 * directory record word zero and the key table at resource 4.
 */
static void *func_001E3440(s32 index)
{
    u32 *table, *record;
    u32 key, bytes;
    u8 *source, *decoded;

    if (D_801BA604 == 0) {
        table = resource_dma_read(0, 0x16B3D18);
        record = resource_dma_read(0, table[index]);
        key = record[0];
        resource_free(table);
        resource_free(record);
    } else {
        u32 *keys = resource_dma_read(0, 4);
        key = keys[index];
        resource_free(keys);
    }
    bytes = resource_read_header_size(key);
    source = resource_dma_read(0, key);
    /*
     * HU and B5 here use the scheduled decoder with source release and a header on
     * single image output.
     */
    if (*(u16 *)source == 0x4855) {
        cutscene_background_begin_decode(source, 1, 0);
        decoded = cutscene_background_finish_decode();
    } else if (*(u16 *)source == 0x4235) {
        cutscene_background_begin_decode(source, 1, 0);
        decoded = cutscene_background_finish_decode();
    } else {
        /*
         * Bytes 2 through 4 identify the archive path. Both this and LZSS feed the
         * image unpacker.
         */
        if (source[2] == '-' && source[3] == 'l' && source[4] == 'h') {
            ResourceArchiveInput input = D_801BA460.input;
            ResourceArchiveRequest request = D_801BA460.request;
            input.buffer = source;
            input.size = bytes;
            boot_resource_archive_load_many(&input, &request, 1);
            decoded = request.buffer;
        } else {
            decoded = resource_alloc(func_0000ABE0(source));
            boot_lzss_decompress(decoded, source);
        }
        resource_free(source);
        decoded = cutscene_slide_unpack_image(decoded);
    }
    return decoded;
}

/* Lay out the part pointers and four byte arrays in one allocation, then free layout. */
static inline void initialize_parts(Descriptor15Sprite *model, u32 *layout)
{
    u32 pointer_bytes, index_bytes, count;
    u8 *cursor, *source, *attributes, *palette_indices, *timers;

    model->count = layout[0];
    model->field1C = layout[1];
    model->field20 = layout[2];
    count = model->count;
    model->field24 = layout[3];
    /* Round each array up to eight bytes before carving out the next one. */
    index_bytes = (count + 7) & ~7U;
    pointer_bytes = (count * sizeof(void *) + 7) & ~7U;
    cursor = resource_alloc(pointer_bytes + index_bytes + index_bytes + index_bytes + index_bytes);
    model->parts = (void **)cursor;
    model->allocation = cursor;
    source = cursor + pointer_bytes;
    model->source = source;
    attributes = source + index_bytes;
    model->attributes = attributes;
    palette_indices = attributes + index_bytes;
    model->palette_indices = palette_indices;
    timers = palette_indices + index_bytes;
    model->timers = timers;
    bzero(model->parts, pointer_bytes);
    bzero(model->attributes, index_bytes);
    bzero(model->timers, index_bytes);
    /*
     * bcopy takes its source first. Part bytes start at 0x20 and layout word 7 gives
     * the palette index array's byte offset.
     */
    bcopy(layout + 8, model->source, model->count);
    bcopy((u8 *)layout + layout[7], model->palette_indices, model->count);
    resource_free(layout);
}

/*
 * Reuse a loaded ID and selector pair or populate the first empty sprite slot. Keep at
 * most ten pairs live because the full scan has no failure exit.
 */
static void func_001E361C(s32 key, s32 selector)
{
    Descriptor15Sprite *scan = D_801BA6F8;
    Descriptor15Sprite *model;
    u32 previous;
    u32 *handles, *layout;
    u32 index;

    for (index = 0; index < 10; index++, scan++) {
        if (scan->id == key && scan->selector == selector) return;
    }
    model = D_801BA6F8;
    index = 9;
    do {
        if (!model->id) goto initialize;
        previous = index;
        model++;
        index--;
    } while (previous != 0);
initialize:
    model->id = key;
    handles = resource_alloc(resource_read_header_size(0x3B6CD0));
    resource_dma_read(handles, 0x3B6CD0);
    /* The ID is one based in this handle table. Zero marks an unused cache slot. */
    model->key = handles[key - 1];
    model->chunks = resource_alloc(resource_read_header_size(model->key));
    resource_dma_read(model->chunks, model->key);
    resource_free(handles);
    /*
     * Chunks 0 through 3 contain pose keys, command sequences, part layout and
     * palettes.
     */
    model->offsets3C = resource_load_decompressed(model->chunks[0]);
    model->offsets38 = resource_load_decompressed(model->chunks[1]);
    layout = resource_load_decompressed(model->chunks[2]);
    model->palettes = resource_load_decompressed(model->chunks[3]);
    model->count44 = model->offsets3C[0] >> 2;
    model->count40 = model->offsets38[0] >> 2;
    model->selector = selector;
    model->field10 = selector;
    model->element = selector;
    initialize_parts(model, layout);
}

/*
 * Load an explicit archive index in a free slot. Tag its ID with 0x8000 and use
 * selector zero for part lookup.
 */
static void func_001E3848(u32 archive, s32 selector)
{
    Descriptor15Sprite *model = D_801BA6F8;
    u32 remaining, previous;
    u32 *handles, *layout;
    remaining = 9;
    do {
        if (!model->id) goto initialize;
        previous = remaining;
        model++;
        remaining--;
    } while (previous != 0);
initialize:
    model->id = selector | 0x8000;
    handles = resource_alloc(resource_read_header_size(archive));
    resource_dma_read(handles, archive);
    model->key = handles[selector];
    model->chunks = resource_alloc(resource_read_header_size(model->key));
    resource_dma_read(model->chunks, model->key);
    resource_free(handles);
    model->offsets3C = resource_load_decompressed(model->chunks[0]);
    model->offsets38 = resource_load_decompressed(model->chunks[1]);
    layout = resource_load_decompressed(model->chunks[2]);
    model->palettes = resource_load_decompressed(model->chunks[3]);
    model->count44 = model->offsets3C[0] >> 2;
    model->count40 = model->offsets38[0] >> 2;
    model->element = 0;
    model->field10 = 0;
    model->selector = 0;
    initialize_parts(model, layout);
}

/*
 * Find the cached sprite by ID and selector. Load the requested part on first use,
 * optionally return its attribute and refresh its timer to 15. A missing sprite returns
 * null.
 */
static void *func_001E3A38(s32 id, s32 *part_index, u32 selector, u8 *attribute)
{
    u32 index;
    for (index = 0; index < 10; index++) {
        Descriptor15Sprite *model = &((Descriptor15Sprite *)D_801BA6F8)[index];
        if (model->id == id && model->selector == selector) {
            s32 part = *part_index;
            if (!model->parts[part]) {
                /*
                 * Part zero begins at chunk 4. A 0x3634 image is ready to use directly.
                 */
                Descriptor10ResourceHeader *image = resource_load_decompressed(model->chunks[part + 4]);
                u16 magic = *(u16 *)image;
                if (magic == 0x5554) {
                    /*
                     * Each palette spans 256 halfwords. Out of range page selectors
                     * fall back to page zero.
                     */
                    u16 *palette = model->palettes + 256 * model->palette_indices[part];
                    u8 *output = &model->attributes[part];
                    u32 page = selector < image->field_02 ? selector : 0;
                    model->parts[part] = campaign_decode_sprite_page_and_alpha(image, page, palette, output);
                    resource_free(image);
                } else if (magic == 0x3634) {
                    model->parts[part] = image;
                }
            }
            if (attribute) *attribute = model->attributes[part];
            model->timers[part] = 15;
            return model->parts[part];
        }
    }
    return 0;
}

/* === Texture command fields === */

#define WIDTH(image) campaign_image_aligned_width((image)->flags, (image)->width)

/* Pack the scaled inclusive right edge in the upper 12 bit coordinate field. */
static inline u32 width_bits(u32 width, int multiplier)
{
    width--;
    width *= multiplier;
    width &= 0xFFF;
    width <<= 12;
    return width;
}

/* Round bytes up to eight byte units and place the low nine bits at bit 9. */
static inline u32 tile_line(u32 width)
{
    width += 7;
    width >>= 3;
    width &= 511;
    width <<= 9;
    return width;
}

/* Select tile 7 for the end of a texture load. */
static inline u32 tile_end(u32 coord)
{
    return coord | 0x07000000;
}

/* Combine the line field with the existing tile bits. */
static inline u32 merge_tile(u32 line, u32 tile)
{
    return line | tile;
}

/* Measure the companion plane using its own size code. */
static inline u32 paired_width(Descriptor10ResourceHeader *image)
{
    u32 width;
    /* The KMC barrier keeps the width call within the companion command. */
    do {
        width = WIDTH(image);
    } while (0);
    return width;
}

/* Insert the low 12 bits of a row coordinate into the command word. */
static inline u32 tile_row_word(u32 opcode, u32 row)
{
    return opcode | COMBAT_DRAW_FIELD(row, 0, 12);
}

/* === Temporary roster poses === */

/*
 * Draw a queued pose using mode for rotation, flags for tint and x, y for part offsets.
 * The function returns zero even when base opacity skips the draw.
 */
s32 cutscene_slide_draw_roster_pose(Descriptor15DrawEntry *entry, s32 mode, s32 flags, s32 unused, s32 x, s32 y)
{
    KeyOut1CE key;
    float matrix[4][4];
    float red_bias, green_bias, blue_bias;
    u8 intensity;
    s32 part;
    BattleRosterRecord *record = entry->record;
    /*
     * The pose starts at entry offset 0x38. Its first word doubles as the resource key.
     */
    Descriptor15Panel *pose = (Descriptor15Panel *)&entry->resource_key;
    s32 sequence = pose->image;
    s32 red, green, blue, alpha;
    CombatDrawCommand *single_state, *paired_state, *draw_state = 0;

    s32 remaining, left, top, orientation, drawn;
    u8 *decoded_pixels;
    Descriptor10ResourceHeader *image, *companion;
    s32 left_vertex, left_u, right_vertex, right_u, tile_bytes;
    s32 stride, capacity, right;
    s32 u_left, u_right;
    s32 rows, row, part_alpha;
    int adjusted_red, adjusted_green, adjusted_blue;
    /* The byte at record offset 0xAB and the entry alpha both start at 255. */
    alpha = record->unknown98[0x13] * entry->alpha / 255;
    if (!alpha) {
        return 0;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0x100000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (mode) {
        func_00022e90(matrix, D_801B956C, D_801B9570, D_801B9574);
    } else {
        func_00022e90(matrix, 0.0f, 0.0f, 0.0f);
    }
    /* Pose Z, Y and X contribute to the respective X, Y and Z translations. */
    matrix[3][0] = entry->position[0] + entry->offset[0] + pose->z;
    matrix[3][1] = entry->position[1] + entry->offset[1] + pose->y;
    matrix[3][2] = entry->position[2] + entry->offset[2] + pose->x;
    guMtxF2L(matrix, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9578);
    red = 255;
    green = 255;
    blue = 255;
    red_bias = green_bias = blue_bias = 0.0f;
    COMBAT_DRAW_PAIR(0xE200001C, 0x0C184240);
    if (!flags) {
        single_state = D_801B95C8;
        paired_state = D_801B95D8;
    } else {
        /*
         * Bias the white base color by the signed fields and use the position tint as
         * the environment color.
         */
        red = entry->field28[0] + 255;
        green = entry->field28[1] + 255;
        blue = entry->field28[2] + 255;
        cutscene_slide_interpolate_rgb((u8 *)entry, &red_bias, &green_bias, &blue_bias);
        COMBAT_DRAW_PAIR(0xFB000000, ((u32)red_bias << 24) | (((u32)green_bias & 255) << 16) |
                                         (((u32)blue_bias & 255) << 8) | 1);
        COMBAT_DRAW_PAIR(0xE200001C, 0x0C184240);
        single_state = D_801B95E8;
        paired_state = D_801B95F8;
    }
    for (part = 0;; part++) {
        companion = 0;
        /* A zero channel skips even the key lookup that normally ends the part loop. */
        if (!pose->channels[part]) {
            continue;
        }
        if (!func_001D1554(record->body_resource_key, sequence, part, &key)) {
            break;
        }
        decoded_pixels =
            func_001E3A38(record->body_resource_key, &key.a, record->secondary_class_id.word, &intensity);
        if (!decoded_pixels) {
            /* Retail waits here when a pose part has no image. */
            for (;;) {
            }
        }
        /*
         * Each part scales the same base alpha. Integer division truncates at both
         * steps.
         */
        part_alpha = alpha * pose->channels[part] / 255;
        {
            float r = red_bias, g = green_bias, b = blue_bias;
            /*
             * Substitute 1 for zero intensity. The quotients below only test for
             * clipping. In range, the original components survive.
             */
            if (!intensity) {
                intensity = 1;
            }
            adjusted_red = (float)(red * intensity) / (r + intensity);
            adjusted_green = (float)(green * intensity) / (g + intensity);
            adjusted_blue = (float)(blue * intensity) / (b + intensity);
        }
        if (adjusted_red < 0) {
            red = 0;
        } else if (adjusted_red > 255) {
            red = 255;
        }
        if (adjusted_green < 0) {
            green = 0;
        } else if (adjusted_green > 255) {
            green = 255;
        }
        if (adjusted_blue < 0) {
            blue = 0;
        } else if (adjusted_blue > 255) {
            blue = 255;
        }
        COMBAT_DRAW_PAIR(0xFA000000, ((u32)red << 24) | ((green & 255) << 16) | ((blue & 255) << 8) |
                                         (part_alpha & 255));
        image = (Descriptor10ResourceHeader *)decoded_pixels;
        stride = campaign_image_row_bytes(image->flags, image->width);
        /*
         * A combined type and size halfword of 2 places a second image after the first
         * plane. Both strides share the 4096 byte strip budget.
         */
        if (*(u16 *)&image->field_02 == 2) {
            companion = (Descriptor10ResourceHeader *)((u8 *)(image + 1) + stride * image->height);
            capacity = 4096 / (s32)(stride + campaign_image_row_bytes(companion->flags, companion->width));
            if (draw_state != paired_state) {
                draw_state = paired_state;
                COMBAT_DRAW_PAIR(0xDE000000, (u32)draw_state);
            }
        } else {
            capacity = 4096 / stride;
            if (draw_state != single_state) {
                draw_state = single_state;
                COMBAT_DRAW_PAIR(0xDE000000, (u32)draw_state);
            }
        }
        remaining = image->height;
        left = key.b + x;
        top = y - key.c;
        right = key.d + key.b + x;
        orientation = key.f;
        /* Bit 0 flips horizontal sampling. Bit 1 reverses row order. */
        if (orientation & 1) {
            u_left = key.d - 1;
            u_right = 0;
        } else {
            u_left = 0;
            u_right = key.d - 1;
        }
        /* Size 2 from the two class low bytes multiplies both visual scales by 1.1. */
        if (class_get_unit_size(record->primary_class_id.bytes.low, record->secondary_class_id.bytes.low) ==
            2) {
            key.sx *= D_801BA470;
            key.sy *= D_801BA470;
        }
        drawn = 0;
        guScale(D_801969B0, key.sx, key.sy, 1.0f);
        COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++);
        rows = capacity;
        if (remaining < rows) {
            rows = remaining;
        }
        row = orientation & 2 ? remaining - rows : 0;
        left_vertex = (short)left;
        left_u = (short)u_left;
        right_vertex = (short)(right - 1);
        right_u = (short)u_right;
        tile_bytes = capacity * stride;
        do {
            if (!(orientation & 2)) {
                int y = top - drawn;
                int next_y, bottom_y;
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178, left_vertex, (short)y, left_u, (short)row);
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 1, right_vertex, (short)y, right_u, (short)row);
                next_y = y + 1;
                bottom_y = (short)(next_y - rows);
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 2, left_vertex, bottom_y, left_u, (short)(row + rows - 1));
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 3, right_vertex, bottom_y, right_u, (short)(row + rows - 1));
            } else {
                int y = top - drawn;
                int next_y, bottom_y;
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178, left_vertex, (short)y, left_u, (short)(row + rows - 1));
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 1, right_vertex, (short)y, right_u, (short)(row + rows - 1));
                next_y = y + 1;
                bottom_y = (short)(next_y - rows);
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 2, left_vertex, bottom_y, left_u, (short)row);
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 3, right_vertex, bottom_y, right_u, (short)row);
            }
            COMBAT_DRAW_PAIR(0x01004008, (u32)D_80197178);
            D_80197178 += 4;
            if (companion == 0) {
                cutscene_slide_load_texture_tile(decoded_pixels + 8, image->field_02, image->flags, WIDTH(image), rows, 0, row,
                              WIDTH(image) - 1, row + rows - 1, 0, 0, 0, 0, 0, 0, 0);
            } else {
                CombatDrawCommand *size_cmd, *load_cmd;
                u32 size_width, size_end, primary_end;
                u32 row_coord;
                int end_coord, tile_offset;
                u32 size_row;

                CombatDrawCommand *companion_sync_cmd;
                CombatDrawCommand *companion_size_cmd;
                u32 companion_tile, companion_size_word;
                /*
                 * Size code zero packs two companion samples per byte and halves the
                 * load width.
                 */
                if (companion->flags == 0) {
                    u32 narrow_row;
                    CombatDrawCommand *load_sync;
                    COMBAT_DRAW_PAIR(0xFD880000 |
                        COMBAT_DRAW_FIELD((paired_width(companion) >> 1) - 1, 0, 12),
                        (u32)((u8 *)companion + 8));
                    {
                        u32 line, tile_word;
                        CombatDrawCommand *load_tile = g_display_list_cursor++;
                        line = COMBAT_DRAW_FIELD(((WIDTH(companion) >> 1) + 7) >> 3, 9, 9);
                        /*
                         * Place the companion after a full primary strip in eight byte
                         * units.
                         */
                        tile_offset = tile_bytes / 8 & 511;
                        tile_word = 0xF5880000u;
                        load_sync = g_display_list_cursor;
                        tile_word = tile_offset | tile_word;
                        load_tile->first = line | tile_word;
                        load_tile->second = 0x07000000;
                    }
                    g_display_list_cursor = load_sync + 1;
                    load_sync->first = 0xE6000000;

                    {
                        CombatDrawCommand *load = g_display_list_cursor++;
                        u32 load_word;
                        /* The KMC barrier keeps the row calculation with the load-tile command. */
                        do {
                            narrow_row = row * 4 & 0xFFF;
                        } while (0);
                        load_word = 0xF4000000 | narrow_row;
                        load_sync->second = 0;
                        load->first = load_word;
                        load->second = width_bits(paired_width(companion), 2) |
                                       tile_end((end_coord = (row + rows - 1) * 4 & 0xFFF));
                    }
                    companion_sync_cmd = g_display_list_cursor;
                    g_display_list_cursor = companion_sync_cmd + 1;
                    companion_sync_cmd->first = 0xE7000000;
                    companion_sync_cmd->second = 0;
                    ++g_display_list_cursor;
                    {
                        u32 line_word, tile_base;
                        companion_tile = paired_width(companion);
                        companion_tile = ((companion_tile >> 1) + 7) >> 3;
                        companion_tile &= 511;
                        line_word = companion_tile << 9;

                        tile_base = tile_bytes / 8 & 511;
                        companion_tile = 0xF5800000u;
                        companion_size_cmd = g_display_list_cursor;
                        companion_tile = tile_base | companion_tile;
                        companion_tile = merge_tile(line_word, companion_tile);
                    }
                    companion_sync_cmd[1].first = companion_tile;
                    companion_sync_cmd[1].second = 0;
                    g_display_list_cursor = companion_size_cmd + 1;

                    /* The KMC barrier keeps the tile-size coordinate and opcode together. */
                    do {
                        companion_size_word = 0xF2000000u;
                        companion_size_word |= narrow_row;
                        companion_size_cmd->first = companion_size_word;
                    } while (0);
                    companion_size_cmd->second =
                        COMBAT_DRAW_FIELD((WIDTH(companion) - 1) * 4, 12, 12) | end_coord;
                } else {
                    u32 wide_row;
                    CombatDrawCommand *load_sync;
                    COMBAT_DRAW_PAIR(0xFD880000 | COMBAT_DRAW_FIELD(paired_width(companion) - 1, 0, 12),
                                     (u32)((u8 *)companion + 8));
                    COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD((WIDTH(companion) + 7) >> 3, 9, 9) |
                                         (tile_offset = (tile_bytes / 8 & 511) | 0xF5880000),
                                     0x07000000);
                    load_sync = g_display_list_cursor++;
                    load_sync->first = 0xE6000000;

                    {
                        CombatDrawCommand *load = g_display_list_cursor++;
                        u32 load_word;
                        /* The KMC barrier keeps the row calculation with the load-tile command. */
                        do {
                            wide_row = row * 4 & 0xFFF;
                        } while (0);
                        load_word = 0xF4000000 | wide_row;
                        load_sync->second = 0;
                        load->first = load_word;
                        load->second = width_bits(paired_width(companion), 4) |
                                       tile_end((end_coord = (row + rows - 1) * 4 & 0xFFF));
                    }
                    companion_sync_cmd = g_display_list_cursor;
                    g_display_list_cursor = companion_sync_cmd + 1;
                    companion_sync_cmd->first = 0xE7000000;
                    companion_sync_cmd->second = 0;
                    ++g_display_list_cursor;
                    companion_tile = WIDTH(companion);
                    companion_tile = ((companion_tile + 7) >> 3) & 511;
                    companion_tile <<= 9;
                    tile_offset = (tile_bytes / 8 & 511) | 0xF5880000;
                    companion_size_cmd = g_display_list_cursor;

                    companion_tile |= tile_offset;
                    companion_sync_cmd[1].first = companion_tile;
                    companion_sync_cmd[1].second = 0;
                    g_display_list_cursor = companion_size_cmd + 1;

                    /* The KMC barrier keeps the tile-size coordinate and opcode together. */
                    do {
                        companion_size_word = 0xF2000000u;
                        companion_size_word |= wide_row;
                        companion_size_cmd->first = companion_size_word;
                    } while (0);
                    companion_size_cmd->second =
                        COMBAT_DRAW_FIELD((WIDTH(companion) - 1) * 4, 12, 12) | end_coord;
                }
                row_coord = row * 4;
                load_cmd = g_display_list_cursor;
                g_display_list_cursor = load_cmd + 1;
                load_cmd->first = 0xFD100000 | COMBAT_DRAW_FIELD(WIDTH(image) - 1, 0, 12);
                /* The KMC barrier groups the primary texture commands through tile-size allocation. */
                do {
                    /* The KMC barrier stores the image address before loading the next command. */
                    do {
                        load_cmd->second = (u32)(decoded_pixels + 8);
                    } while (0);
                    row_coord = (u16)row_coord;
                    size_row = COMBAT_DRAW_FIELD(row_coord, 0, 12);
                    load_cmd = g_display_list_cursor;
                    g_display_list_cursor = load_cmd + 1;
                    load_cmd->first = 0xF5100000 | tile_line(WIDTH(image) * 2);
                    load_cmd->second = 0x07000000;
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(tile_row_word(0xF4000000, row_coord),
                                     width_bits(WIDTH(image), 4) |
                                         tile_end((primary_end = (row + rows - 1) * 4 & 0xFFF)));
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xF5100000 | tile_line(WIDTH(image) * 2), 0x01000000);
                    size_cmd = g_display_list_cursor;
                } while (0);
                g_display_list_cursor = size_cmd + 1;
                size_cmd->first = tile_row_word(0xF2000000, size_row);
                size_width = COMBAT_DRAW_FIELD((WIDTH(image) - 1) * 4, 12, 12);
                size_end = primary_end | 0x01000000;
                size_cmd->second = size_width | size_end;
            }
            COMBAT_DRAW_PAIR(0x06000602, 0x406);
            /*
             * The next strip reuses one row. A split image needs room for at least two
             * rows to advance.
             */
            drawn += rows - 1;
            if (!(orientation & 2)) {
                int preceding = row - 1;
                row = preceding + rows;
            } else {
                int next = row + 1;
                next -= rows;
                row = next < 0 ? 0 : next;
            }
            remaining -= rows - 1;
            if (remaining < 2) {
                break;
            }
            if (rows >= remaining) {
                rows = remaining;
            }
        } while (1);
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    }
    COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    return 0;
}

/* === Placement lists and pose setup === */

/*
 * Start a sequence at its first command with zero offsets and full opacity in all 16
 * channels. The interpreter increments the command before fetching.
 */
static inline void configure_pose(Descriptor15Panel *pose, s32 sequence)
{
    pose->sequence = sequence;
    pose->command = -1;
    pose->delay = 0;
    pose->x = 0;
    pose->y = 0;
    pose->z = 0;
    pose->depth = 0;
    pose->repeats = 0;
    func_0002CD70(pose->channels, 255, sizeof(pose->channels));
    bzero(pose->deltas, sizeof(pose->deltas));
}

/* The queue embeds 80 entries at offset 0x141C. Its sorted pointer array is separate. */
typedef struct {
    u8 pad_0000[0x141C];
    Descriptor15DrawEntry entries[80];
} SlideDrawPool;

/*
 * Clear and return the first slot with ID zero. Exhaustion waits indefinitely, so use
 * nonzero IDs and keep the object list within 80 rows.
 */
static inline Descriptor15DrawEntry *reserve_entry(Descriptor15DrawQueue *queue)
{
    u32 index;
    Descriptor15DrawEntry *entry;

    for (index = 0; index < 80; index++) {
        if (!((SlideDrawPool *)queue->field00)->entries[index].id) {
            break;
        }
    }
    while (index >= 80) {
    }
    entry = &((SlideDrawPool *)queue->field00)->entries[index];
    bzero(entry, sizeof(*entry));
    return entry;
}

/*
 * Load the optional second layer and stage the cast. Unit rows populate the layer
 * object array. Object rows supply temporary roster records and append callbacks to the
 * supplied draw queue.
 */
static void func_001E4C74(Descriptor15DrawQueue *queue)
{
    u32 key = 0;
    union {
        u32 *directory;
        u32 size;
    } archive;
    u32 *keys;
    u32 index;
    ResourceArchiveTemplate input, request;
    s32 object_sequence, record_sequence, flags, screen_x, screen_y;

    /* With selector bit 15 clear, the low byte indexes the second layer key table. */
    if (D_801BA604) {
        keys = resource_dma_read(0, 0x2938C8);
        key = keys[D_801BA70D];
        resource_free(keys);
        archive.size = resource_read_header_size(key);
    } else {
        archive.size = 0;
        /* For the other directory, only low byte 4 takes a second key from word 1. */
        if (D_801BA70D == 4) {
            archive.directory = resource_dma_read(0, 0x016B3D18);
            keys = resource_dma_read(0, archive.directory[4]);
            key = keys[1];
            resource_free(archive.directory);
            resource_free(keys);
            archive.size = resource_read_header_size(key);
        }
    }
    if (archive.size) {
        u8 *source = resource_alloc(archive.size);
        resource_dma_read(source, key);
        if (source[2] == '-' && source[3] == 'l' && source[4] == 'h') {
            input = D_801BA460;
            request = D_801BA460;
            input.input.buffer = source;
            input.input.size = archive.size;
            boot_resource_archive_load_many(&input.input, &request.request, 1);
            D_801BA608.layers[1].image = (Descriptor10ResourceHeader *)request.request.buffer;
            resource_free(source);
        } else {
            D_801BA608.layers[1].image = resource_alloc(func_0000ABE0(source));
            boot_lzss_decompress((u8 *)D_801BA608.layers[1].image, source);
            resource_free(source);
        }
        D_801BA608.layers[1].image = cutscene_slide_unpack_image(D_801BA608.layers[1].image);
    }
    if (D_801BA604) {
        D_801BA608.count = 0;
        index = 0;
        /*
         * Count to the -1 terminator with no outputs, then reread each row for
         * placement.
         */
        while (cutscene_slide_read_unit_row(D_801BA70D, index++, 0, 0, 0, 0, 0) != -1) {
            D_801BA608.count++;
        }
        D_801BA608.objects = resource_alloc(D_801BA608.count * sizeof(*D_801BA608.objects));
        bzero(D_801BA608.objects, D_801BA608.count * sizeof(*D_801BA608.objects));
        for (index = 0; index < D_801BA608.count; index++) {
            D_801BA608.objects[index].id = cutscene_slide_read_unit_row(
                D_801BA70D, index, &D_801BA608.objects[index].selector, &object_sequence,
                &D_801BA608.objects[index].x, &D_801BA608.objects[index].y, &D_801BA608.objects[index].z);
            func_001E361C(D_801BA608.objects[index].id, D_801BA608.objects[index].selector);
            /*
             * The panel begins at the ID, after the object's coordinates and selector.
             */
            configure_pose((Descriptor15Panel *)&D_801BA608.objects[index].id, object_sequence);
        }
    } else if (D_801BA70D == 4) {
        /*
         * Directory index 4 supplies a fixed object at (-78, -8, -6). Archive index
         * 0x3A becomes ID 0x803A and starts sequence 1.
         */
        D_801BA608.count = 1;
        D_801BA608.objects = resource_alloc(sizeof(*D_801BA608.objects));
        bzero(D_801BA608.objects, D_801BA608.count * sizeof(*D_801BA608.objects));
        D_801BA608.objects->id = 0x803A;
        D_801BA608.objects->selector = 0;
        D_801BA608.objects->x = -78;
        D_801BA608.objects->y = -8;
        D_801BA608.objects->z = -6;
        func_001E3848(0x0109F95E, 0x3A);
        configure_pose((Descriptor15Panel *)&D_801BA608.objects->id, 1);
    }
    if (D_801BA604) {
        D_801BA608.record_count = 0;
        index = 0;
        while ((s16)cutscene_slide_read_object_row(D_801BA70D, index++, 0, 0, 0, 0, 0, 0, 0, 0) != -1) {
            D_801BA608.record_count++;
        }
        /*
         * The slide creates its own zeroed records. It supplies class and pose data
         * here without copying a live unit's HP or equipment.
         */
        D_801BA670 = resource_alloc(D_801BA608.record_count * sizeof(BattleRosterRecord));
        bzero(D_801BA670, D_801BA608.record_count * sizeof(BattleRosterRecord));
        for (index = 0; index < D_801BA608.record_count; index++) {
            BattleRosterRecord *record = &D_801BA670[index];
            Descriptor15DrawEntry *entry;
            s32 x, y, z, id;
            /*
             * The primary word is fixed at 0x100. The row supplies the secondary word
             * and the pose sequence independently.
             */
            record->primary_class_id.word = 256;
            record->body_resource_key = (s16)cutscene_slide_read_object_row(
                D_801BA70D, index, &record->secondary_class_id.word, &record_sequence,
                (s32 *)&record->world_x, (s32 *)record->world_y_bytes, (s32 *)&record->world_z,
                &flags, &screen_x, &screen_y);
            id = record->body_resource_key;
            x = (s32)record->world_x;
            y = *(s32 *)record->world_y_bytes;
            z = (s32)record->world_z;
            entry = reserve_entry(queue);
            /*
             * Save original coordinates in halfwords. Sorting uses separate coordinates
             * scaled by 30 even when screen placement replaces the current position.
             */
            entry->position[0] = entry->initial_position[0] = x;
            entry->position[2] = entry->initial_position[2] = z;
            entry->position[1] = entry->initial_position[1] = y;
            entry->x = x * 30;
            entry->z = z * 30;
            entry->id = id;
            entry->y = y * 30;
            /* The first child links back to the entry for the later pose update. */
            record->primary_children[0] = entry;
            entry->record = record;
            entry->alpha = 255;
            record->unknown98[0x13] = 255;
            entry->draw = cutscene_slide_draw_entry;
            entry->resource_key = record->body_resource_key;
            {
                s32 entry_flags = flags;
                entry->owner = entry;
                /*
                 * Bit 0 selects type 3 with screen X and Y and zero Z. Bit 1 is tested
                 * separately for color in cutscene_slide_draw_entry.
                 */
                if (entry_flags & 1) {
                    entry->type = 3;
                    entry->position[2] = 0;
                    entry->position[0] = screen_x;
                    entry->position[1] = screen_y;
                } else {
                    entry->type = 2;
                }
            }
            entry->flags = flags;
            queue->entries[queue->count++] = entry;
            func_001E361C(record->body_resource_key, record->secondary_class_id.word);
            configure_pose((Descriptor15Panel *)&entry->resource_key, record_sequence);
        }
    }
}

/* Release B5 successors first. The bank header and first part share storage. */
static inline void free_image(u8 *image)
{
    if (image) {
        if (image[0] == 'B' && image[1] == '5') {
            Descriptor10ResourceHeader *bank = (Descriptor10ResourceHeader *)image;
            ImagePart *next = ((ImagePart *)(bank + 1))->next;
            u32 index;
            for (index = 1; index < bank->flags; index++) {
                ImagePart *part = next;
                next = part->next;
                resource_free(part);
            }
        }
        resource_free(image);
    }
}

/* Release layer and object storage and clear the image resource block. */
static void func_001E53CC(void)
{
    free_image((u8 *)D_801BA608.layers[0].image);
    free_image((u8 *)D_801BA608.layers[1].image);
    resource_free(D_801BA608.field74);
    resource_free(D_801BA608.field78);
    resource_free(D_801BA608.field7C);
    resource_free(D_801BA608.field68);
    resource_free(D_801BA608.objects);
    bzero(&D_801BA608, sizeof(D_801BA608));
}

/* === Image objects and background strips === */

/* Set a centered 320 by 240 projection and apply the layer transform. */
void cutscene_slide_set_layer_transform(Descriptor15ImageLayer *transform)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
    guTranslate(D_801969B0 + 1, transform->translation[0], transform->translation[1], transform->translation[2]);
    guScale(D_801969B0 + 2, transform->scale[0], transform->scale[1], transform->scale[2]);
    func_00023018(D_801969B0 + 3, transform->rotation[0], transform->rotation[1], transform->rotation[2]);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
}

/* Draw the object's selected pose under the current layer transform. */
void cutscene_slide_draw_image_object(Descriptor15ImageObject *object)
{
    KeyOut1CE key;
    int part;
    Descriptor15Panel *pose;
    int sequence;
    int red, green, blue, alpha;
    CombatDrawCommand *state = 0;
    int stride, top, flags, capacity, accumulated;
    u8 *image;
    Descriptor10ResourceHeader *header, *companion;
    int left, right, left_u, right_u;
    int strip, row, remaining;
    int next_accumulated, next_normal_row, next_row, next_remaining;

    pose = (Descriptor15Panel *)&object->id;
    sequence = pose->image;
    red = 255;
    green = 255;
    blue = 255;
    alpha = 255;
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        cmd->first = 0xE7000000;
        cmd->second = 0;
        g_display_list_cursor = cmd + 1;
    }
    /* As in the roster path, pose offsets apply in Z, Y, X order. */
    guTranslate(D_801969B0, object->x + pose->z, object->y + pose->y, object->z + pose->x);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++);
    for (part = 0; ; part++) {
        if (!func_001D1554(pose->id, sequence, part, &key)) {
            break;
        }
        companion = 0;
        image = func_001E3A38(pose->id, &key.a, object->selector, 0);
        if (!image) {
            /* Retail waits here when a pose part has no image. */
            for (;;) {
            }
        }
        /*
         * For selectors 47 and 48, type 4 turns this and all later parts of the object
         * black.
         */
        if (image[2] == 4 && (D_801BA70D == 47 || D_801BA70D == 48)) {
            red = green = blue = 0;
        }
        header = (Descriptor10ResourceHeader *)image;
        stride = campaign_image_row_bytes(header->flags, header->width);
        if (*(u16 *)&header->field_02 == 2) {
            companion = (Descriptor10ResourceHeader *)((image + 8) + stride * header->height);
            capacity = 4096 / (int)(stride + campaign_image_row_bytes(companion->flags, companion->width));
            if (state != D_801B9608) {
                state = D_801B9608;
                COMBAT_DRAW_PAIR(0xDE000000, (u32)state);
            }
        } else {
            capacity = 4096 / stride;
            if (state != D_801B9618) {
                state = D_801B9618;
                COMBAT_DRAW_PAIR(0xDE000000, (u32)state);
            }
        }
        /*
         * Here alpha accumulates across parts. A zero channel makes the rest
         * transparent.
         */
        alpha = alpha * pose->channels[part] / 255;
        COMBAT_DRAW_PAIR(0xFA000000, (u32)red << 24 | green << 16 | blue << 8 | (alpha & 255));
        remaining = header->height;
        left = key.b;
        top = -key.c;
        right = key.d + left;
        flags = key.f;
        /* Bits 0 and 1 reverse horizontal and vertical sampling respectively. */
        if (flags & 1) {
            left_u = key.d - 1;
            right_u = 0;
        } else {
            left_u = 0;
            right_u = key.d - 1;
        }
        accumulated = 0;
        guScale(D_801969B0, key.sx, key.sy, 1.0f);
        COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++);
        strip = capacity;
        if (remaining < strip) {
            strip = remaining;
        }
        if (!(flags & 2)) {
            row = 0;
        } else {
            row = remaining - strip;
        }
        do {
            if (!(flags & 2)) {
                int y = top - accumulated;
                int bottom_y, next_y;
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178, (short)left, (short)y, (short)left_u, (short)row);
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 1, (short)(right - 1), (short)y, (short)right_u, (short)row);
                next_y = y + 1;
                bottom_y = (short)(next_y - strip);

                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 2, (short)left, bottom_y, (short)left_u, (short)(row + strip - 1));
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 3, (short)(right - 1), bottom_y, (short)right_u, (short)(row + strip - 1));
            } else {
                int y = top - accumulated;
                int bottom_y, next_y;

                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178, (short)left, (short)y, (short)left_u, (short)(row + strip - 1));
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 1, (short)(right - 1), (short)y, (short)right_u, (short)(row + strip - 1));
                next_y = y + 1;
                bottom_y = (short)(next_y - strip);

                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 2, (short)left, bottom_y, (short)left_u, (short)row);
                cutscene_write_textured_vertex((CombatDrawVertex *)D_80197178 + 3, (short)(right - 1), bottom_y, (short)right_u, (short)row);
            }

            COMBAT_DRAW_PAIR(0x01004008, (u32)D_80197178);
            D_80197178 += 4;

            if (!companion) {
                cutscene_slide_load_texture_tile(image + 8, header->field_02, header->flags,
                              campaign_image_aligned_width(header->flags, header->width), strip, 0, row,
                              header->width - 1, row + strip - 1, 0, 0, 0, 0, 0, 0, 0);
            } else {
                COMBAT_DRAW_PAIR(0xFD100000 |
                    COMBAT_DRAW_FIELD(campaign_image_aligned_width(header->flags, header->width) - 1, 0, 12),
                    (u32)(image + 8));
                COMBAT_DRAW_PAIR(0xF5100000 | COMBAT_DRAW_FIELD((header->width * 2 + 7) >> 3, 9, 9), 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF4000000 | COMBAT_DRAW_FIELD((u32)row << 2, 0, 12),
                    0x07000000 | COMBAT_DRAW_FIELD((u32)(header->width - 1) << 2, 12, 12) |
                    COMBAT_DRAW_FIELD((u32)(row + strip - 1) << 2, 0, 12));
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5100000 | COMBAT_DRAW_FIELD((header->width * 2 + 7) >> 3, 9, 9), 0);
                COMBAT_DRAW_PAIR(0xF2000000 | COMBAT_DRAW_FIELD((u32)row << 2, 0, 12),
                    COMBAT_DRAW_FIELD((u32)(header->width - 1) << 2, 12, 12) |
                    COMBAT_DRAW_FIELD((u32)(row + strip - 1) << 2, 0, 12));

                campaign_load_texture_tile(companion + 1, (capacity * stride) / 8, 1, companion->field_02,
                              companion->flags, campaign_image_aligned_width(companion->flags, companion->width),
                              companion->height, 0, row, companion->width - 1, row + strip - 1,
                              0, 0, 0, 0, 0, 0, 0);
            }
            COMBAT_DRAW_PAIR(0x06000602, 0x00000406);
            /* Consecutive strips share one texture row. */
            next_accumulated = accumulated - 1;
            accumulated = next_accumulated + strip;
            if (!(flags & 2)) {
                next_normal_row = row - 1;
                row = next_normal_row + strip;
            } else {
                next_row = row + 1;
                next_row -= strip;
                row = next_row < 0 ? 0 : next_row;
            }
            next_remaining = remaining + 1;
            remaining = next_remaining - strip;
            if (remaining < 2) {
                break;
            }
            if (strip >= remaining) {
                strip = remaining;
            }
        } while (1);
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    }
    COMBAT_DRAW_PAIR(0xD8380002, 0x40);
}

/* Draw a single image at x, y in strips of at most 0x1000 bytes. */
void cutscene_slide_draw_image_strips(SizeCE *source, s16 x, s16 y, s16 format)
{
    SizeCE *image = source;
    u8 *pixels;
    int row, strip_height;
    int rows;
    s32 top;
    s32 left;
    s32 right;
    int width;
    Loader244Vertex *start;
    int remaining;

    rows = 0x1000 / (int)campaign_image_row_bytes(format, image->w);
    remaining = image->h;
    start = D_80197178;
    pixels = (u8 *)(image + 1);
    width = image->w;
    left = x;
    right = width + left;
    top = -y;
    row = 0;
    while (remaining > 0) {
        write_strip_vertex((Vtx1F8 *)D_80197178++, left, top - row, 0, row);
        write_strip_vertex((Vtx1F8 *)D_80197178++, right, top - row, width, row);
        if (rows >= remaining) {
            row += remaining;
            write_strip_vertex((Vtx1F8 *)D_80197178++, left, top - row, 0, row);
            write_strip_vertex((Vtx1F8 *)D_80197178++, right, top - row, width, row);
            break;
        }
        remaining -= rows;
        row += rows;
    }
    remaining = image->h;
    row = 0;
    while (start + 2 < D_80197178) {
        strip_height = rows;
        if (remaining < rows) strip_height = remaining;
        if (format == 3) {
            COMBAT_DRAW_PAIR(0xFD180000 | ((campaign_image_aligned_width(3, width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5180000 | LINE(campaign_image_aligned_width(3, width) * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(campaign_image_aligned_width(3, width)) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5180000 | LINE(campaign_image_aligned_width(3, width) * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(campaign_image_aligned_width(3, width)) | YBOUND(row + strip_height - 1));
        } else {
            COMBAT_DRAW_PAIR(0xFD100000 | ((campaign_image_aligned_width(2, width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(campaign_image_aligned_width(2, width) * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(campaign_image_aligned_width(2, width)) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(campaign_image_aligned_width(2, width) * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(campaign_image_aligned_width(2, width)) | YBOUND(row + strip_height - 1));
        }
        COMBAT_DRAW_PAIR(0x01004008, (u32)start);
        COMBAT_DRAW_PAIR(0x06000406, 0x602);
        start += 2;
        row += strip_height;
        remaining -= strip_height;
    }
}

/* Walk the linked 16 bit parts and draw strips sharing a boundary row. */
void cutscene_slide_draw_16bit_parts(u8 *image)
{
    ImagePart *part = (ImagePart *)(image + sizeof(ImageHeader));
    int part_index;
    for (part_index = 0; part_index < image[3]; part = part->next, part_index++) {
        ImagePart *current = part;
        u8 *pixels;
        int rows;
        Loader244Vertex *start;
        int remaining, width, left, right, row, strip_height;
        rows = 0x1000 / (int)campaign_image_row_bytes(2, current->width);
        remaining = current->height;
        start = D_80197178;
        pixels = (u8 *)(current + 1);
        width = current->width;
        left = (u16)current->x;
        right = left + width;
        /* The load includes the final row, so advance by one less than the capacity. */
        rows--;
        row = 0;
        while (remaining > 0) {
            write_strip_vertex((Vtx1F8 *)D_80197178++, left, -((u16)current->y + row), 0, row);
            write_strip_vertex((Vtx1F8 *)D_80197178++, right, -((u16)current->y + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex((Vtx1F8 *)D_80197178++, left, -((u16)current->y + row), 0, row);
                write_strip_vertex((Vtx1F8 *)D_80197178++, right, -((u16)current->y + row), width, row);
                break;
            }
            {
                s32 next_row = row + rows;
                write_strip_vertex((Vtx1F8 *)D_80197178++, left, -((u16)current->y + row + rows + 1), 0, next_row + 1);
                write_strip_vertex((Vtx1F8 *)D_80197178++, right, -((u16)current->y + row + rows + 1), width, next_row + 1);
            }
            remaining -= rows;
            row += rows;
        }
        remaining = current->height;
        row = 0;
        while (start < D_80197178) {
            strip_height = rows;
            if (remaining < rows) strip_height = remaining - 1;
            COMBAT_DRAW_PAIR(0xFD100000 | ((campaign_image_aligned_width(2, current->width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(campaign_image_aligned_width(2, current->width) * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(campaign_image_aligned_width(2, current->width)) | YBOUND(row + strip_height));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(campaign_image_aligned_width(2, current->width) * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(campaign_image_aligned_width(2, current->width)) | YBOUND(row + strip_height));
            COMBAT_DRAW_PAIR(0x01004008, (u32)start);
            COMBAT_DRAW_PAIR(0x06000406, 0x602);
            start += 4;
            remaining -= strip_height;
            row += strip_height;
        }
    }
}

/* Draw 32 bit parts at their stored coordinates plus the supplied offsets. */
void cutscene_slide_draw_32bit_parts(u8 *image, u8 mode, int offset_x, int offset_y)
{
    ImagePart *part = (ImagePart *)(image + sizeof(ImageHeader));
    int part_index;
    for (part_index = 0; part_index < image[3]; part = part->next, part_index++) {
        ImagePart *current = part;
        u8 *pixels;
        int rows;
        Loader244Vertex *start;
        int remaining, width, left, right, top, row, strip_height;
        rows = 0x1000 / (int)campaign_image_row_bytes(3, current->width);
        remaining = current->height;
        start = D_80197178;
        pixels = (u8 *)(current + 1);
        width = current->width;
        left = (u16)current->x + offset_x;
        right = left + width;
        top = (u16)current->y + offset_y;
        row = 0;
        while (remaining > 0) {
            write_strip_vertex((Vtx1F8 *)D_80197178++, left, -(top + row), 0, row);
            write_strip_vertex((Vtx1F8 *)D_80197178++, right, -(top + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex((Vtx1F8 *)D_80197178++, left, -(top + row), 0, row);
                write_strip_vertex((Vtx1F8 *)D_80197178++, right, -(top + row), width, row);
                break;
            }
            remaining -= rows;
            row += rows;
        }
        remaining = current->height;
        row = 0;
        while (start + 2 < D_80197178) {
            strip_height = rows;
            if (remaining < rows) strip_height = remaining - 1;
            COMBAT_DRAW_PAIR(0xFD180000 | ((campaign_image_aligned_width(3, current->width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5180000 | LINE(campaign_image_aligned_width(3, current->width) * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(campaign_image_aligned_width(3, current->width)) | YBOUND(row + strip_height));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5180000 | LINE(campaign_image_aligned_width(3, current->width) * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(campaign_image_aligned_width(3, current->width)) | YBOUND(row + strip_height));
            COMBAT_DRAW_PAIR(0x01004008, (u32)start);
            COMBAT_DRAW_PAIR(0x06000406, 0x602);
            start += 2;
            remaining -= strip_height;
            row += strip_height;
        }
    }
}

/* Draw offset parts, loading the second plane only when mode is nonzero. */
void cutscene_slide_draw_offset_parts(u8 *image, u8 mode, int offset_x, int offset_y)
{
    ImagePart *part = (ImagePart *)(image + sizeof(ImageHeader));
    int part_index;
    for (part_index = 0; part_index < image[3]; part = part->next, part_index++) {
        ImagePart *current = part;
        u8 *pixels;
        int stride, alpha_stride, rows, top;
        Loader244Vertex *start;
        int remaining;
        int width, left, right, row;
        stride = campaign_image_row_bytes(2, current->width);
        alpha_stride = campaign_image_row_bytes(1, current->width);
        remaining = current->height;
        start = D_80197178;
        pixels = (u8 *)(current + 1);
        /* Both planes count toward strip capacity even in mode zero. */
        rows = 0x1000 / (stride + alpha_stride);
        width = current->width;
        left = (u16)current->x + offset_x;
        right = left + width;
        top = (u16)current->y + offset_y;
        row = 0;
        while (remaining > 0) {
            write_strip_vertex((Vtx1F8 *)D_80197178++, left, -(top + row), 0, row);
            write_strip_vertex((Vtx1F8 *)D_80197178++, right, -(top + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex((Vtx1F8 *)D_80197178++, left, -(top + row), 0, row);
                write_strip_vertex((Vtx1F8 *)D_80197178++, right, -(top + row), width, row);
                break;
            }
            write_strip_vertex((Vtx1F8 *)D_80197178++, left, -(top + row + rows), 0, row + rows);
            write_strip_vertex((Vtx1F8 *)D_80197178++, right, -(top + row + rows), width, row + rows);
            row += rows - 1;
            remaining -= rows - 1;
        }
        remaining = current->height;
        row = 0;
        while (start < D_80197178) {
            int strip_height = rows;
            if (remaining < rows) strip_height = remaining - 1;
            if (mode == 0) {
                COMBAT_DRAW_PAIR(0xFD100000 | ((campaign_image_aligned_width(2, current->width) - 1) & 0xFFF), (u32)pixels);
                COMBAT_DRAW_PAIR(0xF5100000 | LINE(campaign_image_aligned_width(2, current->width) * 2), 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(campaign_image_aligned_width(2, current->width)) | YBOUND(row + strip_height));
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5100000 | LINE(campaign_image_aligned_width(2, current->width) * 2), 0);
                COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(campaign_image_aligned_width(2, current->width)) | YBOUND(row + strip_height));
            } else {
                COMBAT_DRAW_PAIR(0xFD880000 | ((campaign_image_aligned_width(1, current->width) - 1) & 0xFFF), (u32)(pixels + stride * current->height));
                COMBAT_DRAW_PAIR(0xF5880000 | LINE(campaign_image_aligned_width(1, current->width)), 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(campaign_image_aligned_width(1, current->width)) | YBOUND(row + strip_height - 1));
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5880000 | LINE(campaign_image_aligned_width(1, current->width)), 0);
                COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(campaign_image_aligned_width(1, current->width)) | YBOUND(row + strip_height - 1));
                COMBAT_DRAW_PAIR(0xFD100000 | ((campaign_image_aligned_width(2, current->width) - 1) & 0xFFF), (u32)pixels);
                COMBAT_DRAW_PAIR((LINE(campaign_image_aligned_width(2, current->width) * 2) | 0xF5100000) | ((rows * alpha_stride / 8) & 0x1FF), 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(campaign_image_aligned_width(2, current->width)) | YBOUND(row + strip_height - 1));
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR((LINE(campaign_image_aligned_width(2, current->width) * 2) | 0xF5100000) | ((rows * alpha_stride / 8) & 0x1FF), 0x01000000);
                COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), 0x01000000 | XBOUND(campaign_image_aligned_width(2, current->width)) | YBOUND(row + strip_height - 1));
            }
            COMBAT_DRAW_PAIR(0x01004008, (u32)start);
            COMBAT_DRAW_PAIR(0x06000406, 0x602);
            start += 4;
            row += strip_height - 1;
            remaining -= strip_height - 1;
        }
    }
}

/* Draw both planes of each linked part for the second layer. */
void cutscene_slide_draw_two_plane_parts(u8 *image)
{
    ImagePart *part = (ImagePart *)(image + sizeof(ImageHeader));
    int part_index;
    for (part_index = 0; part_index < image[3]; part = part->next, part_index++) {
        ImagePart *current = part;
        u8 *pixels;
        int stride, rows, alpha_stride;
        Loader244Vertex *start;
        int remaining, row, strip_height;
        int left, width, right;
        stride = campaign_image_row_bytes(2, current->width);
        alpha_stride = campaign_image_row_bytes(1, current->width);
        remaining = current->height;
        start = D_80197178;
        pixels = (u8 *)(current + 1);
        rows = 0x1000 / (stride + alpha_stride);
        width = current->width;
        left = current->x;
        right = (s16)(current->x + current->width);
        row = 0;
        while (remaining > 0) {
            write_strip_vertex((Vtx1F8 *)D_80197178++, left, -((u16)current->y + row), 0, row);
            write_strip_vertex((Vtx1F8 *)D_80197178++, right, -((u16)current->y + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex((Vtx1F8 *)D_80197178++, left, -((u16)current->y + row), 0, row);
                write_strip_vertex((Vtx1F8 *)D_80197178++, right, -((u16)current->y + row), width, row);
                break;
            }
            remaining -= rows;
            row += rows;
        }
        remaining = current->height;
        row = 0;
        while (start + 2 < D_80197178) {
            strip_height = rows;
            if (remaining < rows) strip_height = remaining;
            COMBAT_DRAW_PAIR(0xFD100000 | ((campaign_image_aligned_width(2, current->width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(current->width * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(current->width * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(current->width) | YBOUND(row + strip_height - 1));
            /* Plane two starts after all size 2 rows and uses the size 1 stride. */
            COMBAT_DRAW_PAIR(0xFD880000 | ((campaign_image_aligned_width(1, current->width) - 1) & 0xFFF), (u32)(pixels + stride * current->height));
            COMBAT_DRAW_PAIR(0xF5880000 | LINE(current->width) | ((rows * stride / 8) & 0x1FF), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5880000 | LINE(current->width) | ((rows * stride / 8) & 0x1FF), 0x01000000);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), 0x01000000 | XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0x01004008, (u32)start);
            COMBAT_DRAW_PAIR(0x06000406, 0x602);
            start += 2;
            row += strip_height;
            remaining -= strip_height;
        }
    }
}

/* === Offscreen target and layer order === */

/* Allocate the target and command, vertex and matrix storage for one slide. */
static void func_001E7E74(void)
{
    D_801BA704 = resource_alloc(0x25840);
    /* The byte pointer advances by half the distance to the next 64 byte boundary. */
    D_801BA6FC = D_801BA704 + ((0x40 - ((u32)D_801BA704 & 63)) >> 1);
    g_display_list_cursor = D_801BA700 = resource_alloc(0x8000);
    D_80197178 = D_801BA6E8 = resource_alloc(0x4000);
    D_801969B0 = D_801BA708 = resource_alloc(0x4000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDB060000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801869C8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0x300000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0);
    COMBAT_DRAW_PAIR(0xFF10013F, os_virtual_to_physical(D_801BA6FC));
    COMBAT_DRAW_PAIR(0xF7000000, 0x10001);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF64FC3BC, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Select the single image or multipart drawing path from the base layer header. */
static inline void draw_layer(Descriptor10ResourceHeader *image)
{
    if (image->magic0 == '6' && image->magic1 == '4') {
        cutscene_slide_draw_image_strips((SizeCE *)image, -160, -120, 2);
    } else if (image->field_02 == 1) {
        cutscene_slide_draw_16bit_parts((u8 *)image);
    } else if (image->field_02 == 3) {
        cutscene_slide_draw_32bit_parts((u8 *)image, 0, 0, 0);
    } else {
        cutscene_slide_draw_offset_parts((u8 *)image, 0, 0, 0);
    }
}

/* Draw layer zero with a white primitive color if its image is present. */
static inline void draw_first_layer(void)
{
    if (D_801BA608.layers[0].image) {
        Descriptor10ResourceHeader *image;
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9698);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
        image = D_801BA608.layers[0].image;
        draw_layer(image);
    }
}

/*
 * Draw layer zero and the image objects at least as close to it as to layer one. With
 * depths -5 and -905 the tie at Z = -455 belongs here.
 */
static void func_001E809C(void)
{
    u32 index;

    draw_first_layer();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9628);
    for (index = 0; index < D_801BA608.count; index++) {
        float z = D_801BA608.objects[index].z;
        float first_distance = D_801BA608.layers[0].translation[2] - z;
        float second_distance;
        if (!(first_distance > 0.0f)) first_distance = -first_distance;
        second_distance = D_801BA608.layers[1].translation[2] - z;
        if (!(second_distance > 0.0f)) second_distance = -second_distance;
        if (!(second_distance < first_distance)) {
            cutscene_slide_draw_image_object(&D_801BA608.objects[index]);
        }
    }
}

/*
 * Split the remaining objects around layer one. Draw those above its Z first, then the
 * layer image, then those at or below its Z.
 */
static void func_001E8264(void)
{
    u32 index;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9628);
    for (index = 0; index < D_801BA608.count; index++) {
        float z = D_801BA608.objects[index].z;
        float first_distance = D_801BA608.layers[0].translation[2] - z;
        float second_distance;
        if (!(first_distance > 0.0f)) first_distance = -first_distance;
        second_distance = D_801BA608.layers[1].translation[2] - z;
        if (!(second_distance > 0.0f)) second_distance = -second_distance;
        if (!(first_distance <= second_distance) && !(z <= D_801BA608.layers[1].translation[2])) {
            cutscene_slide_draw_image_object(&D_801BA608.objects[index]);
        }
    }
    if (D_801BA608.layers[1].image) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9710);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
        cutscene_slide_draw_two_plane_parts((u8 *)D_801BA608.layers[1].image);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9628);
    for (index = 0; index < D_801BA608.count; index++) {
        float z = D_801BA608.objects[index].z;
        float first_distance = D_801BA608.layers[0].translation[2] - z;
        float second_distance;
        if (!(first_distance > 0.0f)) first_distance = -first_distance;
        second_distance = D_801BA608.layers[1].translation[2] - z;
        if (!(second_distance > 0.0f)) second_distance = -second_distance;
        if (!(first_distance <= second_distance) && !(D_801BA608.layers[1].translation[2] < z)) {
            cutscene_slide_draw_image_object(&D_801BA608.objects[index]);
        }
    }
}

/* === Roster draw order === */

/* Finish sorting fixed size records by shifting larger neighbors up one place. */
static inline void insertion_sort(u8 *base, int size, int count, Descriptor15Compare compare)
{
    void *item = resource_alloc(size);
    int i, j;
    for (i = 1; i < count; i++) {
        u8 *source = base;
        source += i * size;
        memcpy_00023884(item, source, size);
        for (j = i - 1; j >= 0 && compare(item, base + j * size) < 0; j--) {
            memcpy_00023884(base + (j + 1) * size, base + j * size, size);
        }
        memcpy_00023884(base + (j + 1) * size, item, size);
    }
    resource_free(item);
}

/*
 * Partition count records of size bytes in place using compare. Keep pending ranges on
 * a 12 slot stack, then insertion sort the full array.
 */
void cutscene_slide_sort_records(void *base, int size, int count, Descriptor15Compare compare)
{
    int lower[12], upper[12];
    int lo, hi, pending;
    lo = 0;
    hi = count - 1;
    pending = 0;

    for (;;) {
        int left, right;
        u8 *pivot;
        if (hi - lo < 11) {
            if (pending == 0) break;
            pending--;
            lo = lower[pending];
            hi = upper[pending];
        }
        /* The pivot points into the array and can change value during a swap. */
        pivot = (u8 *)base + ((lo + hi) / 2) * size;
        left = lo;
        right = hi;
        for (;;) {
            while (compare((u8 *)base + left * size, pivot) < 0) left++;
            while (compare(pivot, (u8 *)base + right * size) < 0) right--;
            if (left >= right) break;
            {
                u8 *left_byte = (u8 *)base + left * size;
                u8 *right_byte = (u8 *)base + right * size;
                int bytes = size;
                while (bytes--) {
                    u8 saved = *left_byte;
                    *left_byte++ = *right_byte;
                    *right_byte++ = saved;
                }
            }
            left++;
            right--;
        }
        if (left - lo > hi - right) {
            if (left - lo >= 11) {
                lower[pending] = lo;
                upper[pending] = left - 1;
                pending++;
            }
            lo = right + 1;
        } else {
            if (hi - right >= 11) {
                lower[pending] = right + 1;
                upper[pending] = hi;
                pending++;
            }
            hi = left - 1;
        }
    }
    insertion_sort(base, size, count, compare);
}

/*
 * Compute depth from the scaled coordinates with eye and target Y set to zero, then
 * sort the populated pointer range.
 */
static void func_001E87F4(Descriptor15DrawQueue *queue)
{
    float view[4][4];
    u32 index;

    func_00020d40(view, D_801B954C, 0.0f, D_801B9554, D_801B9558, 0.0f, D_801B9560, 0.0f, 1.0f, 0.0f);
    for (index = 0; index < queue->count; index++) {
        Descriptor15DrawEntry *entry = queue->entries[index];
        entry->depth = view[0][2] * entry->x + view[1][2] * entry->y +
                       view[2][2] * entry->z + view[3][2];
    }
    if (queue->count) {
        cutscene_slide_sort_records(queue->entries, sizeof(queue->entries[0]), queue->count, func_001E9D84);
    }
}

/* Set perspective for the roster pass with aspect 4/3 and depth range 1 to 4000. */
static void func_001E88F4(void)
{
    u16 normalization;

    func_000228d0(D_801969B0, &normalization, D_801B9568, 4.0f / 3.0f, 1.0f, 4000.0f, 1.0f);
    func_000210c0(D_801969B0 + 1, D_801B954C, D_801B9550, D_801B9554,
                  D_801B9558, D_801B955C, D_801B9560, 0.0f, 1.0f, 0.0f);
    guScale(D_801969B0 + 2, D_801B9564, D_801B9564, D_801B9564);
    COMBAT_DRAW_PAIR(0xDB0E0000, normalization);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}

/*
 * Scan all 256 pointer slots for draw callbacks. Type 3 temporarily switches to the
 * centered projection and restores perspective after the draw.
 */
static void func_001E8A7C(Descriptor15DrawQueue *queue)
{
    u32 index;
    for (index = 0; index < 256; index++) {
        Descriptor15DrawEntry *entry = queue->entries[index];
        if (entry && entry->draw) {
            if (entry->type == 3) {
                u16 normalization;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
                guTranslate(D_801969B0 + 1, D_801BA60C, D_801BA610, D_801BA614);
                guScale(D_801969B0 + 2, D_801BA624, D_801BA628, D_801BA62C);
                func_00023018(D_801969B0 + 3, D_801BA618, D_801BA61C, D_801BA620);
                COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
                entry->draw(entry);
                COMBAT_DRAW_PAIR(0xD8380002, 0x40);
                func_000228d0(D_801969B0, &normalization, D_801B9568, 4.0f / 3.0f, 1.0f, 4000.0f, 1.0f);
                func_000210c0(D_801969B0 + 1, D_801B954C, D_801B9550, D_801B9554,
                              D_801B9558, D_801B955C, D_801B9560, 0.0f, 1.0f, 0.0f);
                COMBAT_DRAW_PAIR(0xDB0E0000, normalization);
                COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xDA380005, (u32)D_801969B0++);
            } else {
                entry->draw(entry);
            }
        }
    }
}

/* === Sprite sequence commands === */

/*
 * Restart sequence zero with empty call and repeat stacks and reset offsets and
 * channels.
 */
static inline void reset_sequence(Descriptor15Panel *panel)
{
    panel->sequence = 0;
    panel->command = -1;
    panel->delay = 0;
    panel->x = 0;
    panel->y = 0;
    panel->z = 0;
    panel->depth = 0;
    panel->repeats = 0;
    func_0002CD70(panel->channels, 255, sizeof(panel->channels));
    bzero(panel->deltas, sizeof(panel->deltas));
}

/*
 * Advance a panel through commands until a positive delay is in effect. Apply all
 * signed channel deltas once and subtract two delay units. Only panel is used here.
 *
 * Each path must reach a positive delay. Calls and repeats use separate four entry
 * stacks, and channel indices run from 0 to 15 with 255 selecting all channels.
 */
static void func_001E8DD8(Descriptor15Panel *panel, s32 scale, s32 unused2, s32 unused3, s32 unused4)
{
    u8 first, second, third;
    u32 channel;

    while (panel->delay <= 0) {
        /* Increment before fetching. Command -1 therefore starts at command zero. */
        panel->command++;
        switch (campaign_read_sprite_sequence_command(panel->id, panel->sequence, panel->command, &first, &second, &third)) {
        case 1:
            /* The short form uses one byte each for the image and delay. */
            panel->image = first;
            panel->delay = second;
            break;
        case 21:
            /*
             * The long form takes the low image byte first and the delay from byte
             * three.
             */
            panel->image = first + (second << 8);
            panel->delay = third;
            break;
        case 3:
            panel->delay = first;
            break;
        case 0:
            /*
             * Return to the command after a saved call. Without a caller, restart
             * sequence zero.
             */
            if (panel->depth != 0) {
                panel->depth--;
                panel->sequence = panel->saved_sequence[panel->depth];
                panel->command = panel->saved_command[panel->depth];
            } else {
                reset_sequence(panel);
            }
            break;
        case 2:
            /*
             * Command 2 subtracts both signed operands. Command 12 adds its Y and Z
             * operands.
             */
            panel->x -= (s8)first;
            panel->y -= (s8)second;
            break;
        case 12:
            panel->x -= (s8)first;
            panel->y += (s8)second;
            panel->z += (s8)third;
            break;
        case 13:
            /*
             * Write channel levels directly. Command 16 instead sets their signed
             * changes.
             */
            if (first == 255) {
                func_0002CD70(panel->channels, second, sizeof(panel->channels));
            } else {
                panel->channels[first] = second;
            }
            break;
        case 16:
            if (first == 255) {
                func_0002CD70(panel->deltas, second, sizeof(panel->deltas));
            } else {
                panel->deltas[first] = second;
            }
            break;
        case 15:
            /* Save the current location and fall through to the sequence change. */
            panel->saved_sequence[panel->depth] = panel->sequence;
            panel->saved_command[panel->depth] = panel->command;
            panel->depth++;
            /* Continue in the selected sequence. */
        case 5:
            panel->command = -1;
            panel->sequence = first;
            break;
        case 14:
            /*
             * A new repeat saves its location and count, then jumps to first. Each
             * return to that location consumes one count. Zero on entry skips the
             * repeat.
             */
            if (panel->repeats != 0 &&
                panel->repeat_sequence[panel->repeats - 1] == panel->sequence &&
                panel->repeat_command[panel->repeats - 1] == panel->command) {
                if (--panel->remaining[panel->repeats - 1] == 0) {
                    panel->repeats--;
                    break;
                }
            } else if (second != 0) {
                panel->repeat_sequence[panel->repeats] = panel->sequence;
                panel->repeat_command[panel->repeats] = panel->command;
                panel->remaining[panel->repeats] = second;
                panel->repeats++;
            } else {
                break;
            }
            panel->command = first - 1;
            break;
        case 4:
            /* The next fetch increments this value to the requested command index. */
            panel->command = first - 1;
            break;
        }
    }
    /* Saturate each updated channel to the range 0 through 255. */
    for (channel = 0; channel < 16; channel++) {
        s32 value = panel->channels[channel] + panel->deltas[channel];
        if (value < 0) {
            panel->channels[channel] = 0;
        } else if (value > 255) {
            panel->channels[channel] = 255;
        } else {
            panel->channels[channel] = value;
        }
    }
    /* A delay of 1 or 2 permits another fetch on the next invocation. */
    panel->delay -= 2;
}

/* === Slide storage and composition === */

/* Switch the resource arena base to D_801BA710 before scene allocation. */
void cutscene_slide_prepare_arena(void)
{
    campaign_reset_scene_resource_arena();
}

/* Restore the arena at D_80243DB0 and prepare the global handle slot again. */
void cutscene_slide_restore_arena(void)
{
    func_001CF9C0();
}

/* Allocate five images of 320 by 240 two byte pixels plus eight header bytes each. */
void cutscene_slide_alloc_buffers(void)
{
    s32 index;

    for (index = 0; index < 5; index++) {
        D_801BA5E0[index] = resource_alloc(0x25808);
    }
}

/* Free only the five original allocations. The pointers are left in place. */
void cutscene_slide_free_buffers(void)
{
    s32 index;

    for (index = 0; index < 5; index++) {
        resource_free(D_801BA5E0[index]);
    }
}

/* Give the layer unit scale, zero rotation and the requested Z translation. */
static inline void reset_layer(Descriptor15ImageLayer *layer, float depth)
{
    layer->translation[0] = layer->translation[1] = 0.0f;
    layer->translation[2] = depth;
    layer->rotation[0] = layer->rotation[1] = layer->rotation[2] = 0.0f;
    layer->scale[0] = layer->scale[1] = layer->scale[2] = 1.0f;
    layer->field28[0] = layer->field28[1] = layer->field28[2] = layer->field28[3] = 255;
    *(s32 *)(layer->field28 + 4) = 1;
}

/*
 * Render one slide by table index and retain the result in D_801BA5E0. The selection
 * word controls resource lookup. The placement pair moves both layers together, while
 * the queued roster poses draw between them.
 */
void cutscene_slide_render_to_buffer(s32 index)
{
    Descriptor15DrawQueue *queue;
    CombatDrawCommand *start;
    SizeCE *image;
    Descriptor10ResourceHeader *background;
    void *pixels;
    float dx, dy, dz, distance, angle;
    double pi;
    u32 i;
    s32 selector;
    if (index >= 5) {
        /* During seven slide playback, index 5 overwrites 0 and index 6 overwrites 1. */
        D_801BA5E0[index] = D_801BA5E0[index - 5];
    }
    queue = resource_alloc(0x5D84);
    bzero(queue, 0x5D84);
    selector = D_801B9520[index];
    /* Bit 15 selects directory 0x16B3D18 when set. Only the low byte indexes the art. */
    if (selector & 0x8000) {
        D_801BA604 = 0;
    } else {
        D_801BA604 = 1;
    }
    D_801BA70D = selector;
    background = func_001E3440((u8)selector);
    cutscene_slide_load_art_tables();
    campaign_init_sprite_pool();
    bzero(&D_801BA608, sizeof(D_801BA608));
    reset_layer(&D_801BA608.layers[0], -5.0f);
    reset_layer(&D_801BA608.layers[1], -905.0f);
    bzero(D_801BA608.field80, 0x1A);
    dy = D_801B9550 - D_801B955C;
    dx = D_801B954C - D_801B9558;
    D_801BA608.layers[0].image = background;
    D_801B9574 = 0.0f;
    dz = D_801B9554 - D_801B9560;
    /*
     * The first angle uses the XY distance and the second uses signed X. Both use the
     * same Z difference.
     */
    distance = __builtin_sqrtf(dy * dy + dx * dx);
    angle = func_0002d3e0(distance, dz) * 180.0f;
    pi = D_801BA4D0;
    D_801B956C = (double)angle / pi + D_801BA4D8;
    D_801B9570 = (double)(func_0002d3e0(dx, dz) * 180.0f) / pi;
    func_001E4C74(queue);
    /*
     * Step each staged pose once for the image. Further slide blends use cached pixels.
     */
    for (i = 0; i < D_801BA608.count; i++) {
        func_001E8DD8((Descriptor15Panel *)&D_801BA608.objects[i].id, 256, 0, 0, 0);
    }
    for (i = 0; i < D_801BA674; i++) {
        BattleRosterRecord *record = (BattleRosterRecord *)(i * sizeof(*record) + (u32)D_801BA670);
        /* The entry's resource_key at offset 0x38 is also the panel ID. */
        func_001E8DD8((Descriptor15Panel *)((u8 *)record->primary_children[0] + 0x38), record->primary_class_id.word, 0, 0, 0);
    }
    func_001E87F4(queue);
    /* Both layers take the same X and Y but retain their separate Z values. */
    D_801BA608.layers[0].translation[0] = D_801B9530[index][0];
    D_801BA608.layers[0].translation[1] = D_801B9530[index][1];
    D_801BA608.layers[1].translation[0] = D_801B9530[index][0];
    D_801BA608.layers[1].translation[1] = D_801B9530[index][1];
    func_001E7E74();
    cutscene_slide_set_layer_transform(&D_801BA608.layers[0]);
    func_001E809C();
    func_001E88F4();
    func_001E8A7C(queue);
    cutscene_slide_set_layer_transform(&D_801BA608.layers[1]);
    func_001E8264();
    /*
     * This extra rectangle with primitive color 0x00000090 requires the full selector
     * to equal 0x8004. The fixed object test uses only bit 15 and the low byte.
     */
    if (D_801B9520[index] == (s16)0x8004) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        COMBAT_DRAW_PAIR(0xFA000000, 0x90);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    /* Advance past one SizeCE header before copying the rendered pixels. */
    pixels = D_801BA5E0[index] + 1;
    start = D_801BA700;
    COMBAT_DRAW_PAIR(0xE9000000, 0);
    COMBAT_DRAW_PAIR(0xDF000000, 0);
    func_00019c04(start, (g_display_list_cursor - start) * sizeof(*start), 0, 0);
    func_00019e10();
    /*
     * The project's bcopy takes the source first. Copy 320 times 240 times two bytes.
     */
    bcopy(D_801BA6FC, pixels, 0x25800);
    resource_free(D_801BA700);
    resource_free(D_801BA6E8);
    resource_free(D_801BA708);
    resource_free(D_801BA704);
    image = D_801BA5E0[index];
    image->unk0[0] = '6';
    image->unk0[1] = '4';
    image->unk0[3] = 2;
    image->w = 320;
    image->unk0[2] = 0;
    image->h = 240;
    func_001E53CC();
    func_001D143C();
    cutscene_slide_free_art_tables();
    resource_free(queue);
}

/* === Stored slides and draw callbacks === */

/* Draw a stored image at the origin with the supplied alpha. */
void cutscene_slide_draw(s32 index, s32 alpha)
{
    SizeCE *image;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9770);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    image = D_801BA5E0[index];
    campaign_draw_image_region(image, 0, 0, image->w, image->h, 0, 0);
}

/* Draw the available image when the blend has only one valid index. */
static inline void draw_one(s32 index, s32 alpha)
{
    SizeCE *image;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9770);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    image = D_801BA5E0[index];
    campaign_draw_image_region(image, 0, 0, image->w, image->h, 0, 0);
}

/* Blend two stored slides. A negative index draws the other image alone. */
void cutscene_slide_draw_blend(s32 first, s32 second, s32 alpha, s32 blend)
{
    SizeCE *first_image, *second_image;
    s32 width, height, rows, row;
    if (first < 0) {
        draw_one(second, alpha);
        return;
    }
    if (second < 0) {
        draw_one(first, alpha);
        return;
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B97D8);
    /*
     * For a pair, the low blend byte goes to primitive color and the low alpha byte to
     * environment color.
     */
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)blend);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | (u8)alpha);
    first_image = D_801BA5E0[first];
    second_image = D_801BA5E0[second];
    /*
     * The first image determines the shared bounds. Each image gets 0x800 bytes per
     * strip, or three 640 byte rows at width 320.
     */
    width = first_image->w;
    height = first_image->h;
    rows = 0x800 / (s32)campaign_image_row_bytes(first_image->unk0[3], width);
    for (row = 0; row < height; row += rows) {
        s32 count = rows;
        if (height - row < count) count = height - row;
        campaign_load_texture_tile(first_image + 1, 0, 0, first_image->unk0[2], first_image->unk0[3],
                     campaign_image_aligned_width(first_image->unk0[3], first_image->w), first_image->h, 0, row,
                     campaign_image_aligned_width(first_image->unk0[3], width) - 1, row + count - 1,
                     0, 0, 0, 0, 0, 0, 0);
        /* Load tile 1 at offset 256 in eight byte units, after tile 0. */
        campaign_load_texture_tile(second_image + 1, 256, 1, second_image->unk0[2], second_image->unk0[3],
                     campaign_image_aligned_width(second_image->unk0[3], second_image->w), second_image->h, 0, row,
                     campaign_image_aligned_width(second_image->unk0[3], width) - 1, row + count - 1,
                     0, 0, 0, 0, 0, 0, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_STRIP(0, row * 4, width * 4, (row + count) * 4, 0, row);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

/* Disable pose rotation for type 3, pass flag bit 1 as the tint switch and return 1. */
s32 cutscene_slide_draw_entry(Descriptor15DrawEntry *entry)
{
    cutscene_slide_draw_roster_pose(entry, entry->type != 3, entry->flags & 2, 0, 0, 0);
    return 1;
}

/* Order entry pointers by increasing depth, decreasing scaled Y, then pool position. */
s32 func_001E9D84(const void *left, const void *right)
{
    Descriptor15DrawEntry *first = *(Descriptor15DrawEntry *const *)left;
    Descriptor15DrawEntry *second = *(Descriptor15DrawEntry *const *)right;

    if (first->depth < second->depth) return -1;
    if (first->depth > second->depth) return 1;
    if (first->y < second->y) return 1;
    if (first->y > second->y) return -1;
    return first - second;
}

/* Define these after use so KMC loads the named constants directly. */
static const double D_801BA470 = 1.1;
