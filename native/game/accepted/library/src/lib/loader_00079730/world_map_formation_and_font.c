/*
 * World map squad preview and proportional lettering. D_801A7960 points at the
 * FormationDisplayState prefix of FormationBuffers. The preview retains the supplied
 * SquadRecord and derives cell graphics from its positions and member classes. It leaves
 * the squad layout unchanged.
 *
 * When moving the grid, adjust the cell and member projections together. The map passes
 * zero for use_source_positions so both passes reverse the nine positions. For date text,
 * pair changes to D_801A7A60 with the month offsets used by world_map_draw_calendar_date.
 */

#include "game/character_record.h"
#include "game/class_sprite_table.h"
#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"
#include "game/member_sprite_count.h"
#include "game/scenario_formation_display.h"

typedef struct {
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
    s16 s;
    s16 t;
} FormationSprite;

typedef struct {
    FormationDisplayState display;
    void *image_30;
} FormationBuffers;

u8 D_801A78D4[32] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xFF, 0xFF, 0x18, 0xC6, 0x94, 0xA5,
};
static u8 s_formation_padding[12] = { 0 };
static FormationSprite D_801A7900[] = {
    { 1, 1, 32, 22, 0, 0 },
    { 1, 1, 32, 18, 0, 25 },
    { 1, 4, 17, 18, 0, 44 },
    { 10, 1, 26, 14, 0, 44 },
    { 1, 4, 22, 22, 0, 62 },
    { 10, 4, 31, 23, 0, 62 },
    { 1, 1, 41, 19, 0, 81 },
    { 1, 1, 26, 23, 0, 105 },
};
FormationDisplayState *D_801A7960 = 0;
static u16 D_801A7964[] = {
    0x0000, 0x5A05, 0x7A85, 0x4105, 0xAB89, 0xABCB, 0xA389, 0xB451,
    0x8B07, 0xB40B, 0xC4D3, 0xCCD3, 0xC517, 0x1085, 0xD623, 0xD5DB,
    0x0000, 0x10D7, 0x08DF, 0x0911, 0x1969, 0x21EB, 0x1967, 0x3A6D,
    0x1123, 0x21ED, 0x4271, 0x42B1, 0x52EF, 0x1085, 0x8433, 0x6333,
    0x0000, 0x58C5, 0x78C3, 0x4103, 0xA147, 0xA9C9, 0x9947, 0xB24F,
    0x8905, 0xB1C9, 0xC251, 0xC291, 0xBAD5, 0x1085, 0xCC21, 0xCB19,
};
static u8 s_formation_tail[20] = { 0 };

static u16 D_801A79D8[] = {
    0x0000, 0x0001, 0x5209, 0x6452, 0xFFC5, 0xFFFF, 0x0000, 0x0000
};

