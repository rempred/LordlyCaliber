/*
 * Army organization panel graphics and member combat previews. AttackPanel holds the
 * three rows being compared. EquipmentPreview reads g_army_org_workspace at 0xA4 for
 * flags, 0x1BDA for the cursor, 0x1BEE for the inventory index list and 0x1E20 for the
 * slot numbered 1 through 4. Change the formulas in army_org_equipment_stat_previews.c
 * together with these display limits. A changed number can keep the same three visible
 * digits.
 */
#include "common/types.h"
#include "game/army_org.h"
#include "game/army_org_class_panel_draw.h"
#include "game/army_org_draw_calls.h"
#include "game/army_org_formation_rows.h"
#include "game/army_org_highlight_strip.h"
#include "game/army_org_icon_texture.h"
#include "game/character_equipment_preview.h"
#include "game/combat_draw_commands.h"
#include "game/equipment_data.h"
#include "game/scenario_panel_rect.h"

typedef struct { s32 cms, cmt, mask_s, mask_t; } TileMode;

typedef struct {
    u32 c[4][4];
} Pal87;

typedef struct {
    u8 attack[8];
    u8 category[8];
    char *name[4];
    char *preview_name[4];
    u8 preview_attack[8];
    u16 equipment[4];
    s32 power[4];
    s32 preview_power[4];
} AttackPanel;

/* Unqualified views in the draw routines preserve KMC load scheduling. */
const Icon151 D_801EE888[] = {
    { 15, 7, 25, 27 }, { 14, 7, 20, 8 }, { 17, 7, 7, 27 },
    { 18, 8, 35, 8 }, { 18, 7, 0, 36 }, { 33, 8, 30, 38 },
    { 30, 10, 0, 54 }, { 7, 7, 7, 8 }, { 29, 10, 0, 44 },
    { 19, 15, 0, 0 }, { 7, 7, 31, 48 }, { 7, 7, 39, 48 },
    { 7, 7, 47, 48 }, { 10, 16, 0, 0 }, { 22, 48, 0, 0 },
    { 23, 50, 0, 0 }, { 21, 8, 0, 0 }, { 21, 8, 0, 8 },
    { 31, 39, 0, 0 }, { 15, 15, 0, 0 }, { 9, 10, 0, 0 },
    { 12, 10, 16, 0 }, { 18, 15, 0, 0 }, { 20, 15, 19, 0 },
    { 15, 15, 48, 0 }, { 7, 8, 73, 0 }, { 23, 8, 25, 0 },
    { 16, 16, 0, 0 }, { 40, 48, 0, 0 }, { 48, 46, 0, 0 },
    { 22, 8, 0, 0 }, { 33, 8, 0, 8 }, { 32, 8, 0, 8 },
    { 16, 16, 0, 0 }, { 31, 8, 0, 0 }, { 31, 8, 0, 16 },
    { 30, 8, 0, 16 }, { 12, 16, 17, 0 }, { 12, 16, 3, 0 },
    { 3, 8, 19, 0 }, { 16, 8, 32, 8 }, { 14, 8, 34, 0 },
    { 18, 8, 0, 24 }, { 17, 8, 0, 24 }, { 27, 8, 0, 0 },
    { 27, 8, 0, 0 }, { 45, 8, 0, 8 }, { 19, 8, 0, 8 },
    { 7, 8, 21, 8 }, { 34, 8, 0, 16 }, { 18, 8, 28, 0 },
    { 32, 8, 0, 32 }, { 28, 8, 0, 40 }, { 34, 8, 0, 24 },
    { 38, 8, 0, 48 }, { 24, 8, 0, 0 }, { 27, 7, 0, 56 },
    { 6, 3, 38, 13 }, { 37, 8, 0, 9 }, { 4, 4, 0, 0 },
    { 4, 4, 4, 0 }, { 16, 16, 16, 0 }, { 16, 16, 0, 0 },
    { 11, 11, 0, 0 }, { 11, 7, 53, 57 }, { 21, 7, 32, 57 },
    { 7, 8, 20, 36 }, { 7, 8, 55, 49 }, { 6, 6, 54, 9 },
    { 15, 17, 0, 14 }, { 16, 12, 16, 0 }, { 42, 8, 0, 16 },
    { 62, 16, 0, 0 }, { 47, 16, 0, 0 }, { 48, 16, 0, 0 },
    { 30, 8, 0, 8 }, { 6, 6, 14, 8 }, { 8, 8, 0, 0 },
    { 25, 8, 0, 24 }, { 9, 12, 0, 0 }, { 17, 8, 0, 8 },
    { 7, 7, 0, 0 }, { 7, 7, 8, 0 }, { 21, 8, 27, 24 },
    { 15, 15, 0, 0 }, { 32, 32, 0, 0 }, { 99, 5, 15, 0 },
    { 88, 8, 0, 0 }, { 64, 13, 0, 0 }, { 18, 22, 0, 0 },
    { 20, 7, 0, 0 }, { 16, 7, 0, 0 }, { 16, 7, 0, 8 },
    { 16, 7, 0, 16 }, { 16, 7, 0, 24 }, { 16, 7, 0, 32 },
    { 16, 7, 0, 40 }, { 16, 7, 0, 48 }, { 4, 4, 4, 61 },
    { 4, 4, 12, 61 }, { 1, 2, 0, 61 }, { 16, 9, 0, 0 },
    { 16, 24, 0, 0 }, { 16, 24, 16, 0 }, { 32, 21, 0, 24 },
    { 8, 4, 0, 0 }, { 1, 4, 0, 4 }, { 8, 4, 0, 4 },
    { 3, 3, 12, 0 }, { 5, 3, 0, 56 }, { 41, 8, 0, 24 },
    { 56, 8, 0, 16 }, { 26, 8, 0, 0 }, { 54, 8, 0, 0 },
    { 37, 8, 0, 8 }, { 16, 16, 0, 0 }, { 20, 16, 16, 0 },
    { 16, 16, 0, 0 }, { 16, 16, 16, 0 }, { 26, 27, 0, 0 },
    { 6, 27, 27, 0 }, { 60, 27, 0, 0 }, { 11, 3, 18, 0 },
    { 16, 8, 0, 0 }, { 14, 8, 16, 0 }, { 28, 8, 0, 8 },
    { 25, 8, 0, 16 }, { 22, 8, 0, 24 }, { 22, 8, 0, 32 },
    { 2, 7, 25, 24 }, { 36, 32, 13, 0 }, { 28, 28, 2, 0 },
    { 16, 24, 0, 0 }, { 9, 11, 0, 0 }, { 9, 11, 8, 0 },
    { 9, 11, 16, 0 }, { 9, 11, 24, 0 }, { 112, 13, 0, 0 },
};
static const TileMode D_801EECD8[] = {
    { 0, 0, 6, 6 }, { 2, 2, 0, 0 }, { 0, 0, 0, 0 },
    { 1, 1, 5, 5 }, { 2, 0, 4, 4 }, { 0, 0, 4, 4 },
    { 2, 0, 4, 0 }, { 2, 2, 4, 3 }, { 0, 0, 6, 3 },
    { 1, 1, 0, 0 }, { 0, 0, 5, 0 }, { 0, 2, 0, 3 },
    { 0, 0, 4, 0 },
};

