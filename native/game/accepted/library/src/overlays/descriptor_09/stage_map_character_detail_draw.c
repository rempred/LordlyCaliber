/*
 * Character detail panel art and numeric readouts.
 * D_801F0B90 supplies the images and D_801F36C0 supplies palettes for several icons. The stat
 * column combines CharacterRecord fields with equipment bonuses at draw time. Its three digit
 * limit applies only to the displayed total.
 *
 * Keep both alignment calculations in sync when changing the scale. The gauge image and the
 * marker position are derived independently from the same character value.
 */
#include "common/types.h"
/* Keep the volatile cursor view on its address alias beside the Ovl16Gfx view. */
#define gTitleCardDisplayListCursor D_800E9BA0
#include "game/chapter_card.h"
#undef gTitleCardDisplayListCursor
#include "game/character_record.h"
#include "game/icon_coordinate.h"
#include "game/ovl09_draw.h"
#include "game/ovl16_rectangle.h"
#include "game/scenario_loader_draw.h"

extern u8 D_802102B8[];
extern u8 D_80213648[];

static u32 D_80210AC8[2] = { 0xDF000000, 0 };
static u16 D_80210AD0[16] = {
    0x41CB, 0x6B5B, 0x6C1B, 0x759B, 0x86B7, 0x851B, 0x8DDB, 0x965B,
    0x9DA3, 0x9E9B, 0xA535, 0xB66B, 0xCEAD, 0xDEF7, 0xEE26, 0xFFFF,
};
static u32 D_80210AF0[2] = { 0xDF000000, 0 };

extern u8 *D_80214E80;
extern u8 D_80210258[];
extern s8 (*D_80213054[])(u16 equipment_id);

void D_802001A8(s32 a, s32 b, s32 c, s32 d);
void stage_map_get_character_class_ids(u8 record_pool, u8 member_index, u8 *primary_class, u8 *secondary_class);
u16 stage_map_get_effective_equipment(u8 record_pool, u8 member_index, u8 equipment_slot);

/*
 * Narrow to a signed halfword before capping the upper end. Negative totals retain their
 * sign.
 */
#define DRAW_EQUIPPED_STAT(field, bonus_index, y_offset) { \
    s16 adjusted_stat = EquipmentStatBonus(record_pool, bounded_index, bonus_index) + record->field; \
    if (adjusted_stat >= 1000) { \
        adjusted_stat = 999; \
    } \
    stage_map_draw_signed_digits(x + 0x18, y + (y_offset), adjusted_stat, -3); \
}
#define DRAW_EDGE(x, y, right, bottom, texture_s) { \
    OVL16_GFX(0xE7000000, 0); \
    OVL16_RECT(x, y, right, bottom, texture_s, 0, 1024, 1024); \
    OVL16_GFX(0xE7000000, 0); \
}

/* === HP and character icons === */
/* Use the alternate palette on the same digit image as stage_map_load_digit_sheet. */
void stage_map_load_alternate_digit_sheet(void) {
    OVL16_GFX(0xDE000000, (u32)D_80213648);
    stage_map_load_icon_texture(D_802102B8, D_801F0B90 + 0x948, 0x40, 0x40, 2);
}

/* Draw both HP values in three places each, with icons 2 and 7 at fixed offsets. */
void stage_map_draw_hp_pair(s32 x, s32 y, u16 first_value, u16 second_value) {
    stage_map_draw_icon(x, y, 2);
    D_802001A8(x + 0x14, y, first_value, -3);
    stage_map_draw_icon(x + 0x2A, y, 7);
    D_802001A8(x + 0x32, y, second_value, -3);
}

/* Draw just the two HP icons, preserving the spacing of the numeric version. */
void stage_map_draw_hp_labels(s32 x, s32 y) {
    stage_map_draw_icon(x, y, 2);
    stage_map_draw_icon(x + 0x2A, y, 7);
}

/* Use row for both the 32 byte palette offset and the 16 pixel image strip. */
void stage_map_draw_element_icon(s32 x, s32 y, s32 row) {
    OVL16_GFX(0xDE000000, (u32)D_80213648);
    stage_map_load_icon_texture(D_801F36C0 + ((row << 5) + 0x1E0), D_801F0B90 + 0x1868, 16, 80, 2);
    OVL16_GFX(0xE7000000, 0);
    OVL16_RECT(x, y, x + 15, y + 15, 0, row << 9, 1024, 1024);
    OVL16_GFX(0xE7000000, 0);
}