static CombatDrawCommand D_801A79E8[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xE200001C, 0x0F0A7008 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3001201, 0x00000000 },
    { 0xE3001001, 0x00008000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

/* Left and right spacing adjustments in pixels, indexed by the character byte minus 'A'. */
static s8 D_801A7A60[][2] = {
    { 1, 4 }, { 1, 4 }, { 1, 4 }, { 1, 4 }, { 1, 4 }, { 1, 4 }, { 1, 4 }, { 1, 4 },
    { 4, 5 }, { 1, 5 }, { 1, 4 }, { 1, 4 }, { 1, 3 }, { 1, 4 }, { 1, 4 }, { 1, 4 },
    { 1, 4 }, { 1, 4 }, { 1, 4 }, { 1, 5 }, { 1, 4 }, { 1, 5 }, { 1, 5 }, { 1, 4 },
    { 1, 5 }, { 1, 4 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 2, 6 }, { 2, 6 }, { 2, 6 }, { 2, 6 }, { 2, 6 }, { 2, 8 }, { 2, 6 }, { 2, 6 },
    { 4, 7 }, { 2, 6 }, { 2, 6 }, { 4, 7 }, { 2, 5 }, { 2, 5 }, { 3, 6 }, { 2, 5 },
    { 2, 6 }, { 2, 6 }, { 2, 6 }, { 3, 6 }, { 2, 6 }, { 2, 7 }, { 2, 4 }, { 2, 5 },
    { 2, 6 }, { 2, 6 }, { 2, 9 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
};

extern const u8 D_801A8228;

void *resource_alloc(unsigned int);
void *resource_load_decompressed(u32 handle);
void *resource_free(void *ptr);
u8 class_get_unit_size(int primary_class_id, int secondary_class_id);
int class_get_icon_index(int primary_class_id, int secondary_class_id);

void world_map_build_formation_palettes(void);

#define FORMATION_CLIP4(value) (((u32)(value) << 2) & \
    (u32)(~(s32)(s16)((u32)(value) << 2) >> 31) & 0xFFCu)
/* Emit screen bounds and the texture origin correction for negative coordinates. */
#define FORMATION_RECTANGLE(left, top, right, bottom) { \
    CombatDrawCommand *rectangle = g_display_list_cursor++; \
    CombatDrawCommand *texture_origin; \
    s32 clipped_x = (s16)((u32)(left) << 2); \
    s32 scaled_top; \
    u32 origin_word; \
    rectangle->first = (FORMATION_CLIP4(right) << 12) | \
        ((FORMATION_CLIP4(bottom) | 0xE4000000u) & 0xFF000FFFu); \
    rectangle->second = (FORMATION_CLIP4(left) << 12) | FORMATION_CLIP4(top); \
    texture_origin = g_display_list_cursor++; \
    texture_origin->first = 0xE1000000u; \
    if (clipped_x < 0) { \
        s32 scaled = clipped_x * 8; \
        scaled &= -(scaled < 1); \
        origin_word = (0u - (u32)scaled) << 16; \
    } else { \
        origin_word = 0; \
    } \
    texture_origin->second = origin_word; \
    scaled_top = (s32)((u32)(top) << 2); \
    if (scaled_top < 0) { \
        s32 scaled = (s32)((u32)(top) << 18) >> 13; \
        scaled &= -(scaled < 1); \
        texture_origin->second = origin_word | (u16)(0u - (u32)scaled); \
    } \
}
#define FORMATION_RECTANGLE_END() \
    COMBAT_DRAW_PAIR(0xF1000000u, 0x04000400u) \
    COMBAT_DRAW_PAIR(0xE7000000u, 0)
#define FORMATION_PALETTE(image, load_end) \
    COMBAT_DRAW_PAIR(0xFD100000u, (u32)(image)) \
    FORMATION_PALETTE_TAIL(load_end)
#define FORMATION_PALETTE_TAIL(load_end) \
    COMBAT_DRAW_PAIR(0xE8000000u, 0) \
    COMBAT_DRAW_PAIR(0xF5000100u, 0x07000000u) \
    COMBAT_DRAW_PAIR(0xE6000000u, 0) \
    COMBAT_DRAW_PAIR(0xF0000000u, (load_end)) \
    COMBAT_DRAW_PAIR(0xE7000000u, 0)
#define FORMATION_TEXTURE(image, load_tile, load_size, render_header, render_tile, render_size) \
    COMBAT_DRAW_PAIR(0xFD500000u, (u32)(image)) \
    COMBAT_DRAW_PAIR(0xF5500000u, (load_tile)) \
    COMBAT_DRAW_PAIR(0xE6000000u, 0) \
    COMBAT_DRAW_PAIR(0xF3000000u, (load_size)) \
    COMBAT_DRAW_PAIR(0xE7000000u, 0) \
    COMBAT_DRAW_PAIR((render_header), (render_tile)) \
    COMBAT_DRAW_PAIR(0xF2000000u, (render_size))
#define FORMATION_BACKGROUND(image, x, y) \
    FORMATION_TEXTURE((image), 0x07000000u, 0x073EF0ABu, \
                      0xF5481800u, 0, 0x0017C050u) \
    COMBAT_DRAW_PAIR(0xE7000000u, 0) \
    FORMATION_RECTANGLE((x), (y), ((x) + 96), ((y) + 21)) \
    FORMATION_RECTANGLE_END()