extern const Pal87 D_801EF8A8;
extern u8 D_060000C0[];
extern u8 D_06000100[];
extern u8 D_06000120[];
extern u8 D_060000A0[];

extern int __builtin_abs(int number);
u16 army_org_calc_preview_physical_defense(u8, u8);
u16 army_org_calc_preview_magic_defense(u8, u8);
u8 attack_resolve_effective_category(u8 *attack, s32 primary, s32 secondary, s32 id,
                                     u8 element, u16 first, u16 second, u16 third, u16 fourth);
u16 army_org_calc_preview_dexterity_attack_power(u8 table, u8 member, u8 row);
u16 army_org_calc_preview_physical_attack_power(u8 table, u8 member, u8 row);
u16 army_org_calc_preview_magic_attack_power(u8 table, u8 member, u8 row);
s32 army_org_find_member_squad(s32 member);

static void func_0008a3e0(s32 x, s32 y, u8 *modes, s32 alpha);

/* === Panel icons and texture loads === */
/* Draw the indexed icon at its table dimensions and texture coordinates. */
void army_org_draw_panel_icon(s32 x, s32 y, s32 index)
{
    Icon151 *icon = &((Icon151 *)D_801EE888)[(u16)index];
    PANEL_RECT(x, y, x + icon->w, y + icon->h, icon->s, icon->t);
}

