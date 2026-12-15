/*
 * Prepare and draw both squads' formation panels in battle.
 * Cache icons and palettes in FormationPanelView, map members to grid
 * cells and draw optional HP bars and values.
 */
#include "common/bcopy.h"
#include "game/class_sprite_table.h"
#include "common/types.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/display_list_cursor.h"
#include "game/formation_panel.h"
#include "game/member_sprite_count.h"
#include "game/battle_callbacks.h"

typedef struct {
    void *img[3];
    u8 pad[0x18];
} ResSet208;

typedef struct {
    void *img;
    u8 pad[0xC];
} ResSlot208;

typedef struct {
    ResSet208 set[2];
    u8 pad48[0xC];
    ResSlot208 slot[30];
} Res208;

typedef struct {
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
    s16 s;
    s16 t;
} Spr208;

FormationPanelView *D_801CFA70 = 0;
static Spr208 D_801CFA74[] = {
    { 1, 1, 32, 22, 0, 0 },
    { 1, 1, 32, 18, 0, 25 },
    { 1, 4, 17, 18, 0, 44 },
    { 10, 1, 26, 14, 0, 44 },
    { 1, 4, 22, 22, 0, 62 },
    { 10, 4, 31, 23, 0, 62 },
    { 1, 1, 41, 19, 0, 81 },
    { 1, 1, 26, 23, 0, 105 },
};
static u32 s_801CFAD4 = 0;
static u16 D_801CFAD8[] = {
    0x0000, 0x5A05, 0x7A85, 0x4105, 0xAB89, 0xABCB, 0xA389, 0xB451,
    0x8B07, 0xB40B, 0xC4D3, 0xCCD3, 0xC517, 0x1085, 0xD623, 0xD5DB,
    0x0000, 0x10D7, 0x08DF, 0x0911, 0x1969, 0x21EB, 0x1967, 0x3A6D,
    0x1123, 0x21ED, 0x4271, 0x42B1, 0x52EF, 0x1085, 0x8433, 0x6333,
    0x0000, 0x58C5, 0x78C3, 0x4103, 0xA147, 0xA9C9, 0x9947, 0xB24F,
    0x8905, 0xB1C9, 0xC251, 0xC291, 0xBAD5, 0x1085, 0xCC21, 0xCB19,
};
static u16 D_801CFB38[] = {
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0001, 0x5209, 0x6452, 0xFFC5, 0xFFFF,
};
static u8 D_801CFB58[] = {
    0xDD, 0xDB, 0xBB, 0xBD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xBB, 0xFF, 0xBD, 0xDD, 0xDD, 0xDD, 0xDD,
    0xDB, 0xBF, 0xEE, 0xBD, 0xDD, 0xDD, 0xDD, 0xDD, 0xBB, 0xFE, 0xEB, 0xBD, 0xDD, 0xDD, 0xDD, 0xDD,
    0xBF, 0xEE, 0xBB, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xBB, 0xEE, 0xEB, 0xBD, 0xDD, 0xDD, 0xDD, 0xDD,
    0xDB, 0xBE, 0xEE, 0xBD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xBB, 0xEE, 0xBD, 0xDD, 0xDD, 0xDD, 0xDD,
    0xDD, 0xDB, 0xBB, 0xBD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD,
    0xDD, 0xDB, 0xBB, 0xBB, 0xBB, 0xDD, 0xDD, 0xDD, 0xDD, 0xBB, 0xFE, 0xCE, 0xEB, 0xDD, 0xDD, 0xDD,
    0xDB, 0xBF, 0xEC, 0xEE, 0xBB, 0xDD, 0xDD, 0xDD, 0xBB, 0xFE, 0xCE, 0xEB, 0xBD, 0xDD, 0xDD, 0xDD,
    0xBF, 0xEC, 0xEE, 0xBB, 0xDD, 0xDD, 0xDD, 0xDD, 0xBB, 0xEE, 0xCE, 0xEB, 0xBD, 0xDD, 0xDD, 0xDD,
    0xDB, 0xBE, 0xEC, 0xEE, 0xBB, 0xDD, 0xDD, 0xDD, 0xDD, 0xBB, 0xEE, 0xCE, 0xEB, 0xDD, 0xDD, 0xDD,
    0xDD, 0xDB, 0xBB, 0xBB, 0xBB, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD,
};
static CombatDrawCommand D_801CFBF8[] = {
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
    { 0xDF000000, 0x00000000 },
};
static u32 s_801CFC68[2] = { 0 };
s8 D_801CFC70 = -1;
BattleCallbacks D_801CFC74 = { 0 };
u8 D_801CFC8C[] = { 2, 1, 0, 255 };

extern u16 g_player_soldier_hp_table[];
extern u16 D_8019532C[];

void *resource_alloc(u32 bytes);
void *resource_load_decompressed(u32 handle);
void *resource_free(void *ptr);
void *battle_scene_get_cached_resource(s32 id);
u8 class_get_unit_size(int primary_class_id, int secondary_class_id);
extern int __builtin_abs(int);
int class_get_icon_index(int primary_class_id, int secondary_class_id);

#define COORD(v) ((s16)((v) << 2))
#define CLAMPED(v) (COORD(v) > 0 ? COORD(v) : 0)
#define CORNER(x, y) (COMBAT_DRAW_FIELD(CLAMPED(x), 12, 12) | COMBAT_DRAW_FIELD(CLAMPED(y), 0, 12))
#define MIN_ZERO(v) ((v) < 0 ? (v) : 0)
#define CLIP_OFFSET(v) MIN_ZERO(((int)COORD(v) * 1024) >> 7)
#define CLIP_X(v) (COORD(v) < 0 ? CLIP_OFFSET(v) : 0)

static void func_00208F90(s32 x, s32 y, u16 index) {
    Spr208 *sprite = &D_801CFA74[index];

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(sprite->x1 + x), 12, 12) |
        COMBAT_DRAW_FIELD(CLAMPED(sprite->y1 + y), 0, 12), CORNER(sprite->x0 + x, y + sprite->y0));
    COMBAT_DRAW_PAIR(0xE1000000,
        COMBAT_DRAW_FIELD((sprite->s << 5) - CLIP_X(sprite->x0 + x), 16, 16) |
        COMBAT_DRAW_FIELD((sprite->t << 5) - (((y + sprite->y0) << 2) < 0 ? CLIP_OFFSET(y + sprite->y0) : 0), 0, 16));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_00209170(void) {
    if (D_801CFA70 == 0) {
        D_801CFA70 = resource_alloc(sizeof(*D_801CFA70));
        bzero(D_801CFA70, sizeof(*D_801CFA70));
        D_801CFA70->grid_texture = resource_load_decompressed(0x1DF9F8C);
        D_801CFA70->cell_texture = resource_load_decompressed(0x1DB3672);
        D_801CFA70->hp_texture = resource_load_decompressed(0x1DC3064);
    }
}