#define PAIR COMBAT_DRAW_PAIR
#define TILE(op, x, y) ((u32)(op) | COMBAT_DRAW_FIELD(x, 12, 12) | COMBAT_DRAW_FIELD(y, 0, 12))
#define XY(x, y) (COMBAT_DRAW_FIELD(x, 12, 12) | COMBAT_DRAW_FIELD(y, 0, 12))

#define SPRITE_CLIP(value) ((u32)((s16)((value) << 2) > 0 ? (s16)((value) << 2) : 0) & 0xFFF)
#define SPRITE_SHIFT(value) (((s16)((value) << 2) * 1024) >> 7)
#define SPRITE_OFFSET_X(value) ((s16)((value) << 2) < 0 ? (SPRITE_SHIFT(value) < 0 ? SPRITE_SHIFT(value) : 0) : 0)
#define SPRITE_OFFSET_Y(value) (((value) << 2) < 0 ? (SPRITE_SHIFT(value) < 0 ? SPRITE_SHIFT(value) : 0) : 0)

/* === Preview resources === */

/* Draw one clipped formation sprite relative to (x,y) using D_801A7900. */
static void func_00083610(s32 x, s32 y, u16 index)
{
    FormationSprite *sprite = &D_801A7900[index];
    s32 frame_padding; /* Preserve the eight-byte stack frame. */

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | (SPRITE_CLIP(sprite->x1 + x) << 12) |
                     SPRITE_CLIP(sprite->y1 + y),
                     (SPRITE_CLIP(sprite->x0 + x) << 12) | SPRITE_CLIP(y + sprite->y0));
    COMBAT_DRAW_PAIR(0xE1000000,
        COMBAT_DRAW_FIELD((sprite->s << 5) - SPRITE_OFFSET_X(sprite->x0 + x), 16, 16) |
        COMBAT_DRAW_FIELD((sprite->t << 5) - SPRITE_OFFSET_Y(y + sprite->y0), 0, 16));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Allocate the shared preview, load three member image banks and derive two palettes before
 * loading the background and cells.
 */
void world_map_init_formation_preview(void)
{
    D_801A7960 = resource_alloc(sizeof(FormationBuffers));
    D_801A7960->member_image_14 = (u32)resource_load_decompressed(0x1DBB2AC);
    D_801A7960->member_image_18 = (u32)resource_load_decompressed(0x1DB47A0);
    D_801A7960->member_image_1C = (u32)resource_load_decompressed(0x1DC3320);
    D_801A7960->field_20[0] = (u32)resource_alloc(0xC00);
    D_801A7960->field_20[1] = (u32)resource_alloc(0xC00);
    world_map_build_formation_palettes();
    D_801A7960->background_image = (u32)resource_load_decompressed(0x1DF9F8C);
    D_801A7960->cell_image = (u32)resource_load_decompressed(0x1DB3672);
    ((FormationBuffers *)D_801A7960)->image_30 = resource_load_decompressed(0x1DC3064);
}

/*
 * Free the images, derived palettes and preview storage. The global pointer is left in
 * place.
 */
void world_map_free_formation_preview(void)
{
    resource_free(((FormationBuffers *)D_801A7960)->image_30);
    resource_free((void *)D_801A7960->cell_image);
    resource_free((void *)D_801A7960->background_image);
    resource_free((void *)D_801A7960->field_20[1]);
    resource_free((void *)D_801A7960->field_20[0]);
    resource_free((void *)D_801A7960->member_image_1C);
    resource_free((void *)D_801A7960->member_image_18);
    resource_free((void *)D_801A7960->member_image_14);
    resource_free(D_801A7960);
}