/* Draw up to the supplied right edge and append a pipe sync. */
void army_org_draw_panel_icon_to_right_and_sync(s32 x, s32 y, s32 right, s32 index) {
    Icon151 *icon = &((Icon151 *)D_801EE888)[(u16)index];
    PANEL_RECT(x, y, right, y + icon->h, icon->s, icon->t);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Use the icon height and texture origin with a caller supplied right edge. */
void army_org_draw_panel_icon_to_right(s32 x, s32 y, s32 right, s32 index) {
    Icon151 *icon = &((Icon151 *)D_801EE888)[(u16)index];
    PANEL_RECT(x, y, right, y + icon->h, icon->s, icon->t);
}

/* The horizontal step divides by the number of whole 16 pixel spans. */
#define STRIP_STEP(left, right) (0x400 / (((right) - (left)) / 16))
#define DRAW_STRIP(left, top, right, bottom, row) { \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(right)), 12, 12) | \
                     COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(bottom)), 0, 12), \
                     COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(left)), 12, 12) | \
                     COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(top)), 0, 12)); \
    COMBAT_DRAW_PAIR(0xE1000000, \
        COMBAT_DRAW_FIELD(-PANEL_CLIP(left, PANEL_QUARTER(left), STRIP_STEP(left, right)), 16, 16) | \
        COMBAT_DRAW_FIELD(((row) << 5) - PANEL_CLIP(top, (top) << 2, 0x400), 0, 16)); \
    COMBAT_DRAW_PAIR(0xF1000000, COMBAT_DRAW_FIELD(STRIP_STEP(left, right), 16, 16) | 0x400); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Stretch texture row zero across the clipped rectangle. */
void army_org_draw_scaled_strip_row_0(s32 x0, s32 y0, s32 x1, s32 y1) {
    DRAW_STRIP(x0, y0, x1, y1, 0);
}

/* Use the second texture row with the same horizontal scaling. */
void army_org_draw_scaled_strip_row_1(s32 x0, s32 y0, s32 x1, s32 y1) {
    DRAW_STRIP(x0, y0, x1, y1, 1);
}

#define FLAGS(tile, mode) (COMBAT_DRAW_FIELD(tile, 24, 3) | \
                           COMBAT_DRAW_FIELD((mode)->cmt, 18, 2) | COMBAT_DRAW_FIELD((mode)->mask_t, 14, 4) | \
                           COMBAT_DRAW_FIELD((mode)->cms, 8, 2) | COMBAT_DRAW_FIELD((mode)->mask_s, 4, 4))
#define MAX_ONE(v) ((v) < 1 ? 1 : (v))
#define LOAD_COUNT(w, h) ((((w) * (h) + 3) >> 2) - 1)
#define DXT(w) ((2048 + MAX_ONE((w) / 16) - 1) / MAX_ONE((w) / 16))

/* Load a 4 bit image and palette with the indexed tile masks and addressing modes. */
void army_org_load_4bit_panel_texture(void *palette, void *image, u16 width, u16 height, u16 index)
{
    TileMode *mode = &((TileMode *)D_801EECD8)[index];
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)image);
    COMBAT_DRAW_PAIR(0xF5500000, FLAGS(7, mode));
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 |
        COMBAT_DRAW_FIELD(LOAD_COUNT(width, height) < 2047 ? LOAD_COUNT(width, height) : 2047, 12, 12) |
        COMBAT_DRAW_FIELD(DXT(width), 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400000 | COMBAT_DRAW_FIELD(((width >> 1) + 7) >> 3, 9, 9), FLAGS(0, mode));
    COMBAT_DRAW_PAIR(0xF2000000,
        COMBAT_DRAW_FIELD((width - 1) * 4, 12, 12) | COMBAT_DRAW_FIELD((height - 1) * 4, 0, 12));
}

#define LOAD_COUNT_8(w, h) ((((w) * (h) + 1) >> 1) - 1)
#define DXT_8(w) ((2048 + MAX_ONE((w) / 8) - 1) / MAX_ONE((w) / 8))

/* Load an 8 bit image and palette with the fixed tile settings. */
void army_org_load_8bit_panel_texture(void *palette, void *image, u16 width, u16 height) {
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)image);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 |
        COMBAT_DRAW_FIELD(LOAD_COUNT_8(width, height) < 2047 ? LOAD_COUNT_8(width, height) : 2047, 12, 12) |
        COMBAT_DRAW_FIELD(DXT_8(width), 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480000 | COMBAT_DRAW_FIELD((width + 7) >> 3, 9, 9), 0x00080200);
    COMBAT_DRAW_PAIR(0xF2000000,
        COMBAT_DRAW_FIELD((width - 1) * 4, 12, 12) | COMBAT_DRAW_FIELD((height - 1) * 4, 0, 12));
}