/* Load the 16 colors used by the leadership icon. */
static inline void load_icon_palette(u8 *palette)
{
    OVL16_GFX(0xFD100000, (u32)palette);
    OVL16_GFX(0xE8000000, 0);
    OVL16_GFX(0xF5000100, 0x07000000);
    OVL16_GFX(0xE6000000, 0);
    OVL16_GFX(0xF0000000, 0x0703C000);
    OVL16_GFX(0xE7000000, 0);
}

/* Skip leadership zero. Index 1 has its own palette and all larger indices share another. */
void stage_map_draw_leadership_icon(s32 x, s32 y, u8 index) {
    if (index == 0) {
        return;
    }
    OVL16_GFX(0xE3001001, 0x8000);
    if (index == 1) {
        load_icon_palette(D_801F36C0 + 0x40);
    } else {
        load_icon_palette(D_801F36C0 + 0x60);
    }
    /* Each index advances the source by 128 bytes from image offset 0x450. */
    OVL16_GFX(0xFD500000, (u32)(D_801F0B90 + ((index << 7) + 0x450)));
    OVL16_GFX(0xF5500000, 0x07000000);
    OVL16_GFX(0xE6000000, 0);
    OVL16_GFX(0xF3000000, 0x0703F800);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xF5400200, 0);
    OVL16_GFX(0xF2000000, 0x0003C03C);
    stage_map_draw_icon(x, y, 0xD);
}

/* === Alignment bands === */
/* Draw one of seven gauge images. Integer bands begin at 0, 15, 29, 43, 58, 72 and 86. */
void stage_map_draw_alignment_gauge(s32 x, s32 y, u8 value) {
    u16 index = value / 14.285714f;
    /* Keep the upper endpoint and higher byte values on the last 0x100 byte image. */
    if (index > 6) {
        index = 6;
    }
    OVL16_GFX(0xDE000000, (u32)D_80213648);
    OVL16_GFX(0xE3000C00, 0);
    stage_map_load_icon_texture(D_80210AD0, D_80214E80 + (index << 8), 32, 16, 2);
    stage_map_draw_icon(x, y, 9);
    OVL16_GFX(0xD7000000, 0x80008000);
}

/*
 * Place the marker at x + 12 minus twice the band. Icons 10, 11 and 12 cover bands 0 to 1, 2
 * to 4 and 5 to 6 respectively.
 */
void stage_map_draw_alignment_marker(s32 x, s32 y, u8 percent) {
    u16 index = percent / 14.285714f;
    if (index > 6) {
        index = 6;
    }
    /* KMC preserves the centered offset with the two's complement expression. */
    switch (index) {
        case 0:
        case 1:
            stage_map_draw_icon(x + (~(index * 2 - 12) + 1), y + 8, 10);
            break;
        case 5:
        case 6:
            stage_map_draw_icon(x + (~(index * 2 - 12) + 1), y + 8, 12);
            break;
        default:
            stage_map_draw_icon(x + (~(index * 2 - 12) + 1), y + 8, 11);
            break;
    }
}

/* === Equipment and action readouts === */
/* Sum four signed bonuses for one stat, including class defaults for empty slots. */
static __inline__ s16 EquipmentStatBonus(u8 record_pool, s32 member_index, u8 bonus_index)
{
    u8 primary_class;
    u8 secondary_class;
    s16 equipment_bonus = 0;
    s32 equipment_slot;

    stage_map_get_character_class_ids(record_pool, member_index, &primary_class, &secondary_class);
    for (equipment_slot = 1; equipment_slot < 5; equipment_slot++) {
        equipment_bonus += (s8)D_80213054[bonus_index](stage_map_get_effective_equipment(record_pool, member_index, equipment_slot));
    }
    return equipment_bonus;
}