/* === Squad footprint and projection === */
/* Build formation display flags from the five members of a scenario record. */
void world_map_build_formation_masks(s32 use_source_positions, const SquadRecord *source_record)
{
    FormationDisplayState *display;
    s32 slot;
    s32 position;
    u8 member_id;
    u32 member_index;
    u8 primary_class;
    u8 secondary_class;
    u8 *cell;

    display = D_801A7960;
    slot = 0;
    /*
     * Keep the squad pointer for the later member pass. A zero position mode maps p to 8
     * minus p. Only character IDs 1 through 99 of size 2 expand the mask.
     */
    display->source_record = source_record;
    /* The flag bytes immediately follow the stored scenario pointer. */
    do {
        u8 *reset_cell = (u8 *)display + slot;
        /* Start with nine full masks followed by six empty masks for the second layer. */
        if (slot < 9) {
            reset_cell[sizeof(display->source_record)] = 0xF;
        } else {
            reset_cell[sizeof(display->source_record)] = 0;
        }
        slot++;
    } while (slot < 15);

    slot = 0;
    do {
        if (use_source_positions == 0) {
            position = 8 - source_record->positions[slot];
        } else {
            position = source_record->positions[slot];
        }
        member_id = source_record->members[slot];
        member_index = member_id;
        secondary_class = 0;
        /*
         * Soldier IDs bypass expansion. For character IDs the squad's high bit selects the
         * scenario class records for this pass.
         */
        if (member_index >= 100) {
            primary_class = 0;
            member_id = 0;
        } else if (display->source_record->flags & 0x80) {
            primary_class = g_scenario_character_records[member_index].primary_class_id;
            secondary_class = g_scenario_character_records[member_index].secondary_class_id;
        } else {
            primary_class = g_player_character_records[member_index].record.primary_class_id;
            secondary_class = g_player_character_records[member_index].record.secondary_class_id;
        }

        if (member_id != 0 && class_get_unit_size(primary_class, secondary_class) == 2) {
            /* The switches apply the column-specific masks to adjacent flag bytes. */
            cell = (u8 *)display + position;
            /*
             * The pointer occupies four bytes. cell[4] is flag p and cell[13] is flag p +
             * 9.
             */
            cell[4] = 0xF;
            /*
             * In the first two rows, add mask 3 on the next layer. Only the middle column
             * can also touch both horizontal neighbors.
             */
            if (position < 6) {
                cell[13] |= 3;
                switch (position % 3) {
                case 0:
                    cell[14] |= 1;
                    cell[5] |= 5;
                    break;
                case 1:
                    cell[14] |= 1;
                    cell[12] |= 2;
                    cell[3] |= 0xA;
                    cell[5] |= 5;
                    break;
                case 2:
                    cell[12] |= 2;
                    cell[3] |= 0xA;
                    break;
                }
            }
            /*
             * For rows after the first, keep bits 0 and 1 above p. Clear bit 2 above right
             * or bit 3 above left where those neighbors exist.
             */
            if (position >= 3) {
                u8 *previous_cell = (u8 *)display + position;
                previous_cell[1] &= 3;
                switch (position % 3) {
                case 0:
                    previous_cell[2] &= 0xB;
                    break;
                case 1:
                    previous_cell[2] &= 0xB;
                    previous_cell[0] &= 7;
                    break;
                case 2:
                    previous_cell[0] &= 7;
                    break;
                }
            }
        }
        slot++;
    } while (slot < 5);
}