/* Use workspace intensity for indices 0 to 2, then the 0x5E6 override or table RGBA. */
void army_org_set_indexed_panel_color(u8 index) {
    Pal87 colors = D_801EF8A8;
    if (index < 3) {
        CombatDrawCommand *command = g_display_list_cursor++;
        u8 intensity;
        command->first = 0xFA000000;
        intensity = g_army_org_workspace[index * 32 + 0x147];
        command->second = (intensity << 24) | (intensity << 16) | (intensity << 8) | 0xFF;
    } else if (g_army_org_workspace[0x5E6] != 0) {
        CombatDrawCommand *command = g_display_list_cursor++;
        u8 intensity;
        command->first = 0xFA000000;
        intensity = g_army_org_workspace[0x5E6];
        command->second = (intensity << 24) | (intensity << 16) | (intensity << 8) | 0xFF;
    } else {
        CombatDrawCommand *command = g_display_list_cursor++;
        command->first = 0xFA000000;
        command->second = ((u8)colors.c[index - 3][0] << 24) | ((u8)colors.c[index - 3][1] << 16) | ((u8)colors.c[index - 3][2] << 8) | (u8)colors.c[index - 3][3];
    }
}

/* Return word index from the array beginning 0x500 bytes into the window payload. */
s32 army_org_get_window_data_word(u8 *window_data, s32 index) {
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_data;
    s32 *values = window->data;
    return (values + 0x500 / sizeof(*values))[index];
}

/* Select the 32 by 50 sheet from the shared panel image and palette. */
void army_org_load_panel_texture_32x50(void) {
    CombatDrawCommand *command = g_display_list_cursor;
    ArmyOrgPanelAssets *assets = ARMY_ORG_PANEL_ASSETS;
    u8 *palette, *image;

    command->first = 0xE3001001;
    command->second = 0x8000;
    palette = assets->palette + 0x340;
    image = assets->image + 0x2B28;
    g_display_list_cursor = command + 1;
    army_org_load_4bit_panel_texture(palette, image, 32, 50, 2);
}

