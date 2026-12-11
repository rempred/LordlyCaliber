#include "game/descriptor_15_image_resources.h"
#include "game/descriptor_15_panel.h"
#include "game/descriptor_15_pose_key.h"
#include "game/dispatch_view.h"
#include "game/combat_draw.h"
#include "game/ovl16_list.h"
#include "game/descriptor_15_scene_record.h"
#include "game/descriptor_15_draw_entry.h"

extern CombatDrawVertex *D_80197178;
extern CombatDrawCommand D_801B9578[], D_801B95C8[], D_801B95D8[], D_801B95E8[], D_801B95F8[];
extern float D_801B956C, D_801B9570, D_801B9574;
extern const double D_801BA470;

void func_00022e90(float matrix[4][4], float x, float y, float z);
void guMtxF2L(float matrix[4][4], void *fixed);
void func_001EA2F4(u8 *entry, float *red, float *green, float *blue);
void *func_001E3A38(s32 id, s32 *part_index, u32 selector, u8 *attribute);
void guScale(void *matrix, float x, float y, float z);
void func_001E9E00(CombatDrawVertex *vertex, int x, int y, int u, int v);
u32 func_001CE070(s32 format, u32 width);
u32 func_001CE0C4(s32 format, u32 width);
void func_001EA40C(void *image, int type, int format, int width, int height, int x0, int y0, int x1, int y1,
                   u32 palette, u32 cms, u32 cmt, u32 masks, u32 maskt, u32 shifts, u32 shiftt);

#define FIELD COMBAT_DRAW_FIELD

#define WIDTH(image) func_001CE0C4((image)->flags, (image)->width)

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
static inline u32 tile_end(u32 coord)
{
    return coord | 0x07000000;
}
static inline u32 merge_tile(u32 line, u32 tile)
{
    return line | tile;
}
static inline u32 paired_width(Descriptor10ResourceHeader *image)
{
    u32 width;
    /* KMC barrier: keeps the width call within the companion command. */
    do {
        width = WIDTH(image);
    } while (0);
    return width;
}

static inline u32 tile_row_word(u32 opcode, u32 row)
{
    return opcode | FIELD(row, 0, 12);
}