/* Draw the formation background, index masks, and the five member sprites. */
void world_map_draw_formation_preview(s32 x, s32 y)
{
    FormationDisplayState *display;
    const SquadRecord *source_record;
    s32 index;
    /* The halfword count preserves the compiler scheduling of the cell setup. */
    s16 palette_colors;
    u32 alternate;
    CombatDrawCommand *initial_command;

    initial_command = g_display_list_cursor++;
    display = D_801A7960;
    initial_command->first = 0xDE000000u;
    initial_command->second = (u32)D_801A79E8;
    source_record = display->source_record;
    COMBAT_DRAW_PAIR(0xD7000002u, 0x80008000u)
    FORMATION_PALETTE(display->background_image, 0x073FC000u)
    /* Stack three 96 by 21 background strips from (x,y) before projecting the cells. */
    FORMATION_BACKGROUND(display->background_image + 0x300, x, y)
    y += 21;
    FORMATION_BACKGROUND(D_801A7960->background_image + 0xAE0, x, y)
    y += 21;
    FORMATION_BACKGROUND(D_801A7960->background_image + 0x12C0, x, y)

    FORMATION_TEXTURE(D_801A7960->cell_image, 0x07000000u, 0x073FF400u,
                      0xF5400400u, 0, 0x0007C1FCu)
    x += 36;
    y -= 32;
    index = 0;
    palette_colors = 16;
    for (; index < 15; index++) {
        /*
         * Draw flags 0 through 5 and 9 through 14. The last three base cells have no pass
         * here.
         */
        if (index < 6 || index > 8) {
            s32 column;
            s32 column_quotient;
            s32 row;
            s32 layer;
            s32 palette_offset;
            s32 cell_x;
            s32 projected_x;
            s32 projected_y;
            s32 cell_y;
            CombatDrawCommand *palette_command;

            column_quotient = index / 3;
            layer = index / 9;
            palette_command = g_display_list_cursor++;
            palette_command->first = 0xFD100000u;
            /* Alternate two groups of 16 colors by cell index. */
            palette_offset = (index & 1) * palette_colors;
            COMBAT_DRAW_PAIR(0xE8000000u, 0)
            COMBAT_DRAW_PAIR(0xF5000100u, 0x07000000u)
            COMBAT_DRAW_PAIR(0xE6000000u, 0)
            column = index - column_quotient * 3;
            projected_x = x - column * 19;
            palette_command->second = (u32)(D_801A7964 + palette_offset);
            COMBAT_DRAW_PAIR(0xF0000000u, 0x0703C000u)
            row = (index - layer * 9) / 3;
            COMBAT_DRAW_PAIR(0xE7000000u, 0)
            cell_x = projected_x + row * 10 + layer * 10;
            projected_y = column * 6;
            projected_y -= 12;
            cell_y = y + projected_y + row * 15 + layer * 10;
            /*
             * Only the eight listed masks have sprite mappings. An empty mask emits no
             * tile.
             */
            switch (display->cell_flags[index]) {
            case 15:
                func_00083610(cell_x, cell_y, 0);
                break;
            case 11:
                func_00083610(cell_x, cell_y, 7);
                break;
            case 10:
                func_00083610(cell_x, cell_y, 4);
                break;
            case 7:
                func_00083610(cell_x, cell_y, 6);
                break;
            case 5:
                func_00083610(cell_x, cell_y, 5);
                break;
            case 3:
                func_00083610(cell_x, cell_y, 1);
                break;
            case 2:
                func_00083610(cell_x, cell_y, 2);
                break;
            case 1:
                func_00083610(cell_x, cell_y, 3);
                break;
            }
        }
    }

    /* Address-taken labels retain the retail zero-mode tests. The compiler
     * removes each computed jump to the immediately following statement. */
    /* This pass fixes alternate at zero for character classes and palette offsets. */
    alternate = 0;
    COMBAT_DRAW_PAIR(0xD7000000u, 0x80008000u)
    for (index = 0; index < 5; index++) {
        u32 member_id = source_record->members[index];
        u8 tile_index;
        if (member_id != 0) {
            /*
             * Member anchors step by (-19,6) per column, (10,15) per row and (10,10) per
             * layer.
             */
            s32 position = 8 - source_record->positions[index];
            s32 column_quotient = position / 3;
            s32 column = position - column_quotient * 3;
            s32 member_x = x + 8;
            s32 projected_x = member_x - column * 19;
            s32 layer = position / 9;
            s32 row = position - layer * 9;
            s32 projected_y;
            s32 member_y;

            row /= 3;
            member_x = projected_x + row * 10 + layer * 10;
            projected_y = y + column * 6 + row * 15;
            member_y = projected_y + layer * 10;

            /*
             * Soldiers use the returned count minus one as the image index. Zero omits the
             * icon.
             */
            if (member_id >= 100) {
                u8 sprite = func_00040FF4(D_801A8228, member_id);
                if (sprite != 0) {
                    CombatDrawCommand *sync = g_display_list_cursor++;
                    FormationDisplayState *sprite_display = D_801A7960;
                    CombatDrawCommand *palette_command;
                    u32 palette;

                    sync->first = 0xE7000000u;
                    sync->second = 0;
                    palette_command = g_display_list_cursor++;
                    palette_command->first = 0xFD100000u;
                    palette = sprite_display->member_image_14;
                    tile_index = sprite - 1;
                    if (alternate == 0) {
                        palette += 0x200;
                    }
                    palette_command->second = palette;
                    FORMATION_PALETTE_TAIL(0x073FC000u)
                    COMBAT_DRAW_PAIR(0xD7000002u, 0x80008000u)
                    {
                        s32 image_offset = tile_index * 0x180 + 0x400;
                        FORMATION_TEXTURE(sprite_display->member_image_14 + image_offset,
                                          0x07080200u, 0x070BF400u,
                                          0xF5480400u, 0x00080200u, 0x0003C05Cu)
                    }
                    COMBAT_DRAW_PAIR(0xE7000000u, 0)
                    FORMATION_RECTANGLE(member_x, member_y - 24, member_x + 16, member_y)
                    FORMATION_RECTANGLE_END()
                }
            } else {
                u8 primary_class;
                u8 secondary_class;
                u8 member_size;

                {
                    if (alternate != 0) {
                        primary_class = g_scenario_character_records[member_id].primary_class_id;
                        secondary_class = g_scenario_character_records[member_id].secondary_class_id;
                    } else {
                        primary_class = g_player_character_records[member_id].record.primary_class_id;
                        secondary_class = g_player_character_records[member_id].record.secondary_class_id;
                    }
                }
                member_size = class_get_unit_size(primary_class, secondary_class);
                tile_index = class_get_icon_index(primary_class, secondary_class);
                COMBAT_DRAW_PAIR(0xE7000000u, 0)
                switch (member_size) {
                case 1: {
                    u32 image;
                    u32 palette;
                    CombatDrawCommand *palette_command;
                    /* Class bit 7 chooses between the two banks of 16 by 24 icons. */
                    if (g_class_sprite_table[primary_class].flags & 0x80) {
                        image = D_801A7960->member_image_1C;
                    } else {
                        image = D_801A7960->member_image_14;
                    }
                    palette_command = g_display_list_cursor++;
                    palette_command->first = 0xFD100000u;
                    palette = image;
                    if (alternate == 0) {
                        palette += 0x200;
                    }
                    palette_command->second = palette;
                    FORMATION_PALETTE_TAIL(0x073FC000u)
                    {
                        s32 image_offset = tile_index * 0x180 + 0x400;
                        FORMATION_TEXTURE(image + image_offset,
                                          0x07080200u, 0x070BF400u,
                                          0xF5480400u, 0x00080200u, 0x0003C05Cu)
                    }
                    COMBAT_DRAW_PAIR(0xE7000000u, 0)
                    FORMATION_RECTANGLE(member_x, member_y - 24, member_x + 16, member_y)
                    FORMATION_RECTANGLE_END()
                    break;
                }
                case 2: {
                    CombatDrawCommand *sync = g_display_list_cursor++;
                    FormationDisplayState *sprite_display = D_801A7960;
                    CombatDrawCommand *palette_command;
                    u32 palette;

                    sync->first = 0xE7000000u;
                    sync->second = 0;
                    palette_command = g_display_list_cursor++;
                    palette_command->first = 0xFD100000u;
                    palette = sprite_display->member_image_18;
                    if (alternate == 0) {
                        palette += 0x200;
                    }
                    palette_command->second = palette;
                    FORMATION_PALETTE_TAIL(0x073FC000u)
                    {
                        /*
                         * Each 32 by 28 icon takes 0x380 bytes after the 0x400 byte prefix.
                         */
                        s32 image_offset = tile_index * 0x380 + 0x400;
                        FORMATION_TEXTURE(sprite_display->member_image_18 + image_offset,
                                          0x07000000u, 0x071BF200u,
                                          0xF5480800u, 0, 0x0007C06Cu)
                    }
                    COMBAT_DRAW_PAIR(0xE7000000u, 0)
                    FORMATION_RECTANGLE(member_x - 8, member_y - 28, member_x + 24, member_y)
                    FORMATION_RECTANGLE_END()
                    break;
                }
                }
            }
        }
    }
}