/* Load the small palette used for attack labels and numbers. */
static inline void attack_palette(u32 palette)
{
    COMBAT_DRAW_PAIR(0xFD100000, palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Select the positive, negative or unchanged palette from the sign of difference. */
void army_org_load_difference_palette(s32 difference) {
    if (difference > 0) {
        attack_palette((u32)D_06000100);
    } else if (difference < 0) {
        attack_palette((u32)D_06000120);
    } else {
        attack_palette((u32)D_060000C0);
    }
}

/* === Numbers and selection backgrounds === */
#define COORD(v) ((short)((v) * 4))
#define CLAMPED(v) (COORD(v) > 0 ? COORD(v) : 0)
#define CLAMPED_CORNER(x, y) (COMBAT_DRAW_FIELD(CLAMPED(x), 12, 12) | COMBAT_DRAW_FIELD(CLAMPED(y), 0, 12))
#define MIN_ZERO(v) ((v) < 0 ? (v) : 0)
#define CLIP_OFFSET(v) MIN_ZERO(((int)COORD(v) * 1024) >> 7)

/* Draw the magnitude from right to left at seven pixel intervals. */
void army_org_draw_magnitude_digits(int left, int y, int number, int digits)
{
    int suppress = 0;
    int magnitude;
    int index, digit, x;
    magnitude = __builtin_abs(number);
    /* Width zero picks at most three digits. A negative width hides leading zeroes. */
    if (digits == 0) {
        if (magnitude < 10) digits = 1;
        else if (magnitude < 100) digits = 2;
        else digits = 3;
    } else if (digits < 0) {
        digits = -digits;
        suppress = 1;
    }
    number = magnitude;
    x = left + (digits - 1) * 7;
    /*
     * Only the low digits that fit are emitted, with at least the units tile retained.
     */
    for (index = 0; index < digits; number /= 10, x -= 7, index++) {
        digit = number % 10;
        if (suppress && number == 0 && index != 0) {
            continue;
        }
        {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(x + 7), 12, 12)) | COMBAT_DRAW_FIELD(CLAMPED(y + 9), 0, 12), CLAMPED_CORNER(x, y));
            COMBAT_DRAW_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD((digit * 224) -
                    (COORD(x) < 0 ? CLIP_OFFSET(x) : 0), 16, 16) |
                COMBAT_DRAW_FIELD(0 -
                    (y * 4 < 0 ? CLIP_OFFSET(y) : 0), 0, 16));
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Emit one six pixel digit unless this column is a suppressed leading zero. */
static inline void draw_signed_digit(s32 x, s32 y, s32 number, s32 column, s32 suppress)
{
    s32 digit = number % 10;
    if (((suppress != 0) & (number == 0)) && column != 0) {
        return;
    }
    PANEL_RECT(x, y, x + 6, y + 7, digit * 6, 0);
}

/* Draw the magnitude and place a minus sign to its left for negative values. */
void army_org_draw_signed_digits(s32 left, s32 y, s32 value, s32 digits)
{
    s32 suppress = 0;
    s32 magnitude = __builtin_abs(value);
    s32 number, x, column;

    if (digits == 0) {
        if (magnitude < 10) digits = 1;
        else if (magnitude < 100) digits = 2;
        else digits = 3;
    } else if (digits < 0) {
        digits = -digits;
        suppress = 1;
    }
    number = magnitude;
    x = left + (digits - 1) * 7;
    for (column = 0; column < digits; column++) {
        draw_signed_digit(x, y, number, column, suppress);
        number /= 10;
        x -= 7;
        /* With suppressed padding, place the sign beside the first significant digit. */
        if ((number == 0) && (value < 0) && suppress) {
            PANEL_RECT(x, y, x + 6, y + 7, 0, 8);
            break;
        }
    }
    if ((value < 0) & (suppress == 0)) {
        PANEL_RECT(x, y, x + 6, y + 7, 0, 8);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw the magnitude using the sheet with a separate row for zero. */
void army_org_draw_alternate_magnitude_digits(int left, int y, int number, int digits)
{
    int suppress = 0;
    int magnitude;
    int index, digit, column, x;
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
    x = left + (digits - 1) * 7;
    for (index = 0; index < digits; number /= 10, x -= 7, index++) {
        digit = number % 10;
        column = digit;
        /* Digits 1 through 9 start at column zero. Zero uses T = 0x340 instead. */
        if (digit != 0) --column;
        if (suppress && number == 0 && index != 0) {
            continue;
        }
        {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(x + 7), 12, 12)) | COMBAT_DRAW_FIELD(CLAMPED(y + 9), 0, 12), CLAMPED_CORNER(x, y));
            COMBAT_DRAW_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD((column * 224) -
                    (COORD(x) < 0 ? CLIP_OFFSET(x) : 0), 16, 16) |
                COMBAT_DRAW_FIELD((digit ? 0x200 : 0x340) -
                    (y * 4 < 0 ? CLIP_OFFSET(y) : 0), 0, 16));
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw a single count tile at (x + 6, y). Only a literal zero uses texture row 26. */
void army_org_draw_attack_count(s32 x, s32 y, s32 value) {
    s32 column = value % 9;
    s32 nonzero = column != 0;
    /*
     * Remainders 0 and 1 both select column zero, so a count of 9 wraps to that column.
     */
    column -= nonzero;
    army_org_draw_panel_icon(x, y + 3, 0x4C);
    PANEL_RECT(x + 6, y, x + 12, y + 9, column * 7, value == 0 ? 26 : 16);
}

#define CORNER(x, y) (COMBAT_DRAW_FIELD((x) * 4, 12, 12) | COMBAT_DRAW_FIELD((y) * 4, 0, 12))

/* Fill the selection rectangle with 0x1236FF90, then restore panel alpha. */
void army_org_draw_blue_highlight(s32 left, s32 top, s32 right, s32 bottom, s32 alpha)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    COMBAT_DRAW_PAIR(0xE200001C, 0x005041C8);
    COMBAT_DRAW_PAIR(0xFA000000, 0x1236FF90);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(right * 4, 12, 12)) | COMBAT_DRAW_FIELD(bottom * 4, 0, 12), CORNER(left, top));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_panel_set_alpha(alpha);
}

/* Fill the alternate selection with 0xFF361290, then restore panel alpha. */
void army_org_draw_red_highlight(s32 left, s32 top, s32 right, s32 bottom, s32 alpha)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    COMBAT_DRAW_PAIR(0xE200001C, 0x005041C8);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFF361290);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(right * 4, 12, 12)) | COMBAT_DRAW_FIELD(bottom * 4, 0, 12), CORNER(left, top));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_panel_set_alpha(alpha);
}