void func_002091F4(void) {
    s32 i;
    if (D_801CFA70 == 0) {
        return;
    }
    for (i = 0; i < 2; i++) {
        resource_free(((Res208 *)D_801CFA70)->set[i].img[0]);
        resource_free(((Res208 *)D_801CFA70)->set[i].img[1]);
        resource_free(((Res208 *)D_801CFA70)->set[i].img[2]);
    }
    for (i = 0; i < sizeof(((Res208 *)0)->slot) / sizeof(ResSlot208); i++) {
        resource_free(((Res208 *)D_801CFA70)->slot[i].img);
    }
    resource_free((void *)D_801CFA70->icon_palettes[3]);
    resource_free((void *)D_801CFA70->icon_palettes[4]);
    resource_free((void *)D_801CFA70->icon_palettes[5]);
    resource_free((void *)D_801CFA70->icon_palettes[0]);
    resource_free((void *)D_801CFA70->icon_palettes[1]);
    resource_free((void *)D_801CFA70->icon_palettes[2]);
    resource_free((void *)D_801CFA70->hp_texture);
    resource_free((void *)D_801CFA70->cell_texture);
    resource_free((void *)D_801CFA70->grid_texture);
    resource_free(D_801CFA70);
    D_801CFA70 = 0;
}

void *func_0020934C(int size, int icon, int style)
{
    u32 i;
    int length;
    u8 *source;
    for (i = 0; i < 30; i++) {
        if (D_801CFA70->icon_pixels[i].variant == size &&
            D_801CFA70->icon_pixels[i].icon == icon &&
            D_801CFA70->icon_pixels[i].style == style &&
            D_801CFA70->icon_pixels[i].pixels)
            return (void *)D_801CFA70->icon_pixels[i].pixels;
    }
    switch (size) {
    case 0:
        if (style) source = battle_scene_get_cached_resource(0x1DBB2AC);
        else source = battle_scene_get_cached_resource(0x1DBEF10);
        source += icon * 0x180 + 0x400;
        length = 0x180;
        break;
    case 2:
        if (style) source = battle_scene_get_cached_resource(0x1DB47A0);
        else source = battle_scene_get_cached_resource(0x1DB7F5C);
        source += icon * 0x380 + 0x400;
        length = 0x380;
        break;
    default:
        if (style) source = battle_scene_get_cached_resource(0x1DC3320);
        else source = battle_scene_get_cached_resource(0x1DC5E6C);
        source += icon * 0x180 + 0x400;
        length = 0x180;
        break;
    }
    for (i = 0; i < 30; i++) {
        if (!D_801CFA70->icon_pixels[i].pixels)
            break;
    }
    /* Retail uses the search index directly, including 30 if every slot is full. */
    D_801CFA70->icon_pixels[i].variant = size;
    D_801CFA70->icon_pixels[i].icon = icon;
    D_801CFA70->icon_pixels[i].style = style;
    D_801CFA70->icon_pixels[i].pixels = resource_alloc(length);
    bcopy(source, (void *)D_801CFA70->icon_pixels[i].pixels, length);
    return (void *)D_801CFA70->icon_pixels[i].pixels;
}

#define SELECT_PALETTE(slot, id) { \
    if (!D_801CFA70->icon_palettes[slot]) { \
        D_801CFA70->icon_palettes[slot] = resource_alloc(0x400); \
        bcopy(battle_scene_get_cached_resource(id), (void *)D_801CFA70->icon_palettes[slot], 0x400); \
    } \
    palette = D_801CFA70->icon_palettes[slot]; \
}

void *func_002094F8(int size, int variant, int style)
{
    const u8 *palette;
    switch (size) {
    case 0:
        if (variant) SELECT_PALETTE(3, 0x1DBB2AC)
        else SELECT_PALETTE(0, 0x1DBEF10)
        break;
    case 1:
        if (variant) SELECT_PALETTE(4, 0x1DC3320)
        else SELECT_PALETTE(1, 0x1DC5E6C)
        break;
    default:
        if (variant) SELECT_PALETTE(5, 0x1DB47A0)
        else SELECT_PALETTE(2, 0x1DB7F5C)
        break;
    }
    if (!style)
        palette += 0x200;
    return (void *)palette;
}

/* Initialize formation slot flags for the selected squad. */
void func_00209774(s32 selector, void *state, s32 squad_source_index)
{
    FormationPanelView *panel = D_801CFA70;
    FormationState *formation;
    int index;
    FormationSquadView *squad = state;

    if (panel == 0) {
        return;
    }

    formation = &panel->formations[selector];
    formation->squad = state;
    formation->squad_source_index = squad_source_index;
    index = 0;
    do {
        u8 *slot = (u8 *)formation + index;

        if (index < 9) {
            slot[0x14] = 0xF;
        } else {
            slot[0x14] = 0;
        }
        index++;
    } while (index < 15);

    for (index = 0; index < 5; index++) {
        int slot_index;
        u8 member_index;
        int primary_class_id;
        int secondary_class_id;
        u8 *slot_flags;

        if (selector == 0) {
            slot_index = 8 - squad->formation_slots[index];
        } else {
            slot_index = squad->formation_slots[index];
        }

        member_index = squad->member_indices[index];
        if ((unsigned int)member_index >= 100) {
            secondary_class_id = 0;
            primary_class_id = 0;
            member_index = 0;
        } else if (formation->squad_source_index >= 30) {
            primary_class_id = g_scenario_character_records[member_index].primary_class_id;
            secondary_class_id = g_scenario_character_records[member_index].secondary_class_id;
        } else {
            primary_class_id = g_player_character_records[member_index].record.primary_class_id;
            secondary_class_id = g_player_character_records[member_index].record.secondary_class_id;
        }

        if (member_index == 0 || class_get_unit_size(primary_class_id, secondary_class_id) != 2) {
            continue;
        }

        slot_flags = (u8 *)formation + slot_index;
        slot_flags[0x14] = 0xF;
        if (slot_index < 6) {
            slot_flags[0x1D] |= 3;
            switch (slot_index % 3) {
            case 0:
                slot_flags[0x1E] |= 1;
                slot_flags[0x15] |= 5;
                break;
            case 1:
                slot_flags[0x1E] |= 1;
                slot_flags[0x1C] |= 2;
                slot_flags[0x13] |= 0xA;
                slot_flags[0x15] |= 5;
                break;
            case 2:
                slot_flags[0x1C] |= 2;
                slot_flags[0x13] |= 0xA;
                break;
            }
        }

        if (slot_index >= 3) {
            u8 *upper_slot_flags = (u8 *)formation + slot_index;

            upper_slot_flags[0x11] &= 3;
            switch (slot_index % 3) {
            case 0:
                upper_slot_flags[0x12] &= 0xB;
                break;
            case 1: {
                u8 right_slot = upper_slot_flags[0x12] & 0xB;
                u8 left_slot = upper_slot_flags[0x10] & 7;

                upper_slot_flags[0x12] = right_slot;
                upper_slot_flags[0x10] = left_slot;
                break;
            }
            case 2:
                upper_slot_flags[0x10] &= 7;
                break;
            }
        }
    }
}