/* === Palette conversion and map lettering === */

/*
 * Build two 256 color variants from each bank in order member_image_14, member_image_1C,
 * member_image_18. Preserve transparent entries and black. For other RGB555 colors the
 * first variant reduces blue and the second uses half brightness in all channels.
 */
void world_map_build_formation_palettes(void)
{
    s32 bank;
    u32 index;
    u16 *warm = (u16 *)D_801A7960->field_20[0];
    u16 *dark = (u16 *)D_801A7960->field_20[1];
    u16 *source;

    for (bank = 0; (u32)bank < 3; bank++) {
        if (bank != 1) {
            if (bank != 0) {
                goto bank2;
            }
            source = (u16 *)D_801A7960->member_image_14;
        } else {
            source = (u16 *)D_801A7960->member_image_1C;
        }
        goto convert;
bank2:
        source = (u16 *)D_801A7960->member_image_18;
convert:
        for (index = 0; index < 256; index++) {
            u16 pixel = *source++;
            u16 first, second;
            if (!(pixel & 1) || !(pixel & 0xFFFE)) {
                first = second = pixel;
            } else {
                u32 bits = pixel & 0xFFFF;
                /*
                 * Red has weight 0.59 here. Add 0.5 before clamping and scaling the
                 * channels.
                 */
                float light = (float)(s32)(bits >> 11) * 0.59f +
                    (float)(s32)((bits >> 6) & 31) * 0.3f +
                    (float)(s32)((bits >> 1) & 31) * 0.11f + 0.5f;
                u16 red, green, blue;
                if (light > 31.0f) light = 31.0f;
                red = (u32)light;
                green = (u32)light;
                blue = (u32)(light * 0.8f);
                first = (red << 11) | (green << 6) | (blue << 1) | (pixel & 1);
                red = (u32)(light * 0.5f);
                second = (red << 11) | (red << 6) | (red << 1) | (pixel & 1);
            }
            *warm++ = first;
            *dark++ = second;
        }
    }
}