/* === Equipment comparisons === */
typedef struct {
    u8 reserved_000[PREVIEW_FLAGS_OFFSET];
    u16 flags;
    u8 reserved_0A6[PREVIEW_SELECTION_INDEX_OFFSET - 0xA6];
    s16 selection;
    u8 reserved_1BDC[PREVIEW_INVENTORY_INDICES_OFFSET - 0x1BDC];
    u16 inventory_indices[(PREVIEW_EQUIPMENT_SLOT_OFFSET - PREVIEW_INVENTORY_INDICES_OFFSET) / 2];
    u16 equipment_slot;
} EquipmentPreview;

#define PREVIEW ((EquipmentPreview *)g_army_org_workspace)

/*
 * Draw physical and magic defense at (x, y) and 21 pixels below it. The item argument
 * indexes a player character. Each calculation uses adjusted stats and scales by
 * (resistance + 50) / 75. Both use secondary class physical resistance plus equipment
 * resistance index 0. The alpha argument is unused.
 */
void army_org_draw_defense_preview(s32 x, s32 y, s32 item, s32 alpha) {
    s32 values[4];
    /* Keep one baseline and one proposed value for each defense. */
    values[0] = values[1] = army_org_calc_preview_physical_defense(0, item);
    values[2] = values[3] = army_org_calc_preview_magic_defense(0, item);
    /*
     * Request 0x10 takes precedence over 0x40. Only the recalculation sets the
     * corresponding 0x20 inventory or 0x80 class equipment bit here.
     */
    if (PREVIEW->flags & 0x10) {
        PREVIEW->flags |= PREVIEW_FLAG_INVENTORY;
        values[1] = army_org_calc_preview_physical_defense(0, item);
        values[3] = army_org_calc_preview_magic_defense(0, item);
        PREVIEW->flags &= ~PREVIEW_FLAG_INVENTORY;
    } else if (PREVIEW->flags & 0x40) {
        PREVIEW->flags |= PREVIEW_FLAG_CLASS_EQUIPMENT;
        values[1] = army_org_calc_preview_physical_defense(0, item);
        values[3] = army_org_calc_preview_magic_defense(0, item);
        PREVIEW->flags &= ~PREVIEW_FLAG_CLASS_EQUIPMENT;
    }
    /* Compare before the display cap so a change above 999 still affects the palette. */
    army_org_load_difference_palette(values[1] - values[0]);
    army_org_draw_signed_digits(x, y, (values[1] >= 1000) ? 999 : values[1], -3);
    army_org_load_difference_palette(values[3] - values[2]);
    army_org_draw_signed_digits(x, y + 0x15, (values[3] >= 1000) ? 999 : values[3], -3);
}

/*
 * Resolve the attack ID in place using four raw slots. The caller queries the resulting
 * ID for its category.
 */
static inline void resolve_attack(u8 *attack, u8 primary, u8 secondary, u8 id, u8 element, u16 *equipment)
{
    attack_resolve_effective_category(attack, primary, secondary, id, element,
                                      equipment[0], equipment[1], equipment[2], equipment[3]);
}

/* Category 3 uses icon 17 and all other categories use icon 16. */
static inline void draw_attack_icon(s32 x, s32 y, u8 category)
{
    if (category == 3) {
        army_org_draw_panel_icon(x, y, 17);
    } else {
        army_org_draw_panel_icon(x, y, 16);
    }
}

/* Return the row offset relative to the panel origin. */
static inline s32 row_y(s32 base_y, s32 offset)
{
    return base_y + offset;
}

/*
 * Draw three class attacks, counts and power estimates for the low byte of character.
 * Each row starts from the record again. Equipment changes affect the local resolver
 * inputs and temporary bonus flags while the stored equipment stays intact. The row
 * multiplier applies after the power helpers narrow the unscaled value to u16.
 */