/* Draw the equipment-adjusted character stats in the detail panel. */
void stage_map_draw_equipped_character_stats(s32 x, s32 y, u8 record_pool, s32 member_index)
{
    s32 image_mode = 2;
    CombatDrawCommand *setup_command;
    u8 raw_index = member_index;

    stage_map_load_icon_texture(D_801F36C0 + 0x3A0, D_801F0B90 + 0x2F48, 0x20, 0x30, image_mode);
    stage_map_draw_icon(x, y - 1, 0xE);
    setup_command = D_800E9BA0++;
    setup_command->first = 0xDE000000;
    setup_command->second = (u32)D_80213648;
    stage_map_load_icon_texture(D_80210258, D_801F0B90 + 0x948, 0x40, 0x40, image_mode);

    /* A member byte of 0xFF leaves only the labels. Other bytes above 99 select row zero. */
    if (raw_index != 0xFF) {
        s32 bounded_index = member_index & -(raw_index < 100U);
        CharacterRecord *record;

        /*
         * Pool zero uses the extended player rows. Scenario rows have only the common prefix.
         */
        if (record_pool == 0) {
            record = &g_player_character_records[(u8)bounded_index].record;
        } else {
            record = &g_scenario_character_records[(u8)bounded_index];
        }
        /*
         * Keep the six callback indices paired with the corresponding fields at eight pixel
         * intervals.
         */
        DRAW_EQUIPPED_STAT(strength, 0, 0)
        DRAW_EQUIPPED_STAT(vitality, 1, 8)
        DRAW_EQUIPPED_STAT(intelligence, 2, 0x10)
        DRAW_EQUIPPED_STAT(mentality, 3, 0x18)
        DRAW_EQUIPPED_STAT(agility, 4, 0x20)
        DRAW_EQUIPPED_STAT(dexterity, 5, 0x28)
    }
}

/* Draw icon 0x11 for category 3 and 0x10 for every other category. */
void stage_map_draw_action_category_icon(s32 x, s32 y, u8 mode) {
    if (mode == 3) {
        stage_map_draw_icon(x, y, 0x11);
    } else {
        stage_map_draw_icon(x, y, 0x10);
    }
}

/* Frame the panel with eight pixel strips, switching textures for the bottom edge. */
void stage_map_draw_panel_border(s32 left, s32 top, s32 right, s32 bottom)
{
    OVL16_GFX(0xE7000000, 0);
    stage_map_load_icon_texture(D_801F36C0, D_801F0B90, 16, 8, 7);
    DRAW_EDGE(left, top, right - 8, top + 8, 256);
    DRAW_EDGE(left, top, left + 8, bottom, 256);
    DRAW_EDGE(right - 8, top, right, bottom, 0);
    OVL16_GFX(0xFD500000, (u32)(D_801F0B90 + 64));
    OVL16_GFX(0xF5500000, 0x0708C240);
    OVL16_GFX(0xE6000000, 0);
    OVL16_GFX(0xF3000000, 0x0701F800);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xF5400200, 0x8C240);
    OVL16_GFX(0xF2000000, 0x3C01C);
    DRAW_EDGE(left, bottom - 8, right, bottom, 256);
    DRAW_EDGE(right - 8, bottom - 8, right, bottom, 0);
}

/* Draw the multiplier and one glyph. Extra decimal places have no separate positions. */
void stage_map_draw_attack_count(s32 x, s32 y, s32 value) {
    /*
     * Remainders 0 and 1 both select column zero. Only value zero uses the other texture row.
     */
    s32 column = value % 9;
    if (column != 0) {
        column--;
    }
    stage_map_draw_icon(x, y + 3, 0x46);
    OVL16_GFX(0xE7000000, 0);
    OVL16_RECT(x + 7, y, x + 13, y + 9, column * 7 << 5, value == 0 ? 0x340 : 0x200, 1024, 1024);
    OVL16_GFX(0xE7000000, 0);
}

/* Draw icon 0x47 beside the capacity readout supplied by the caller. */
void stage_map_draw_item_capacity_icon(s32 x, s32 y) {
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xD7000002, 0x80008000);
    stage_map_load_icon_texture(D_801F36C0 + 0x2E0, D_801F0B90 + 0x27A8, 16, 8, 2);
    stage_map_draw_icon(x, y, 0x47);
}

/* Set white with the requested alpha, using the opaque mode only for 0xFF. */
void stage_map_set_draw_alpha(s32 alpha) {
    OVL16_GFX(0xFA000000, alpha | 0xFFFFFF00);
    OVL16_GFX(0xE3000C00, 0);
    OVL16_GFX(0xE3001201, 0);
    if (alpha == 0xFF) {
        OVL16_GFX(0xE200001C, 0x0F0A7008);
    } else {
        OVL16_GFX(0xE200001C, 0x00504240);
    }
    OVL16_GFX(0xFC119623, 0xFF2FFFFF);
}