/* Draw a 16 pixel square from a sheet of 16 columns starting at 'A'. */
void world_map_draw_font_glyph(s32 x, s32 y, s32 character)
{
    s32 column = (character - 'A') % 16;
    s32 s = column * 16;
    s32 row = (character - 'A') / 16;
    s32 t = row * 16;
    PAIR(0xFD08007F, (u32)((u8 *)D_80197AF8->palette + 0x20));
    PAIR(0xF5080200, 0x07080200);
    PAIR(0xE6000000, 0);
    PAIR(TILE(0xF4000000, s * 2, t * 4), TILE(0x07000000, (s + 16) * 2, (t + 16) * 4));
    PAIR(0xE7000000, 0);
    PAIR(0xF5000200, 0x00080200);
    PAIR(TILE(0xF2000000, s * 4, t * 4), XY((s + 16) * 4, (t + 16) * 4));
    PAIR(0xE7000000, 0);
    PAIR(TILE(0xE4000000, (x + 16) * 4, (y + 16) * 4), XY(x * 4, y * 4));
    PAIR(0xE1000000, COMBAT_DRAW_FIELD(column * 512, 16, 16) | COMBAT_DRAW_FIELD(t * 32, 0, 16));
    PAIR(0xF1000000, 0x04000400);
    PAIR(0xE7000000, 0);
}

/*
 * Draw a zero terminated byte string from (x,y). Glyphs 0 through 58 advance by 16 minus
 * both spacing adjustments. Other bytes advance eight pixels without drawing.
 */
void world_map_draw_font_text(s32 x, s32 y, u8 *text)
{
    u8 character;
    PAIR(0xFD100000, (u32)D_80197AF8->palette);
    PAIR(0xE8000000, 0);
    PAIR(0xF5000100, 0x7000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF0000000, 0x703C000);
    PAIR(0xE7000000, 0);
    PAIR(0xE200001C, 0xF0A7008);
    PAIR(0xE3001001, 0x8000);
    while ((character = *text) != 0) {
        u32 glyph = character - 'A';
        text++;
        /* The unsigned subtraction also sends characters below 'A' to the blank advance. */
        if (glyph >= 59) {
            x += 8;
            continue;
        }
        x -= D_801A7A60[glyph][0];
        world_map_draw_font_glyph(x, y, character);
        x = x + (16 - D_801A7A60[glyph][1]);
    }
}