void army_org_draw_row_attack_previews(s32 x, s32 y, s32 character, s32 alpha)
{
    AttackPanel panel;
    u8 attack;
    u8 preview;
    CharacterRecord *record;
    u32 ch = (u8)character;
    s32 member;
    u8 primary;
    u8 secondary;
    u8 element;
    u8 slot;
    u8 unequip;
    s32 bonus;
    s32 i;
    s32 row;
    u8 *state;

    /*
     * Skip 0xFF. Soldier IDs use record zero for stats and retain ch for squad lookup.
     */
    member = (ch == 255 || ch < 100) ? ch : 0;
    bonus = 0;
    slot = 0;
    unequip = 0;
    if (member == 255) {
        return;
    }

    record = &g_player_character_records[member].record;
    primary = record->primary_class_id;
    secondary = record->secondary_class_id;
    element = record->element;
    state = g_army_org_workspace;
    if (((EquipmentPreview *)state)->flags & 0x10) {
        slot = ((EquipmentPreview *)state)->equipment_slot;
    }
    if (((EquipmentPreview *)state)->flags & 0x40) {
        unequip = 1;
    }
    /* Assignment bit 0x08 gates the search. The squad stores a leader cell index. */
    if (((ArmyOrgWorkspace *)state)->members[ch].flags & 8) {
        u8 squad_index = (u8)army_org_find_member_squad(ch);
        if (squad_index != 255) {
            u8 *workspace = g_army_org_workspace;
            u8 *base = workspace + squad_index * sizeof(ArmyOrgSquad);
            u8 leader = *(base + base[ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads[0].leader)] +
                          ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads[0].members));
            CharacterRecord *other = &g_player_character_records[leader].record;
            /*
             * A living, unpetrified leader with secondary class 0x21 adds one attack to
             * every row when its ID differs from the normalized member.
             */
            if (other->secondary_class_id == 0x21) {
                if (leader != member && other->hp && !(other->status_flags & CHARACTER_STATUS_PETRIFIED)) {
                    bonus = 1;
                }
            }
        }
    }

    for (row = 0; row < 3; row++) {
        ArmyOrgRowAttackSelector *row_attacks = (ArmyOrgRowAttackSelector *)data_000dbdd8.attack_for_row;

        panel.equipment[0] = record->equipment_slot_0;
        panel.equipment[1] = record->equipment_slot_1;
        panel.equipment[2] = record->equipment_slot_2;
        panel.equipment[3] = record->equipment_slot_3;
        /* Start with the class pair's row ID. Gear and element can replace that ID. */
        panel.attack[row] = row_attacks[row](primary, secondary);
        attack = panel.attack[row];
        resolve_attack(&attack, primary, secondary, panel.attack[row], element, panel.equipment);
        panel.category[row] = attack_get_category(attack);
        panel.name[row] = attack_get_name(attack);
        /* Only values 1 and 2 at attack byte +0x07 enable a power estimate. */
        if ((u32)(g_attack_table[attack].field_06[1] - 1) < 2) {
            switch (panel.category[row]) {
            case 3:
                panel.power[row] = army_org_calc_preview_magic_attack_power(0, member, row);
                break;
            case 4:
            case 5:
                /*
                 * This helper uses raw dexterity and adds the dexterity bonus to
                 * vitality.
                 */
                panel.power[row] = army_org_calc_preview_dexterity_attack_power(0, member, row);
                break;
            default:
                panel.power[row] = army_org_calc_preview_physical_attack_power(0, member, row);
                break;
            }
        } else {
            panel.power[row] = 0;
        }
        panel.preview_power[row] = panel.power[row];
        panel.preview_attack[row] = panel.attack[row];
        panel.preview_name[row] = panel.name[row];
        if ((u8)(slot | unequip) != 0) {
            /*
             * A nonzero slot takes priority over the request to clear all four
             * overrides.
             */
            if (slot != 0) {
                EquipmentPreview *menu = PREVIEW;
                /*
                 * The list holds inventory indices. Read the equipment ID from the
                 * mapped row.
                 */
                u16 index = menu->inventory_indices[menu->selection];
                u16 item = g_equipment_inventory[index].equipment_id;
                u16 equipped = g_army_org_default_equipment_getters[slot - 1](primary, secondary);
                if (equipped != item) {
                    panel.equipment[slot - 1] = item;
                    PREVIEW->flags |= PREVIEW_FLAG_INVENTORY;
                } else if ((u16)g_army_org_default_equipment_getters[slot - 1](primary, secondary) == equipped) {
                    /* Zero encodes the class default in the local copy. */
                    panel.equipment[slot - 1] = 0;
                    PREVIEW->flags |= PREVIEW_FLAG_INVENTORY;
                }
            } else if (unequip != 0) {
                /*
                 * Clear overrides for attack resolution and request default bonuses for
                 * power.
                 */
                panel.equipment[3] = 0;
                panel.equipment[2] = 0;
                panel.equipment[1] = 0;
                panel.equipment[0] = 0;
                PREVIEW->flags |= PREVIEW_FLAG_CLASS_EQUIPMENT;
            }
            panel.preview_attack[row] = row_attacks[row](primary, secondary);
            preview = panel.preview_attack[row];
            resolve_attack(&preview, primary, secondary, panel.preview_attack[row], element, panel.equipment);
            /* A changed attack may switch the icon and formula as well as the name. */
            panel.category[row] = attack_get_category(preview);
            panel.preview_name[row] = attack_get_name(preview);
            if ((u32)(g_attack_table[preview].field_06[1] - 1) < 2) {
                switch (panel.category[row]) {
                case 3:
                    panel.preview_power[row] = army_org_calc_preview_magic_attack_power(0, member, row);
                    break;
                case 4:
                case 5:
                    panel.preview_power[row] = army_org_calc_preview_dexterity_attack_power(0, member, row);
                    break;
                default:
                    panel.preview_power[row] = army_org_calc_preview_physical_attack_power(0, member, row);
                    break;
                }
            } else {
                panel.preview_power[row] = 0;
            }
            /* Clear both temporary bits before the next row's baseline calculation. */
            PREVIEW->flags &= ~(PREVIEW_FLAG_CLASS_EQUIPMENT | PREVIEW_FLAG_INVENTORY);
        }
    }

    func_0008a3e0(x + 74, y - 3, panel.category, alpha);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x380, ARMY_ORG_PANEL_ASSETS->image + 0x2E48, 32, 48, 2);
    draw_attack_icon(x + 162, y - 4, panel.category[0]);
    draw_attack_icon(x + 162, y + 12, panel.category[1]);
    draw_attack_icon(x + 162, y + 28, panel.category[2]);
    load_panel_numbers();
    for (i = 0; i < 3; i++) {
        attack_palette((u32)D_060000C0);
        /* The leader bonus changes the count separately from the displayed power. */
        army_org_draw_attack_count(x + 182, row_y(y, i * 16 + 3), (u8)class_get_row_attack_count(primary, secondary, (u8)i) + bonus);
        if (panel.power[i] != panel.preview_power[i]) {
            army_org_load_difference_palette(panel.preview_power[i] - panel.power[i]);
            panel.power[i] = panel.preview_power[i];
        }
        army_org_draw_signed_digits(x + 161, row_y(y, i * 16 + 5), panel.power[i] > 999 ? 999 : panel.power[i], -3);
    }
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x340, ARMY_ORG_PANEL_ASSETS->image + 0x2B28, 32, 50, 2);
    army_org_draw_panel_icon(x + 52, y - 5, 15);
    for (i = 0; i < 3; i++) {
        char *label;

        /* Highlight changed name pointers independently of the power comparison. */
        if (panel.name[i] != panel.preview_name[i]) {
            panel.name[i] = panel.preview_name[i];
            func_00050604();
            attack_palette((u32)D_060000A0);
        } else {
            func_00050614();
        }
        label = panel.name[i];
        func_0004ef34(label, x + 74, row_y(y, i * 16 - 2));
        func_00050614();
    }
}