s32 func_001E3BA4(Descriptor15DrawEntry *entry, s32 mode, s32 flags, s32 unused, s32 x, s32 y)
{
    KeyOut1CE key;
    float matrix[4][4];
    float red_bias, green_bias, blue_bias;
    u8 intensity;
    s32 part;
    BattleRosterRecord *record = entry->record;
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
        red = entry->field28[0] + 255;
        green = entry->field28[1] + 255;
        blue = entry->field28[2] + 255;
        func_001EA2F4((u8 *)entry, &red_bias, &green_bias, &blue_bias);
        COMBAT_DRAW_PAIR(0xFB000000, ((u32)red_bias << 24) | (((u32)green_bias & 255) << 16) |
                                         (((u32)blue_bias & 255) << 8) | 1);
        COMBAT_DRAW_PAIR(0xE200001C, 0x0C184240);
        single_state = D_801B95E8;
        paired_state = D_801B95F8;
    }
    for (part = 0;; part++) {
        companion = 0;
        if (!pose->channels[part]) {
            continue;
        }
        if (!func_8019B054(record->body_resource_key, sequence, part, &key)) {
            break;
        }
        decoded_pixels =
            func_001E3A38(record->body_resource_key, &key.a, record->secondary_class_id.word, &intensity);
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
        COMBAT_DRAW_PAIR(0xFA000000, ((u32)red << 24) | ((green & 255) << 16) | ((blue & 255) << 8) |
                                         (part_alpha & 255));
        image = (Descriptor10ResourceHeader *)decoded_pixels;
        stride = func_001CE070(image->flags, image->width);
        if (*(u16 *)&image->field_02 == 2) {
            companion = (Descriptor10ResourceHeader *)((u8 *)(image + 1) + stride * image->height);
            capacity = 4096 / (s32)(stride + func_001CE070(companion->flags, companion->width));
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
        if (orientation & 1) {
            u_left = key.d - 1;
            u_right = 0;
        } else {
            u_left = 0;
            u_right = key.d - 1;
        }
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
                func_001E9E00(D_80197178, left_vertex, (short)y, left_u, (short)row);
                func_001E9E00(D_80197178 + 1, right_vertex, (short)y, right_u, (short)row);
                next_y = y + 1;
                bottom_y = (short)(next_y - rows);
                func_001E9E00(D_80197178 + 2, left_vertex, bottom_y, left_u, (short)(row + rows - 1));
                func_001E9E00(D_80197178 + 3, right_vertex, bottom_y, right_u, (short)(row + rows - 1));
            } else {
                int y = top - drawn;
                int next_y, bottom_y;
                func_001E9E00(D_80197178, left_vertex, (short)y, left_u, (short)(row + rows - 1));
                func_001E9E00(D_80197178 + 1, right_vertex, (short)y, right_u, (short)(row + rows - 1));
                next_y = y + 1;
                bottom_y = (short)(next_y - rows);
                func_001E9E00(D_80197178 + 2, left_vertex, bottom_y, left_u, (short)row);
                func_001E9E00(D_80197178 + 3, right_vertex, bottom_y, right_u, (short)row);
            }
            COMBAT_DRAW_PAIR(0x01004008, (u32)D_80197178);
            D_80197178 += 4;
            if (companion == 0) {
                func_001EA40C(decoded_pixels + 8, image->field_02, image->flags, WIDTH(image), rows, 0, row,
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
                if (companion->flags == 0) {
                    u32 narrow_row;
                    CombatDrawCommand *load_sync;
                    COMBAT_DRAW_PAIR(0xFD880000 | FIELD((paired_width(companion) >> 1) - 1, 0, 12),
                                     (u32)((u8 *)companion + 8));
                    {
                        u32 line, tile_word;
                        CombatDrawCommand *load_tile = g_display_list_cursor++;
                        line = FIELD(((WIDTH(companion) >> 1) + 7) >> 3, 9, 9);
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
                        /* KMC barrier: keeps the row calculation with the load-tile command. */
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

                    /* KMC barrier: keeps the tile-size coordinate and opcode together. */
                    do {
                        companion_size_word = 0xF2000000u;
                        companion_size_word |= narrow_row;
                        companion_size_cmd->first = companion_size_word;
                    } while (0);
                    companion_size_cmd->second = FIELD((WIDTH(companion) - 1) * 4, 12, 12) | end_coord;
                } else {
                    u32 wide_row;
                    CombatDrawCommand *load_sync;
                    COMBAT_DRAW_PAIR(0xFD880000 | FIELD(paired_width(companion) - 1, 0, 12),
                                     (u32)((u8 *)companion + 8));
                    COMBAT_DRAW_PAIR(FIELD((WIDTH(companion) + 7) >> 3, 9, 9) |
                                         (tile_offset = (tile_bytes / 8 & 511) | 0xF5880000),
                                     0x07000000);
                    load_sync = g_display_list_cursor++;
                    load_sync->first = 0xE6000000;

                    {
                        CombatDrawCommand *load = g_display_list_cursor++;
                        u32 load_word;
                        /* KMC barrier: keeps the row calculation with the load-tile command. */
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

                    /* KMC barrier: keeps the tile-size coordinate and opcode together. */
                    do {
                        companion_size_word = 0xF2000000u;
                        companion_size_word |= wide_row;
                        companion_size_cmd->first = companion_size_word;
                    } while (0);
                    companion_size_cmd->second = FIELD((WIDTH(companion) - 1) * 4, 12, 12) | end_coord;
                }
                row_coord = row * 4;
                load_cmd = g_display_list_cursor;
                g_display_list_cursor = load_cmd + 1;
                load_cmd->first = 0xFD100000 | FIELD(WIDTH(image) - 1, 0, 12);
                /* KMC barrier: groups the primary texture commands through tile-size allocation. */
                do {
                    /* KMC barrier: stores the image address before loading the next command. */
                    do {
                        load_cmd->second = (u32)(decoded_pixels + 8);
                    } while (0);
                    row_coord = (u16)row_coord;
                    size_row = FIELD(row_coord, 0, 12);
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
                size_width = FIELD((WIDTH(image) - 1) * 4, 12, 12);
                size_end = primary_end | 0x01000000;
                size_cmd->second = size_width | size_end;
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