static void func_00209A74(s32 x, s32 y, s32 current, s32 maximum) {
    s32 frame;
    if (current == maximum) {
        frame = 0;
    } else if (current == 0) {
        frame = 11;
    } else {
        frame = 9 - current / (maximum / 10);
        frame = (frame < 0) ? 0 : frame + 1;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(x + 18), 12, 12) |
        COMBAT_DRAW_FIELD(CLAMPED(y + 8), 0, 12), CORNER(x, y + 1));
    COMBAT_DRAW_PAIR(0xE1000000,
        COMBAT_DRAW_FIELD(((frame / 6) * 640 | 0x20) - CLIP_X(x), 16, 16) |
        COMBAT_DRAW_FIELD(((frame % 6) << 8 | 0x20) - (((y + 1) << 2) < 0 ? CLIP_OFFSET(y + 1) : 0), 0, 16));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static void func_00209CAC(int left, int y, int number, int digits)
{
    int suppress = 0;
    int magnitude;
    int index, digit, x;
    magnitude = __builtin_abs(number);
    if (digits == 0) {
        if (magnitude < 10) digits = 1;
        else if (magnitude < 100) digits = 2;
        else digits = 3;
    } else if (digits < 0) {
        digits = -digits;
        suppress = 1;
    }
    number = magnitude;
    x = left + (digits - 1) * 6;
    for (index = 0; index < digits; index++) {
        digit = number % 10;
        if (((!suppress) | (number != 0)) || index == 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(x + 6), 12, 12)) | COMBAT_DRAW_FIELD(CLAMPED(y + 7), 0, 12), CORNER(x, y));
            COMBAT_DRAW_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD(((digit / 4) * 256 + 0x520) -
                    (COORD(x) < 0 ? CLIP_OFFSET(x) : 0), 16, 16) |
                COMBAT_DRAW_FIELD((((digit & 3) * 256) | 0x20) -
                    (y * 4 < 0 ? CLIP_OFFSET(y) : 0), 0, 16));
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        number /= 10;
        x -= 6;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

#define FIRST_AT(base, offset) (((CombatDrawCommand *)(base))[(offset) / 8].first)
#define SECOND_AT(base, offset) (((CombatDrawCommand *)(base))[(offset) / 8].second)
#define FIRST_ORDERED_AT(base, offset) (((volatile CombatDrawCommand *)(base))[(offset) / 8].first)
#define SECOND_ORDERED_AT(base, offset) (((volatile CombatDrawCommand *)(base))[(offset) / 8].second)
#define STRIP_COMMAND(commands, index, first_word, second_word) { \
    gTitleCardDisplayListCursor = (commands) + (index) + 1; \
    (commands)[index].first = (first_word); \
    (commands)[index].second = (second_word); \
}
#define FINISH_ICON_RECTANGLE() do { \
    if ((s32)((u32)icon_top << 2) < 0) { \
        s32 icon_t_offset = (s32)((u32)icon_top << 0x12) >> 0xD; \
        s32 clipped_t = icon_t_offset < 1 ? icon_t_offset : 0; \
        icon_texture_origin->second = icon_texture_word | ((u32)-clipped_t & 0xFFFF); \
    } \
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
} while (0)