/* === Category strips === */
/* Draw a 102 pixel strip at up to 128 alpha and restore the caller's alpha. */
void army_org_draw_category_highlight_strip(s32 x, s32 y, u8 mode, s32 alpha)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, alpha <= 128 ? alpha | 0xFFFFFF00 : 0xFFFFFF80);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)ARMY_ORG_PANEL_ASSETS->image + 0x5B48);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000240);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x00000240);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    ARMY_ORG_DRAW_HIGHLIGHT_STRIP(x, y + 2, x + 102, y + 15, mode);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_panel_set_alpha(alpha);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
}

/* Draw three 120 pixel strips using the category from each resolved row. */
static void func_0008a3e0(s32 x, s32 y, u8 *modes, s32 alpha)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, alpha <= 128 ? alpha | 0xFFFFFF00 : 0xFFFFFF80);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)ARMY_ORG_PANEL_ASSETS->image + 0x5B48);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000240);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x00000240);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    ARMY_ORG_DRAW_HIGHLIGHT_STRIP(x, y + 2, x + 120, y + 15, modes[0]);
    ARMY_ORG_DRAW_HIGHLIGHT_STRIP(x, y + 18, x + 120, y + 30, modes[1]);
    ARMY_ORG_DRAW_HIGHLIGHT_STRIP(x, y + 34, x + 120, y + 46, modes[2]);
    army_org_panel_set_alpha(alpha);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
