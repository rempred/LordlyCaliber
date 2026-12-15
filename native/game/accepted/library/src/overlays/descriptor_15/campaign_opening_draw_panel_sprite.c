/*
 * Draw an opening panel's sprite part by part from pose keys.
 * Apply channel opacity, scale and flips to textured strips.
 */
#include "game/descriptor_15_sprite.h"
#include "game/descriptor_15_texture.h"
#include "game/descriptor_15_panel.h"
#include "game/descriptor_15_indexed_pixels.h"
#include "game/descriptor_15_pose_key.h"
#include "game/dispatch_view.h"
#include "game/combat_draw.h"

extern CombatDrawVertex *D_80197178;
extern CombatDrawCommand D_801B8308[], D_801B8358[];
extern float D_801B81CC, D_801B81D0, D_801B81D4;

void func_00022e90(float matrix[4][4], float x, float y, float z);
void guMtxF2L(float matrix[4][4], void *fixed);
void guScale(void *matrix, float x, float y, float z);
void cutscene_write_textured_vertex(CombatDrawVertex *vertex, int x, int y, int u, int v);
u32 campaign_image_aligned_width(s32 format, u32 width);

#define WIDTH(image) campaign_image_aligned_width((image)->flags, (image)->width)

static inline u32 width_bits(u32 width, int multiplier)
{
    width--;
    width *= multiplier;
    width &= 0xFFF;
    width <<= 12;
    return width;
}

static inline u32 tile_line(u32 width)
{
    width += 7;
    width >>= 3;
    width &= 511;
    width <<= 9;
    return width;
}
static inline u32 tile_end(u32 coord) { return coord | 0x07000000; }
static inline u32 merge_tile(u32 line, u32 tile) { return line | tile; }
static inline u32 paired_width(Descriptor10ResourceHeader *image)
{
    u32 width;
    /* Compute the width when the companion command is emitted. */
    width = WIDTH(image);
    return width;
}

static inline u32 tile_row_word(u32 opcode, u32 row)
{
    return opcode | COMBAT_DRAW_FIELD(row, 0, 12);
}

void *func_0002e348(u32 key);
void *resource_free(void *pointer);

static inline void *sprite_image(s32 *part, u32 variant, u8 *attribute)
{
    u32 page = 0;
    u32 selector = 0;
    u32 i;
    s32 id = 0x25;
    for (i = 0; i < 10; i++) {
        Descriptor15Sprite *sprite = &((Descriptor15Sprite *)D_801BA6F8)[i];
        s32 index;
        Descriptor10ResourceHeader *source;
        void *image;
        u8 mode;
        s32 image_part;

        if (sprite->id != id)
            continue;
        index = *part;
        image_part = index;
        mode = sprite->source[index];
        if (mode >= 2)
            continue;
        switch (mode) {
        case 0:
            selector = sprite->selector;
            page = variant;
            break;
        case 1:
            selector = sprite->field10;
            page = 0;
            break;
        }
        if (selector != page)
            continue;
        if (attribute != 0)
            *attribute = sprite->attributes[image_part];
        if (sprite->parts[index] != 0) {
            sprite->timers[index] = 15;
            return sprite->parts[index];
        }
        source = func_0002e348(sprite->chunks[image_part + 4]);
        {
            u16 *palette = sprite->palettes + sprite->palette_indices[image_part] * 256;
            u32 selected = page < source->field_02 ? page : 0;
            u8 *value = &sprite->attributes[image_part];
            image = campaign_decode_sprite_page_and_alpha(source, selected, palette, value);
        }
        sprite->parts[index] = image;
        sprite->timers[index] = 15;
        resource_free(source);
        return image;
    }
    return 0;
}