/* Draw the two squads' formation grids, member icons and optional HP overlays. */
void func_00209F74(s32 first_x, s32 first_y, s32 second_x, s32 second_y, s32 show_hp) {
    FormationState *formation;
    FormationSquadView *squad;
    s32 lead_hp_x;
    s32 lead_hp_y;
    s32 side;
    s32 palette_tile_command;
    u8 squad_style_byte;
    u32 grid_palette_address;
    u32 grid_pixel_address;
    s16 middle_strip_fixed_x;
    s16 lower_strip_fixed_x;
    s16 soldier_icon_fixed_x;
    s16 large_icon_fixed_x;
    s16 regular_icon_fixed_x;
    s16 lead_marker_fixed_x;
    s16 upper_strip_fixed_x;
    s32 cell_column;
    s32 cell_column_quotient;
    s32 cell_layer;
    u32 cell_palette_stride;
    u32 cell_palette_index;
    s32 icon_layer_slot;
    s32 icon_row;
    s32 hp_row;
    s32 cell_layer_slot;
    s32 cell_row;
    s32 icon_layer_displacement;
    s32 icon_index;
    s32 hp_layer_displacement;
    s32 cell_layer_displacement;
    s32 icon_column;
    s32 hp_column;
    s32 hp_column_quotient;
    s32 hp_layer;
    s32 cell_x;
    s32 cell_y;
    s32 cell_column_y;
    s32 icon_layer;
    s32 soldier_icon_pixels;
    s32 large_icon_pixels;
    s32 regular_icon_pixels;
    s32 displayed_hp;
    s32 hp_y;
    u8 unit_size;
    s32 hp_x;
    s32 icon_y;
    s32 icon_x;
    s32 lower_strip_t_offset;
    s32 soldier_icon_id;
    s32 soldier_icon_palette;
    s32 soldier_icon_right;
    s32 soldier_icon_top;
    s32 large_icon_palette;
    s32 large_icon_right;
    s32 large_icon_left;
    s32 large_icon_top;
    s32 regular_icon_palette;
    s32 regular_icon_right;
    s32 regular_icon_top;
    s32 upper_strip_right;
    s32 lead_marker_right;
    s32 lead_marker_bottom;
    s32 lead_marker_t_offset;
    s32 upper_strip_bottom;
    s32 upper_strip_t_offset;
    s32 middle_strip_right;
    s32 middle_strip_bottom;
    s32 middle_strip_t_offset;
    s32 lower_strip_right;
    s32 lower_strip_bottom;
    s32 icon_size_case;
    s32 large_icon_s_offset;
    s32 regular_icon_s_offset;
    s32 lead_marker_s_offset;
    s32 upper_strip_s_offset;
    s32 middle_strip_s_offset;
    s32 lower_strip_s_offset;
    s32 soldier_icon_s_offset;
    s32 upper_strip_texture_word;
    s32 middle_strip_texture_word;
    s32 lower_strip_texture_word;
    s32 icon_texture_word;
    s32 lead_marker_texture_word;
    s32 grid_y;
    s32 secondary_class;
    s32 grid_x;
    s32 primary_class;
    s32 hp_origin_y;
    s32 slot_index;
    u16 draw_hp;
    s32 class_override_key;
    u32 override_class;
    s32 soldier_has_hp;
    s32 icon_top;
    s32 hp;
    s32 max_hp;
    u32 icon_member_index;
    u32 icon_variant;
    const u16 *scenario_hp_pool;
    u32 hp_member_index;
    u16 hp_member;
    u8 icon_member;
    u8 related_class;
    u8 cell_flags;
    s32 icon_formation_slot;
    s32 hp_formation_slot;
    u8 primary_class_byte;
    CombatDrawCommand *second_strip_commands;
    CombatDrawCommand *third_strip_commands;
    CombatDrawCommand *first_strip_texture_origin;
    CombatDrawCommand *second_strip_texture_origin;
    CombatDrawCommand *third_strip_texture_origin;
    CombatDrawCommand *lead_marker_texture_origin;
    CombatDrawCommand *first_strip_commands;
    FormationPanelView *formations;
    FormationSquadView *side_squad;
    FormationState *side_formation;
    CombatDrawCommand *opening_commands;
    CombatDrawCommand *icon_sync_command;
    CombatDrawCommand *lead_marker_finish_commands;
    CombatDrawCommand *hp_texture_disable_commands;
    CombatDrawCommand *cell_texture_commands;
    CombatDrawCommand *grid_texture_disable_commands;
    CombatDrawCommand *icon_texture_origin;

    lead_hp_x = 0;
    lead_hp_y = 0;
    if (D_801CFA70 != 0) {
        opening_commands = gTitleCardDisplayListCursor;
        palette_tile_command = 0xF5000100;
        side = 0;
        gTitleCardDisplayListCursor = opening_commands + 1;
        FIRST_AT(opening_commands, 0x0) = 0xDE000000;
        SECOND_AT(opening_commands, 0x4) = (u32)D_801CFBF8;
        for (; side < 2; side++) {
            u32 style;
            FormationPanelView *middle_formations;
            const u8 *middle_pixels;
            FormationPanelView *lower_formations;
            const u8 *lower_pixels;
            FormationPanelView *cell_formations;
            u32 cell_texture_address;
            u32 cell_tile_extent;
            u32 middle_right_field;
            u32 middle_bottom_field;
            formations = D_801CFA70;
            first_strip_commands = gTitleCardDisplayListCursor;
            side_formation = &formations->formations[side];
            formation = side_formation;
            side_squad = side_formation->squad;
            squad = side_squad;
            squad_style_byte = squad->style;
            FIRST_AT(first_strip_commands, 0x0) = 0xD7000002;
            SECOND_AT(first_strip_commands, 0x4) = 0x80008000;
            FIRST_AT(first_strip_commands, 0x8) = 0xFD100000;
            /* KMC barrier: preserves register/branch codegen. */
            do {
                grid_palette_address = (u32)formations->grid_texture;
            } while (0);
            grid_x = first_x;
            FIRST_AT(first_strip_commands, 0x10) = 0xE8000000;
            SECOND_AT(first_strip_commands, 0x14) = 0;
            gTitleCardDisplayListCursor = first_strip_commands + 1;
            gTitleCardDisplayListCursor = first_strip_commands + 2;
            gTitleCardDisplayListCursor = first_strip_commands + 3;
            STRIP_COMMAND(first_strip_commands, 3, palette_tile_command, 0x07000000);
            gTitleCardDisplayListCursor = first_strip_commands + 5;
            gTitleCardDisplayListCursor = first_strip_commands + 6;
            SECOND_ORDERED_AT(first_strip_commands, 0x24) = 0;
            SECOND_ORDERED_AT(first_strip_commands, 0x2C) = 0x073FC000;
            g_display_list_cursor = first_strip_commands + 7;
            FIRST_ORDERED_AT(first_strip_commands, 0x30) = 0xE7000000;
            SECOND_ORDERED_AT(first_strip_commands, 0x34) = 0;
            /* KMC barrier: preserves display-list store scheduling. */
            do {
                FIRST_AT(first_strip_commands, 0x20) = 0xE6000000;
            } while (0);
            FIRST_AT(first_strip_commands, 0x28) = 0xF0000000;
            style = squad_style_byte >> 7;
            SECOND_AT(first_strip_commands, 0xC) = (s32) (grid_palette_address + (style << 8));
            if (side != 0) {
                grid_x = second_x;
            }
            grid_y = first_y;
            if (side != 0) {
                grid_y = second_y;
            }
            {
                CombatDrawCommand *image = g_display_list_cursor++;
                image->first = 0xFD500000;
                grid_pixel_address = (u32)formations->grid_texture;
            }
            COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073EF0AB);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5481800, 0);
            COMBAT_DRAW_PAIR(0xF2000000, 0x17C050);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            {
                u32 right_field;
                u32 bottom_field;
                u32 top_left;
                CombatDrawCommand *rectangle;

                upper_strip_right = grid_x + 0x60;
                right_field = (upper_strip_right * 4 &
                    ((s32) ~(s16)(upper_strip_right * 4) >> 31) & 0xFFC) << 12;
                upper_strip_bottom = grid_y + 0x15;
                bottom_field = (upper_strip_bottom * 4 & ((s32) ~(s16)(upper_strip_bottom * 4) >> 31) & 0xFFC) | 0xE4000000U;
                rectangle = g_display_list_cursor++;
                rectangle->first = right_field | (bottom_field & 0xFF000FFFU);

                upper_strip_fixed_x = grid_x * 4;
                top_left = ((grid_x * 4 & ((s32) ~upper_strip_fixed_x >> 31) & 0xFFC) << 12) |
                    (grid_y * 4 & ((s32) ~(s16) (grid_y * 4) >> 31) & 0xFFC);
                rectangle->second = top_left;
                first_strip_texture_origin = g_display_list_cursor++;
                first_strip_texture_origin->first = 0xE1000000;
            }

            first_strip_commands[7].second = grid_pixel_address + 0x300;
            if (upper_strip_fixed_x < 0) {
                upper_strip_s_offset = upper_strip_fixed_x * 8;
                upper_strip_texture_word = (0 - (upper_strip_s_offset & (0 - (upper_strip_s_offset < 1)))) << 0x10;
            } else {
                upper_strip_texture_word = 0;
            }
            first_strip_texture_origin->second = upper_strip_texture_word;
            if ((s32)((u32)grid_y << 2) < 0) {
                upper_strip_t_offset = (s32)((u32)grid_y << 0x12) >> 0xD;
                first_strip_texture_origin->second = (s32) (upper_strip_texture_word | ((0 - (upper_strip_t_offset & (0 - (upper_strip_t_offset < 1)))) & 0xFFFF));
            }
            second_strip_commands = g_display_list_cursor;
            middle_formations = D_801CFA70;
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            grid_y += 0x15;
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            FIRST_AT(second_strip_commands, 0x10) = 0xFD500000;
            middle_pixels = middle_formations->grid_texture;
            {
                CombatDrawCommand *image = g_display_list_cursor++;
                image->second = (u32)(middle_pixels + 0xAE0);
            }
            COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073EF0AB);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5481800, 0);
            COMBAT_DRAW_PAIR(0xF2000000, 0x17C050);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            middle_strip_right = grid_x + 0x60;
            middle_right_field = (middle_strip_right * 4 & ((s32) ~(s16)(middle_strip_right * 4) >> 31) & 0xFFC) << 12;
            middle_strip_bottom = grid_y + 0x15;
            middle_bottom_field = (middle_strip_bottom * 4 & ((s32) ~(s16)(middle_strip_bottom * 4) >> 31) & 0xFFC) | 0xE4000000U;
            {
                u32 top_left;
                CombatDrawCommand *rectangle = g_display_list_cursor++;

                rectangle->first = middle_right_field | (middle_bottom_field & 0xFF000FFFU);

                middle_strip_fixed_x = grid_x * 4;
                top_left = (s32) ((((grid_x * 4) & ((s32) ~middle_strip_fixed_x >> 0x1F) & 0xFFC) << 0xC) | ((grid_y * 4) & ((s32) ~(s16) (grid_y * 4) >> 0x1F) & 0xFFC));
                rectangle->second = top_left;
                second_strip_texture_origin = g_display_list_cursor++;
                second_strip_texture_origin->first = 0xE1000000;
            }
            if (middle_strip_fixed_x < 0) {
                middle_strip_s_offset = middle_strip_fixed_x * 8;
                middle_strip_texture_word = (0 - (middle_strip_s_offset & (0 - (middle_strip_s_offset < 1)))) << 0x10;
            } else {
                middle_strip_texture_word = 0;
            }
            SECOND_AT(second_strip_texture_origin, 0x4) = middle_strip_texture_word;
            if ((s32)((u32)grid_y << 2) < 0) {
                middle_strip_t_offset = (s32)((u32)grid_y << 0x12) >> 0xD;
                SECOND_AT(second_strip_texture_origin, 0x4) = (s32) (middle_strip_texture_word | ((0 - (middle_strip_t_offset & (0 - (middle_strip_t_offset < 1)))) & 0xFFFF));
            }
            third_strip_commands = g_display_list_cursor;
            lower_formations = D_801CFA70;
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            grid_y += 0x15;
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            FIRST_AT(third_strip_commands, 0x10) = 0xFD500000;
            lower_pixels = lower_formations->grid_texture;
            {
                CombatDrawCommand *image = g_display_list_cursor++;
                image->second = (u32)(lower_pixels + 0x12C0);
            }
            COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073EF0AB);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5481800, 0);
            COMBAT_DRAW_PAIR(0xF2000000, 0x17C050);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            {
                u32 rectangle_right;
                u32 rectangle_bottom;
                u32 top_left;
                CombatDrawCommand *rectangle;

                lower_strip_right = grid_x + 0x60;
                rectangle_right = (lower_strip_right * 4 & ((s32) ~(s16) (lower_strip_right * 4) >> 31) & 0xFFC) << 12;
                lower_strip_bottom = grid_y + 0x15;
                rectangle_bottom = (lower_strip_bottom * 4 & ((s32) ~(s16)(lower_strip_bottom * 4) >> 31) & 0xFFC) | 0xE4000000U;
                rectangle = g_display_list_cursor++;
                rectangle->first = rectangle_right | (rectangle_bottom & 0xFF000FFFU);

                lower_strip_fixed_x = grid_x * 4;
                top_left = (s32) ((((grid_x * 4) & ((s32) ~lower_strip_fixed_x >> 0x1F) & 0xFFC) << 0xC) | ((grid_y * 4) & ((s32) ~(s16) (grid_y * 4) >> 0x1F) & 0xFFC));
                rectangle->second = top_left;
                third_strip_texture_origin = g_display_list_cursor++;
                third_strip_texture_origin->first = 0xE1000000;
            }
            if (lower_strip_fixed_x < 0) {
                lower_strip_s_offset = lower_strip_fixed_x * 8;
                lower_strip_texture_word = (0 - (lower_strip_s_offset & (0 - (lower_strip_s_offset < 1)))) << 0x10;
            } else {
                lower_strip_texture_word = 0;
            }
            SECOND_AT(third_strip_texture_origin, 0x4) = lower_strip_texture_word;
            if ((s32)((u32)grid_y << 2) < 0) {
                lower_strip_t_offset = (s32)((u32)grid_y << 0x12) >> 0xD;
                SECOND_AT(third_strip_texture_origin, 0x4) = (s32) (lower_strip_texture_word | ((0 - (lower_strip_t_offset & (0 - (lower_strip_t_offset < 1)))) & 0xFFFF));
            }
            cell_tile_extent = 0x70000;
            cell_texture_commands = g_display_list_cursor;
            cell_formations = D_801CFA70;
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            FIRST_AT(cell_texture_commands, 0x10) = 0xFD500000;
            cell_texture_address = (u32)cell_formations->cell_texture;
            {
                CombatDrawCommand *image = g_display_list_cursor++;
                image->second = cell_texture_address;
            }
            COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5400400, 0);
            cell_tile_extent |= 0xC1FC;
            grid_x += 0x24;
            grid_y -= 0x20;
            COMBAT_DRAW_PAIR(0xF2000000, cell_tile_extent);
            slot_index = 0;
            for (; slot_index < 15; slot_index++) {
                if ((u32)(slot_index - 6) < 3U) {
                    continue;
                }
                {
                    cell_palette_stride = (style << 4) + 0x10;
                    cell_palette_index = slot_index & 1;
                    cell_column_quotient = slot_index / 3;
                    cell_layer = slot_index / 9;
                    COMBAT_DRAW_PAIR(0xFD100000, (u32)&D_801CFAD8[cell_palette_index * cell_palette_stride]);
                    COMBAT_DRAW_PAIR(0xE8000000, 0);
                    COMBAT_DRAW_PAIR(palette_tile_command, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                }
                cell_column = slot_index - (cell_column_quotient * 3);
                cell_layer_slot = slot_index - (cell_layer * 9);
                {
                    s32 after_column = grid_x - cell_column * 0x13;
                    s32 after_row;
                    cell_row = cell_layer_slot / 3;
                    after_row = after_column + cell_row * 0xA;
                    cell_layer_displacement = cell_layer * 0xA;
                    cell_x = after_row + cell_layer_displacement;
                }
                {
                    cell_column_y = (cell_column * 6) - 0xC;
                }
                cell_y = grid_y + cell_column_y + (cell_row * 0xF) + cell_layer_displacement;
                cell_flags = formation->slot_flags[slot_index];
                switch (cell_flags) {
                case 15: func_00208F90(cell_x, cell_y, 0); continue;
                case 11: func_00208F90(cell_x, cell_y, 7); continue;
                case 10: func_00208F90(cell_x, cell_y, 4); continue;
                case 7:  func_00208F90(cell_x, cell_y, 6); continue;
                case 5:  func_00208F90(cell_x, cell_y, 5); continue;
                case 3:  func_00208F90(cell_x, cell_y, 1); continue;
                case 2:  func_00208F90(cell_x, cell_y, 2); continue;
                case 1:  func_00208F90(cell_x, cell_y, 3); continue;
                }
            }
            grid_texture_disable_commands = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = grid_texture_disable_commands + 1;
            FIRST_AT(grid_texture_disable_commands, 0x0) = 0xD7000000;
            SECOND_AT(grid_texture_disable_commands, 0x4) = 0x80008000;
            slot_index = 0;
            for (; slot_index < 5; slot_index++) {
                icon_member = squad->member_indices[slot_index];
                if (icon_member == 0) {
                    continue;
                }
                if (side == 0) {
                    icon_formation_slot = 8 - squad->formation_slots[slot_index];
                } else {
                    icon_formation_slot = squad->formation_slots[slot_index];
                }
                if (side == 0) {
                    icon_x = first_x + 0x2C;
                } else {
                    icon_x = second_x + 0x2C;
                }
                if (side == 0) {
                    icon_y = first_y + 0xC;
                } else {
                    icon_y = second_y + 0xC;
                }
                {
                    s32 column_quotient;
                    column_quotient = icon_formation_slot / 3;
                    icon_layer = icon_formation_slot / 9;
                    icon_column = icon_formation_slot - column_quotient * 3;
                }
                icon_layer_slot = icon_formation_slot - icon_layer * 9;
                {
                    s32 x_after_column = icon_x - icon_column * 0x13;
                    s32 after_row;
                    icon_row = icon_layer_slot / 3;
                    after_row = x_after_column + icon_row * 0xA;
                    icon_layer_displacement = icon_layer * 0xA;
                    icon_x = after_row + icon_layer_displacement;
                }
                icon_y = icon_y + (icon_column * 6) + (icon_row * 0xF) + icon_layer_displacement;
                icon_member_index = icon_member & 0xFF;
                if (icon_member_index >= 0x64U) {
                    u8 soldier_icon_id_byte;

                    if (formation->squad_source_index >= 0x1E) {
                        soldier_icon_id_byte = func_00040FF4(1, icon_member_index);
                    } else {
                        soldier_icon_id_byte = func_00040FF4(0, icon_member_index);
                    }
                    soldier_icon_id = soldier_icon_id_byte & 0xFF;
                    if (soldier_icon_id != 0) {
                        CombatDrawCommand *soldier_texture_origin;
                        soldier_icon_pixels = (u32)func_0020934C(0U, soldier_icon_id - 1, style);
                        soldier_icon_palette = (u32)func_002094F8(0U, style, style);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        COMBAT_DRAW_PAIR(0xFD100000, soldier_icon_palette);
                        COMBAT_DRAW_PAIR(0xE8000000, 0);
                        COMBAT_DRAW_PAIR(palette_tile_command, 0x07000000);
                        COMBAT_DRAW_PAIR(0xE6000000, 0);
                        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
                        COMBAT_DRAW_PAIR(0xFD500000, soldier_icon_pixels);
                        COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
                        COMBAT_DRAW_PAIR(0xE6000000, 0);
                        COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        COMBAT_DRAW_PAIR(0xF5480400, 0x80200);
                        COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        {
                            CombatDrawCommand *rectangle;
                            u32 top_left;
                            u32 left_word;
                            s32 unwrapped_left;
                            s32 wrapped_left;

                            soldier_icon_right = icon_x + 0x10;
                            {
                                u32 right_field = ((soldier_icon_right * 4) & ((s32) ~(s16)(soldier_icon_right * 4) >> 31) & 0xFFC) << 12;
                                u32 bottom_field = ((icon_y * 4) & ((s32) ~(s16)(icon_y * 4) >> 31) & 0xFFC) | 0xE4000000U;
                                rectangle = g_display_list_cursor++;
                                rectangle->first = right_field | (bottom_field & 0xFF000FFFU);
                            }

                            unwrapped_left = icon_x * 4;
                            wrapped_left = (s32)((u32)icon_x << 18);
                            soldier_icon_fixed_x = wrapped_left >> 16;
                            left_word = ((unwrapped_left & ((s32) ~soldier_icon_fixed_x >> 0x1F) & 0xFFC) << 0xC);
                            soldier_icon_top = icon_y - 0x18;
                            top_left = left_word | ((soldier_icon_top * 4) & ((s32) ~(s16) (soldier_icon_top * 4) >> 0x1F) & 0xFFC);
                            rectangle->second = top_left;
                            soldier_texture_origin = g_display_list_cursor++;
                            soldier_texture_origin->first = 0xE1000000;
                        }
                        if (soldier_icon_fixed_x < 0) {
                            soldier_icon_s_offset = soldier_icon_fixed_x * 8;
                            icon_texture_word = (0 - (soldier_icon_s_offset & (0 - (soldier_icon_s_offset < 1)))) << 0x10;
                        } else {
                            icon_texture_word = 0;
                        }
                        SECOND_AT(soldier_texture_origin, 0x4) = icon_texture_word;
                        icon_top = icon_y - 0x18;
                        if ((s32)((u32)icon_top << 2) < 0) {
                            s32 icon_t_offset = (s32)((u32)icon_top << 0x12) >> 0xD;
                            s32 clipped_t = icon_t_offset < 1 ? icon_t_offset : 0;
                            soldier_texture_origin->second = icon_texture_word | ((u32)-clipped_t & 0xFFFF);
                        }
                        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                    }
                    continue;
                }
                {
                    /* Keep the member index live for the primary lookup while this value is reused. */
                    u32 member_or_secondary_class = icon_member_index;

                    if (formation->squad_source_index >= 0x1E) {
                        primary_class_byte = g_scenario_character_records[icon_member_index].primary_class_id;
                        member_or_secondary_class = g_scenario_character_records[member_or_secondary_class].secondary_class_id;
                        class_override_key = primary_class_byte ^ 0x5D;
                    } else {
                        primary_class_byte = g_player_character_records[icon_member_index].record.primary_class_id;
                        member_or_secondary_class = g_player_character_records[member_or_secondary_class].record.secondary_class_id;
                        class_override_key = primary_class_byte ^ 0x5D;
                    }
                    primary_class = primary_class_byte & 0xFF;
                    {
                        u32 is_override_class = class_override_key == 0;

                        override_class = style;
                        override_class &= is_override_class;
                    }
                    if (override_class) {
                        member_or_secondary_class = 0x72;
                        primary_class_byte = 0x72;
                    }
                    primary_class = primary_class_byte & 0xFF;
                    unit_size = class_get_unit_size(primary_class, (u8)member_or_secondary_class);
                    icon_index = class_get_icon_index(primary_class,
                                              secondary_class = (u8)member_or_secondary_class);
                }
                related_class = g_class_records[primary_class].related_class_id;
                if ((related_class != 0) && (related_class == secondary_class)) {
                    secondary_class = primary_class;
                }
                {
                    u8 icon_variant_byte;
                    CombatDrawCommand *next_icon_command;
                    /* KMC barrier: prevents display-list cursor load hoisting ahead of table read. */
                    do {
                        icon_variant_byte = g_class_sprite_table[secondary_class].flags;
                        icon_sync_command = gTitleCardDisplayListCursor;
                        icon_variant = icon_variant_byte >> 7;
                        next_icon_command = icon_sync_command + 1;
                    } while (0);
                    FIRST_AT(icon_sync_command, 0x0) = 0xE7000000;
                    SECOND_AT(icon_sync_command, 0x4) = 0;
                    icon_size_case = unit_size & 0xFF;
                    gTitleCardDisplayListCursor = next_icon_command;
                }
                switch (icon_size_case) {
                case 1: {
                    CombatDrawCommand *regular_texture_origin;
                    regular_icon_pixels = (u32)func_0020934C(icon_variant, icon_index & 0xFF, style);
                    regular_icon_palette = (u32)func_002094F8(icon_variant, style, style);
                    COMBAT_DRAW_PAIR(0xFD100000, regular_icon_palette);
                    COMBAT_DRAW_PAIR(0xE8000000, 0);
                    COMBAT_DRAW_PAIR(palette_tile_command, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xFD500000, regular_icon_pixels);
                    COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xF5480400, 0x80200);
                    COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    {
                        CombatDrawCommand *rectangle;
                        u32 right_field;
                        u32 bottom_field;
                        u32 top_left;
                        u32 left_word;
                        s32 unwrapped_left;
                        s32 wrapped_left;

                        regular_icon_right = icon_x + 0x10;
                        right_field = ((regular_icon_right * 4) & ((s32) ~(s16)(regular_icon_right * 4) >> 31) & 0xFFC) << 12;
                        bottom_field = ((icon_y * 4) & ((s32) ~(s16)(icon_y * 4) >> 31) & 0xFFC) | 0xE4000000U;
                        rectangle = g_display_list_cursor++;
                        rectangle->first = right_field | (bottom_field & 0xFF000FFFU);
                        unwrapped_left = icon_x * 4;
                        wrapped_left = (s32)((u32)icon_x << 18);
                        regular_icon_fixed_x = wrapped_left >> 16;
                        left_word = ((unwrapped_left & ((s32) ~regular_icon_fixed_x >> 31) & 0xFFC) << 12);
                        regular_icon_top = icon_y - 0x18;
                        top_left = left_word |
                            ((regular_icon_top * 4) & ((s32) ~(s16)(regular_icon_top * 4) >> 31) & 0xFFC);
                        rectangle->second = top_left;
                        regular_texture_origin = g_display_list_cursor++;
                        regular_texture_origin->first = 0xE1000000;
                    }
                    if (regular_icon_fixed_x < 0) {
                        regular_icon_s_offset = regular_icon_fixed_x * 8;
                        icon_texture_word = (0 - (regular_icon_s_offset & (0 - (regular_icon_s_offset < 1)))) << 0x10;
                    } else {
                        icon_texture_word = 0;
                    }
                    SECOND_AT(regular_texture_origin, 0x4) = icon_texture_word;
                    icon_top = icon_y - 0x18;
                    if ((s32)((u32)icon_top << 2) < 0) {
                        s32 icon_t_offset = (s32)((u32)icon_top << 0x12) >> 0xD;
                        s32 clipped_t = icon_t_offset < 1 ? icon_t_offset : 0;
                        regular_texture_origin->second = icon_texture_word | ((u32)-clipped_t & 0xFFFF);
                    }
                    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    continue;
                }
                case 2: {
                    s32 fixed_bottom;
                    CombatDrawCommand *large_texture_origin;

                    large_icon_pixels = (u32)func_0020934C(2U, icon_index & 0xFF, style);
                    large_icon_palette = (u32)func_002094F8(2U, style, style);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xFD100000, large_icon_palette);
                    COMBAT_DRAW_PAIR(0xE8000000, 0);
                    COMBAT_DRAW_PAIR(palette_tile_command, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xFD500000, large_icon_pixels);
                    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, 0x071BF200);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xF5480800, 0);
                    COMBAT_DRAW_PAIR(0xF2000000, 0x7C06C);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    {
                        CombatDrawCommand *rectangle;
                        u32 right_field;
                        u32 bottom_field;
                        u32 top_left;
                        u32 left_fixed;
                        u32 left_word;
                        s32 left_wrapped;

                        large_icon_right = icon_x + 0x18;
                        right_field = (large_icon_right * 4 & ((s32) ~(s16)(large_icon_right * 4) >> 31) & 0xFFC) << 12;
                        fixed_bottom = (s32)((u32)icon_y << 2);
                        bottom_field = (fixed_bottom & ((s32) ~(s16)fixed_bottom >> 31) & 0xFFC) | 0xE4000000;
                        rectangle = g_display_list_cursor++;
                        rectangle->first = right_field | bottom_field;

                        large_icon_left = icon_x - 8;
                        left_fixed = (u32)large_icon_left << 2;
                        left_wrapped = (s32)((u32)large_icon_left << 18);
                        large_icon_fixed_x = left_wrapped >> 16;
                        left_word = (left_fixed & ((s32) ~large_icon_fixed_x >> 31) & 0xFFC) << 12;
                        large_icon_top = icon_y - 0x1C;
                        top_left = left_word | (large_icon_top * 4 & ((s32) ~(s16)(large_icon_top * 4) >> 31) & 0xFFC);
                        rectangle->second = top_left;
                        large_texture_origin = g_display_list_cursor++;
                        large_texture_origin->first = 0xE1000000;
                    }
                    if (large_icon_fixed_x < 0) {
                        large_icon_s_offset = large_icon_fixed_x * 8;
                        icon_texture_word = (0 - (large_icon_s_offset & (0 - (large_icon_s_offset < 1)))) << 0x10;
                    } else {
                        icon_texture_word = 0;
                    }
                    SECOND_AT(large_texture_origin, 0x4) = icon_texture_word;
                    icon_top = icon_y - 0x1C;
                    icon_texture_origin = large_texture_origin;
                    break;
                }
                default:
                    continue;
                }
                FINISH_ICON_RECTANGLE();
                continue;
            }
            if (show_hp != 0) {
                CombatDrawCommand *hp_setup_commands;
                FormationPanelView *hp_setup_formations;
                const u16 *army_hp_pool;
                u32 hp_palette_address;
                u32 hp_texture_address;
                u32 hp_palette_upload = 0x0703C000;
                u32 hp_load_bounds;

                hp_load_bounds = 0x073F0000;
                hp_setup_commands = g_display_list_cursor;
                hp_setup_formations = D_801CFA70;
                hp_load_bounds |= 0xF200;
                FIRST_AT(hp_setup_commands, 0x0) = 0xE7000000;
                SECOND_AT(hp_setup_commands, 0x4) = 0;
                FIRST_AT(hp_setup_commands, 0x8) = 0xFD100000;
                hp_palette_address = (u32)hp_setup_formations->hp_texture;
                FIRST_AT(hp_setup_commands, 0x10) = 0xE8000000;
                SECOND_AT(hp_setup_commands, 0x14) = 0;
                FIRST_AT(hp_setup_commands, 0x18) = palette_tile_command;
                SECOND_AT(hp_setup_commands, 0x24) = 0;
                SECOND_AT(hp_setup_commands, 0x2C) = hp_palette_upload;
                FIRST_AT(hp_setup_commands, 0x30) = 0xE7000000;
                SECOND_AT(hp_setup_commands, 0x34) = 0;
                SECOND_AT(hp_setup_commands, 0x1C) = 0x07000000;
                FIRST_AT(hp_setup_commands, 0x20) = 0xE6000000;
                FIRST_AT(hp_setup_commands, 0x28) = 0xF0000000;
                FIRST_AT(hp_setup_commands, 0x38) = 0xFD500000;
                SECOND_AT(hp_setup_commands, 0xC) = hp_palette_address;
                hp_texture_address = (u32)hp_setup_formations->hp_texture;
                gTitleCardDisplayListCursor = hp_setup_commands + 1;
                gTitleCardDisplayListCursor = hp_setup_commands + 2;
                gTitleCardDisplayListCursor = hp_setup_commands + 3;
                gTitleCardDisplayListCursor = hp_setup_commands + 4;
                gTitleCardDisplayListCursor = hp_setup_commands + 5;
                gTitleCardDisplayListCursor = hp_setup_commands + 6;
                gTitleCardDisplayListCursor = hp_setup_commands + 7;
                gTitleCardDisplayListCursor = hp_setup_commands + 8;
                gTitleCardDisplayListCursor = hp_setup_commands + 9;
                FIRST_AT(hp_setup_commands, 0x40) = 0xF5500000;
                SECOND_AT(hp_setup_commands, 0x44) = 0x07000000;
                FIRST_ORDERED_AT(hp_setup_commands, 0x48) = 0xE6000000;
                g_display_list_cursor = hp_setup_commands + 10;
                SECOND_ORDERED_AT(hp_setup_commands, 0x3C) = hp_texture_address + 0x20;
                SECOND_ORDERED_AT(hp_setup_commands, 0x4C) = 0;
                FIRST_ORDERED_AT(hp_setup_commands, 0x50) = 0xF3000000;
                SECOND_ORDERED_AT(hp_setup_commands, 0x54) = hp_load_bounds;
                FIRST_AT(hp_setup_commands, 0x58) = 0xE7000000;
                SECOND_AT(hp_setup_commands, 0x5C) = 0;
                gTitleCardDisplayListCursor = hp_setup_commands + 11;
                gTitleCardDisplayListCursor = hp_setup_commands + 12;
                gTitleCardDisplayListCursor = hp_setup_commands + 13;
                gTitleCardDisplayListCursor = hp_setup_commands + 14;
                FIRST_AT(hp_setup_commands, 0x60) = 0xF5400800;
                SECOND_AT(hp_setup_commands, 0x64) = 0;
                FIRST_AT(hp_setup_commands, 0x68) = 0xF2000000;
                SECOND_AT(hp_setup_commands, 0x6C) = 0xFC0FC;
                if (side == 0) {
                    icon_x = first_x + 0x2C;
                } else {
                    icon_x = second_x + 0x2C;
                }
                if (side == 0) {
                    hp_origin_y = first_y + 0xC;
                } else {
                    hp_origin_y = second_y + 0xC;
                }
                slot_index = 0;
                scenario_hp_pool = D_8019532C;
                army_hp_pool = g_player_soldier_hp_table;
                for (; slot_index < 5; slot_index++) {
                    hp_member = squad->member_indices[slot_index];
                    draw_hp = 1;
                    if (hp_member != 0) {
                        s32 layer_slot;
                        s32 slots_before_layer;
                        if (side == 0) {
                            hp_formation_slot = 8 - squad->formation_slots[slot_index];
                        } else {
                            hp_formation_slot = squad->formation_slots[slot_index];
                        }
                        hp_member_index = hp_member;
                        if (hp_member_index >= 0x64U) {
                            if (formation->squad_source_index >= 0x1E) {
                                hp = scenario_hp_pool[hp_member_index];
                                max_hp = scenario_hp_pool[0x63];
                                soldier_has_hp = hp != 0;
                            } else {
                                hp = army_hp_pool[hp_member_index];
                                max_hp = army_hp_pool[0x63];
                                soldier_has_hp = hp != 0;
                            }
                            draw_hp &= -soldier_has_hp;
                        } else if (formation->squad_source_index >= 0x1E) {
                            hp = g_scenario_character_records[hp_member_index].hp;
                            max_hp = g_scenario_character_records[hp_member_index].max_hp;
                        } else {
                            hp = g_player_character_records[hp_member_index].record.hp;
                            max_hp = g_player_character_records[hp_member_index].record.max_hp;
                        }
                        hp_column_quotient = hp_formation_slot / 3;
                        hp_layer = hp_formation_slot / 9;
                        hp_column = hp_formation_slot - hp_column_quotient * 3;
                        slots_before_layer = hp_layer * 9;
                        layer_slot = hp_formation_slot - slots_before_layer;
                        {
                            s32 x_after_column = icon_x - hp_column * 0x13;
                            s32 after_row;
                            hp_row = layer_slot / 3;
                            after_row = x_after_column + hp_row * 0xA;
                            hp_layer_displacement = hp_layer * 0xA;
                            hp_x = after_row + hp_layer_displacement;
                        }
                        hp_y = hp_origin_y + (hp_column * 6) + (hp_row * 0xF) + hp_layer_displacement;
                        if (slot_index == 0) {
                            lead_hp_x = hp_x + 0xC;
                            lead_hp_y = hp_y - 0x16;
                        }
                        if (draw_hp) {
                            displayed_hp = hp & 0xFFFF;
                            func_00209A74(hp_x, hp_y - 6, displayed_hp, max_hp);
                            if (displayed_hp != 0) {
                                func_00209CAC(hp_x, hp_y - 9, displayed_hp, -3);
                            }
                        }
                    }
                }
                if (squad->member_indices[0] != 0) {
                    CombatDrawCommand *rectangle;

                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801CFB38);
                    COMBAT_DRAW_PAIR(0xE8000000, 0);
                    COMBAT_DRAW_PAIR(palette_tile_command, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_801CFB58);
                    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, 0x0704F800);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xF5400200, 0);
                    COMBAT_DRAW_PAIR(0xF2000000, 0x3C04C);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    {
                        u32 right_field;
                        u32 bottom_field;
                        u32 top_left;
                        s32 left;

                        lead_marker_right = lead_hp_x + 0xA;
                        right_field = (lead_marker_right * 4 &
                            ((s32) ~(s16)(lead_marker_right * 4) >> 31) & 0xFFC) << 12;
                        lead_marker_bottom = lead_hp_y + 9;
                        /* KMC barrier: preserves left-X reload and register allocation before cursor advance. */
                        do {
                            s32 fixed_bottom = lead_marker_bottom * 4;
                            bottom_field = fixed_bottom & ((s32) ~(s16)fixed_bottom >> 31) & 0xFFC;
                            bottom_field |= 0xE4000000;
                            rectangle = g_display_list_cursor;
                            rectangle->first = right_field | bottom_field;
                            left = lead_hp_x;
                            gTitleCardDisplayListCursor = rectangle + 1;
                            lead_marker_fixed_x = (s16)(left * 4);
                        } while (0);
                        top_left = ((left * 4 & ((s32) ~lead_marker_fixed_x >> 31) & 0xFFC) << 12);
                        {
                            s32 fixed_top = lead_hp_y * 4;
                            top_left |= fixed_top & ((s32) ~(s16)fixed_top >> 31) & 0xFFC;
                        }
                        lead_marker_texture_origin = rectangle + 1;
                        g_display_list_cursor = rectangle + 2;
                        rectangle->second = top_left;
                        lead_marker_texture_origin->first = 0xE1000000;
                    }
                    if (lead_marker_fixed_x < 0) {
                        lead_marker_s_offset = lead_marker_fixed_x * 8;
                        lead_marker_texture_word = (0 - (lead_marker_s_offset & (0 - (lead_marker_s_offset < 1)))) << 0x10;
                    } else {
                        lead_marker_texture_word = 0;
                    }
                    SECOND_AT(lead_marker_texture_origin, 0x4) = lead_marker_texture_word;
                    if ((s32)((u32)lead_hp_y << 2) < 0) {
                        lead_marker_t_offset = (s32)((u32)lead_hp_y << 0x12) >> 0xD;
                        SECOND_AT(lead_marker_texture_origin, 0x4) = (s32) (lead_marker_texture_word | ((0 - (lead_marker_t_offset & (0 - (lead_marker_t_offset < 1)))) & 0xFFFF));
                    }
                    lead_marker_finish_commands = gTitleCardDisplayListCursor;
                    gTitleCardDisplayListCursor = lead_marker_finish_commands + 1;
                    FIRST_AT(lead_marker_finish_commands, 0x0) = 0xF1000000;
                    SECOND_AT(lead_marker_finish_commands, 0x4) = 0x04000400;
                    gTitleCardDisplayListCursor = lead_marker_finish_commands + 2;
                    FIRST_AT(lead_marker_finish_commands, 0x8) = 0xE7000000;
                    SECOND_AT(lead_marker_finish_commands, 0xC) = 0;
                }
                hp_texture_disable_commands = gTitleCardDisplayListCursor;
                gTitleCardDisplayListCursor = hp_texture_disable_commands + 1;
                FIRST_AT(hp_texture_disable_commands, 0x0) = 0xD7000000;
                SECOND_AT(hp_texture_disable_commands, 0x4) = 0x80008000;
            }
        }
    }
}

const float D_801CE8CC = 82.389f;
const float D_801CE8D0 = 41.635f;
const float D_801CE8D4 = 40.122f;
const float D_801CE8D8 = -1.5f;
const float D_801CE8DC = 0.0f;
const float D_801CE8E0 = -1.27f;
const float D_801CE8E4 = 0.1f;
const float D_801CE8E8 = 12.88f;