s32 func_001D6148(Descriptor15Panel *data, s32 mode, s32 x, s32 y)
{
    KeyOut1CE key;
    float matrix[4][4];
    u8 intensity;
    s32 part;
    Descriptor15Panel *pose;
    s32 sequence;
    s32 red;
    s32 green;
    s32 blue;
    s32 alpha;
    s32 u_left, u_right;
    float red_bias, green_bias, blue_bias;
    s32 origin_x, origin_y, key_width, key_flags;
    u32 flip_flags;
    s32 stride, capacity, right;

    CombatDrawCommand *desired;
    CombatDrawCommand *draw_state;
    s32 remaining, left, top, orientation, drawn;
    int adjusted_red, adjusted_green, adjusted_blue;
    u8 *decoded_pixels;
    s32 rows, row, part_alpha;

    Descriptor10ResourceHeader *image, *companion;
    pose = data;
    desired = D_801B8358;
    sequence = data->image;
    alpha = (u8)((u32)data->alpha / 255);
    draw_state = 0;
    if (!alpha) {
        return 0;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0x100000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (mode) {
        func_00022e90(matrix, D_801B81CC, D_801B81D0, D_801B81D4);
    } else {
        func_00022e90(matrix, 0.0f, 0.0f, 0.0f);
    }
    matrix[3][0] = data->position[0] + pose->z;
    matrix[3][1] = data->position[1] + pose->y;
    matrix[3][2] = data->position[2] + pose->x;
    guMtxF2L(matrix, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8308);
    blue = 255;
    green = 255;
    red = 255;
    red_bias = green_bias = blue_bias = 255.0f;
    COMBAT_DRAW_PAIR(0xE200001C, 0x0C184240);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0C184240);
    part = 0;
    for (;;) {
        if (!pose->channels[part])
            goto next_channel;
        if (!func_001D1554(data->field54, sequence, part, &key)) {
            break;
        }
        decoded_pixels = sprite_image(&key.a, data->flags8C & 1, &intensity);
        if (!decoded_pixels) {
            /* Retail waits here when a pose part has no image. */
            for (;;) {
            }
        }
        part_alpha = alpha * pose->channels[part] / 255;
        {
            float r = red_bias, g = green_bias, b = blue_bias;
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
        COMBAT_DRAW_PAIR(0xFA000000,
                         ((u32)red << 24) | ((green & 255) << 16) | ((blue & 255) << 8) | (part_alpha & 255));
        image = (Descriptor10ResourceHeader *)decoded_pixels;
        stride = campaign_image_row_bytes(image->flags, image->width);
        companion = (Descriptor10ResourceHeader *)((u8 *)(image + 1) + stride * image->height);
        capacity = 4096 / (s32)(stride + campaign_image_row_bytes(companion->flags, companion->width));
        if (draw_state != desired) {
            CombatDrawCommand *cmd = g_display_list_cursor++;
            draw_state = desired;
            cmd->first = 0xDE000000;
            cmd->second = (u32)draw_state;
        }
        remaining = image->height;
        origin_x = key.b;
        origin_y = key.c;
        key_width = key.d;
        left = origin_x + x;
        right = (key_width + origin_x) + x;
        top = y - origin_y;
        flip_flags = data->flags58;
        if (flip_flags & 1) {
            left = -right;
            right = -(origin_x + x);
        }
        key_flags = key.f;
        orientation = flip_flags ^ (key_flags & 3);
        if (orientation & 1) {
            u_left = key_width - 1;
            u_right = 0;
        } else {
            u_left = 0;
            u_right = key_width - 1;
        }
        drawn = 0;
        guScale(D_801969B0, key.sx, key.sy, 1.0f);
        COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++);
        rows = capacity;
        if (remaining < rows) {
            rows = remaining;
        }
        row = orientation & 2 ? remaining - rows : 0;
        {
            s16 right_vertex;
            s16 left_u;
            s16 left_vertex;
            s16 right_u;
            right_vertex = (s16)(right - 1);
            left_u = (s16)u_left;
            left_vertex = left;
            right_u = (s16)u_right;
            do {
                if (!(orientation & 2)) {
                    int vertex_y = top - drawn;
                    int next_y, bottom_y;
                    cutscene_write_textured_vertex(D_80197178, left_vertex, (s16)vertex_y, left_u, (short)row);
                    cutscene_write_textured_vertex(D_80197178 + 1, right_vertex, (s16)vertex_y, right_u, (short)row);
                    next_y = vertex_y + 1;
                    bottom_y = (short)(next_y - rows);
                    cutscene_write_textured_vertex(D_80197178 + 2, left_vertex, bottom_y, left_u, (short)(row + rows - 1));
                    cutscene_write_textured_vertex(D_80197178 + 3, right_vertex, bottom_y, right_u, (short)(row + rows - 1));
                } else {
                    int vertex_y = top - drawn;
                    int next_y, bottom_y;
                    cutscene_write_textured_vertex(D_80197178, left_vertex, (s16)vertex_y, left_u, (short)(row + rows - 1));
                    cutscene_write_textured_vertex(D_80197178 + 1, right_vertex, (s16)vertex_y, right_u,
                                  (short)(row + rows - 1));
                    next_y = vertex_y + 1;
                    bottom_y = (short)(next_y - rows);
                    cutscene_write_textured_vertex(D_80197178 + 2, left_vertex, bottom_y, left_u, (short)row);
                    cutscene_write_textured_vertex(D_80197178 + 3, right_vertex, bottom_y, right_u, (short)row);
                }
                COMBAT_DRAW_PAIR(0x01004008, (u32)D_80197178);
                D_80197178 += 4;
                {
                    CombatDrawCommand *size_cmd, *load_cmd;
                    u32 size_width, primary_end;
                    u32 row_coord;
                    int end_coord, tile_offset;
                    u32 size_row;

                    CombatDrawCommand *companion_sync_cmd;
                    CombatDrawCommand *companion_size_cmd;
                    u32 companion_tile, companion_size_word;
                    if (companion->flags == 0) {
                        u32 narrow_row;
                        CombatDrawCommand *load_sync;
                        COMBAT_DRAW_PAIR(0xFD880000 |
                            COMBAT_DRAW_FIELD((paired_width(companion) >> 1) - 1, 0, 12),
                            (u32)((u8 *)companion + 8));
                        {
                            u32 line, tile_word;
                            s32 byte_count, word_index;
                            CombatDrawCommand *load_tile = g_display_list_cursor++;
                            line = COMBAT_DRAW_FIELD(((WIDTH(companion) >> 1) + 7) >> 3, 9, 9);
                            byte_count = capacity * stride;
                            word_index = byte_count / 8;
                            do {
                                tile_offset = word_index & 511;
                            } while (0);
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
                            /* Pack the source row into the load-tile command. */
                            narrow_row = row * 4 & 0xFFF;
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

                            tile_base = (capacity * stride) / 8 & 511;
                            companion_tile = 0xF5800000u;
                            companion_size_cmd = g_display_list_cursor;
                            companion_tile = tile_base | companion_tile;
                            companion_tile = merge_tile(line_word, companion_tile);
                        }
                        companion_sync_cmd[1].first = companion_tile;
                        companion_sync_cmd[1].second = 0;
                        g_display_list_cursor = companion_size_cmd + 1;

                        /* Pack the source row into the tile-size command. */
                        do {
                            companion_size_word = 0xF2000000u;
                            companion_size_word |= narrow_row;
                            companion_size_cmd->first = companion_size_word;
                        } while (0);
                        companion_size_cmd->second =
                            COMBAT_DRAW_FIELD((WIDTH(companion) - 1) * 4, 12, 12) | end_coord;
                    } else {
                        s32 wide_offset;
                        u32 wide_row;
                        CombatDrawCommand *load_sync;
                        COMBAT_DRAW_PAIR(0xFD880000 | COMBAT_DRAW_FIELD(paired_width(companion) - 1, 0, 12),
                                         (u32)((u8 *)companion + 8));
                        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD((WIDTH(companion) + 7) >> 3, 9, 9) |
                                             (wide_offset = ((capacity * stride) / 8 & 511) | 0xF5880000),
                                         0x07000000);
                        load_sync = g_display_list_cursor++;
                        load_sync->first = 0xE6000000;

                        {
                            CombatDrawCommand *load = g_display_list_cursor++;
                            u32 load_word;
                            /* Pack the source row into the load-tile command. */
                            wide_row = row * 4 & 0xFFF;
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
                        wide_offset = ((capacity * stride) / 8 & 511) | 0xF5880000;
                        companion_size_cmd = g_display_list_cursor;

                        companion_tile |= wide_offset;
                        companion_sync_cmd[1].first = companion_tile;
                        companion_sync_cmd[1].second = 0;
                        g_display_list_cursor = companion_size_cmd + 1;

                        /* Pack the source row into the tile-size command. */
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
                    /* Write the primary image commands through the tile-size allocation. */
                    do {
                        /* Publish the image address before allocating the next command. */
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
                        COMBAT_DRAW_PAIR(0xF5100000 | tile_line(WIDTH(image) * 2), (1u << 24));
                        size_cmd = g_display_list_cursor;
                    } while (0);
                    {
                        g_display_list_cursor = size_cmd + 1;
                        {
                            u32 render_tile;
                            render_tile = 1u << 24;
                            size_cmd->first = tile_row_word(0xF2000000, size_row);

                            size_width = COMBAT_DRAW_FIELD((WIDTH(image) - 1) * 4, 12, 12);
                            size_cmd->second = size_width | (primary_end | render_tile);
                        }
                    }
                }
                COMBAT_DRAW_PAIR(0x06000602, 0x406);
                drawn += rows - 1;
                if (!(orientation & 2)) {
                    int preceding = row - 1;
                    row = preceding + rows;
                } else {
                    int next = row + 1;
                    next -= rows;
                    row = next < 0 ? 0 : next;
                }
                remaining += 1 - rows;
                if (remaining < 2) {
                    break;
                }
                if (remaining <= rows) {
                    rows = remaining;
                }
            } while (1);
        }
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    next_channel:
        part++;
    }
    COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    return 0;
}
