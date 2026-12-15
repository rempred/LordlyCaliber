/*
 * Army organization roster rows, equipment and stat summaries, and shared menu widgets.
 * ArmyOrgWorkspace holds legions at 0x10D4, squads at 0x117C and member flags at
 * 0x1872. StatPanelResources overlays the same base for comparison and animation state.
 * When editing a class, check the member row against the squad after
 * army_org_refresh_squad recalculates movement, legion membership flags and pack
 * capacity.
 */
#include "game/army_org.h"
#include "game/class_sprite_table.h"
#include "game/army_org_draw_calls.h"
#include "game/army_org_menu_list.h"
#include "game/army_org_menu_panel.h"
#include "game/army_org_panel_border.h"
#include "game/army_org_panel_draw.h"
#include "game/army_org_window.h"
#include "game/army_org_window_calls.h"
#include "game/character_equipment.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/combat_draw_commands.h"
#include "game/display_list_cursor.h"
#include "game/equipment_data.h"
#include "game/scenario_panel_rect.h"

/* Use CharacterRecord56 for the player table and the scenario view for the soldier pool. */
#define g_player_character_records scenario_player_records_view
#include "game/scenario_item_views.h"
#undef g_player_character_records

typedef struct {
    u8 reserved_00[0x14];
    u8 *icon;
    u8 reserved_18[8];
    u8 *large;
    u8 *small;
    u8 *alternate;
    u8 *frames;
    u8 reserved_30[0x30];
    u8 *background;
    u32 frame_bank;
} SpritePanelImages;

typedef struct {
    s8 *names[4];
    u16 items[4];
} EquipmentDisplay;

typedef struct {
    u8 v[8][5];
} Mark87;

typedef struct StatPanelResources {
    ArmyOrgPanelAssets assets;
    u8 field_0c[0x93];
    u8 show_adjustment_delta;
    u8 pad_A0[0x8C];
    u16 field_12C;
    u8 pad_12E[0x7A];
    u16 field_1A8;
} StatPanelResources;

typedef struct {
    u16 offsets[3];
} PanelBorderPalettes;

extern CombatDrawCommand D_06004AB8[];
extern CombatDrawCommand D_06004C10[];
extern u8 D_06004BF0[];
extern CombatDrawCommand D_06004830[];
extern const Mark87 D_801EF900;
/* The RSP consumes this display-list address in segment 6. */
extern u8 D_060047A0[];
extern void *D_801EE4E8;
extern u16 g_player_soldier_hp_table[];
extern const PanelBorderPalettes D_801EF928;
extern s8 *D_801EE3C8[];
extern s8 *D_801EE3E0[];
static u32 D_801EEDA8[] = {
    0x09E0, 0x2360, 0x3620, 0x40C0, 0x4B88, 0x5790,
    0x6630, 0x7380, 0x7CB8, 0x86B8, 0x9EE8
};
static s16 D_801EEDD4[][2] = {
    {64, 102}, {64, 75}, {40, 68}, {40, 69}, {40, 77}, {48, 78},
    {48, 71}, {40, 59}, {40, 64}, {72, 86}, {64, 102}
};

extern s32 class_get_icon_index(s32 primary_class, s32 alternate_class);
extern u8 class_get_unit_size(s32 primary_class, s32 alternate_class);
extern u8 class_get_leadership(s32 primary_class, s32 alternate_class);
extern void army_org_load_8bit_panel_texture(void *palette, void *image, u16 width, u16 height);
u8 class_get_equipment_slot_lock_mask(s32 primary, s32 secondary);
s32 func_0005148c(void *text);
void army_org_draw_scaled_strip_row_0(s32 x0, s32 y0, s32 x1, s32 y1);
extern void army_org_load_difference_palette(s32 adjustment_delta);
extern s32 func_00090e40(s32 value, s32 limit);
extern s16 army_org_sum_class_equipment_stat_bonus(s32 table_mode, s32 character_index, s32 stat_index);
extern void *func_00040F70(u8 strategy);
extern u8 class_get_item_capacity(s32 primary, s32 secondary);
extern u16 army_org_count_soldiers_from_hp(u8 member);
extern s32 army_org_find_member_squad(s32 member);
extern s32 army_org_find_squad_legion(s32 squad);
extern s32 strlen(const s8 *text);

/* === Overlays and scroll indicators === */
#define PANEL_SCALED_RECT(x, y, width, height, step) { \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER((x) + (width))), 12, 12)) | \
                      COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER((y) + (height))), 0, 12), \
                      COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x)), 12, 12) | \
                      COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y)), 0, 12)); \
    COMBAT_DRAW_PAIR(0xE1000000, \
                      COMBAT_DRAW_FIELD(-PANEL_CLIP(x, PANEL_QUARTER(x), step), 16, 16) | \
                      COMBAT_DRAW_FIELD(-PANEL_CLIP(y, (y) * 4, step), 0, 16)); \
    COMBAT_DRAW_PAIR(0xF1000000, ((u32)(step) << 16) | (step)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Draw at width 144 in mode zero or 96 otherwise, with alpha capped at 80. */
void army_org_draw_empty_panel_overlay(s32 x, s32 y, s32 alpha, u8 mode)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
    COMBAT_DRAW_PAIR(0xFA000000, alpha <= 80 ? alpha | 0xFFFFFF00 : 0xFFFFFF50);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x2C0, ARMY_ORG_PANEL_ASSETS->image + 0x20E8, 96, 36, 9);
    if (mode == 0) {
        PANEL_SCALED_RECT(x, y, 144, 54, 768);
    } else {
        PANEL_SCALED_RECT(x, y, 96, 54, 1024);
    }
    COMBAT_DRAW_PAIR(0xD7000000, 0x80008000);
    army_org_panel_set_alpha(alpha);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw the lock overlay and select the following render mode from the incoming alpha. */
void army_org_draw_locked_panel_overlay(s32 x, s32 y, s32 alpha) {
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
    COMBAT_DRAW_PAIR(0xFA000000, ((alpha <= 0x50) ? (alpha | 0xFFFFFF00) : 0xFFFFFF50));
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x280, ARMY_ORG_PANEL_ASSETS->image + 0x1AE8, 0x60, 0x20, 9);
    PANEL_RECT(x, y, x + 0x60, y + 0x20, 0, 0);
    COMBAT_DRAW_PAIR(0xD7000000, 0x80008000);
    COMBAT_DRAW_PAIR(0xFA000000, (alpha | 0xFFFFFF00));
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0xF0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Select a four pixel tile from a sheet with two columns. */
void army_org_draw_4x4_tile(s32 x, s32 y, u8 index)
{
    PANEL_RECT(x, y, x + 4, y + 4, (index & 1) * 4, (index / 2) * 4);
}

/* Animate the continuation mark with bits 2 and 3 of the counter at 0x12C. */
void army_org_draw_more_text_indicator(s32 x, s32 y) {
    u16 frame = ((StatPanelResources *)g_army_org_workspace)->field_12C;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06004AB8);
    PANEL_RECT(x, y, x + 15, y + 15, (frame << 2) & 0x30, 0);
}

/* Show the upper arrow for nonzero top and the lower one for top below count. */
void army_org_draw_text_scroll_arrows(ArmyOrgWindow *window, u8 top, u8 count) {
    s32 x = window->current[2] - 4;
    s32 topY = window->current[1] + 6;
    s32 bottomY = window->current[3] - 12;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06004C10);
    if (top) {
        PANEL_RECT(x, topY, x + 7, topY + 7, 0, 0);
    }
    if (top < count) {
        PANEL_RECT(x, bottomY, x + 7, bottomY + 7, 8, 0);
    }
}

/*
 * Draw arrows and a proportional thumb at the window's right edge. The offsets adjust
 * the track ends. Range first and last are indices while visible counts entries.
 */
void army_org_draw_list_scrollbar(ArmyOrgWindow *window, PanelScrollRange *range, s32 top_offset, s32 bottom_offset)
{
    s32 x = window->current[2] - 4;
    s32 top = window->current[1] + top_offset;
    s32 bottom = window->current[3] + bottom_offset;
    s32 track_top = top + 10;
    s32 track_end = bottom - 2;
    float height = track_end - track_top;
    float first = range->first;
    float last = range->last;
    /* A page of N entries spans N minus one intervals on the track. */
    float visible = range->visible - 1;
    s32 thumb_top;
    s32 thumb_bottom;

    /* A last index of zero gives the entire track without dividing by zero. */
    if (last == 0.0f) {
        thumb_top = track_top;
        thumb_bottom = (s32)(thumb_top + height + 0.5f);
    } else {
        /*
         * Round the top first, then measure the visible span from that integer
         * position.
         */
        thumb_top = (s32)(track_top + (first / last) * height + 0.5f);
        thumb_bottom = (s32)(thumb_top + (visible / last) * height + 0.5f);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06004C10);
    if (range->first != 0) {
        army_org_draw_panel_icon(x, top, 0x51);
    }
    /* The first index after the page can still be a valid row when it equals last. */
    if (range->last >= range->first + range->visible) {
        army_org_draw_panel_icon(x, bottom, 0x52);
    }
    if (range->first != 0 || range->first + range->visible <= range->last) {
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_06004BF0);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        PANEL_RECT(x - 1, thumb_top, x + 6, thumb_bottom - 1, 0, 8);
        PANEL_RECT(x - 1, thumb_bottom - 2, x + 6, thumb_bottom, 8, 8);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw the divider with an eight pixel cap on its right end. */
void army_org_draw_horizontal_divider(s32 x0, s32 y, s32 x1) {
    PANEL_RECT(x0, y, x1 - 8, y + 8, 8, 0);
    PANEL_RECT(x1 - 8, y, x1, y + 8, 0, 0);
}

/* === Class sprites and equipment === */
#define SPRITE_IMAGES ((SpritePanelImages *)g_army_org_workspace)

/* Load the indexed 32 by 28 image from the large sprite bank. */
static inline void draw_large_sprite_image(u8 sprite)
{
    u8 *address;
    CombatDrawCommand *base = g_display_list_cursor;
    CombatDrawCommand *mode = base;
    CombatDrawCommand *sync = base + 1;

    g_display_list_cursor = base + 1;
    mode->first = 0xE3001001;
    g_display_list_cursor = base + 2;
    mode->second = 0x8000;
    sync->first = 0xE7000000;
    sync->second = 0;
    address = SPRITE_IMAGES->large;
    army_org_load_8bit_panel_texture(address + 0x200, address + (sprite * 0x380 + 0x400), 32, 28);
}

/* Select the sprite background as the next texture source. */
static inline void load_sprite_background(void)
{
    CombatDrawCommand *base = g_display_list_cursor;
    CombatDrawCommand *mode = base;
    CombatDrawCommand *image = base + 1;
    u32 bank;

    mode->first = 0xE3001001;
    mode->second = 0;
    image->first = 0xFD180000;
    g_display_list_cursor = base + 1;
    bank = (u32)SPRITE_IMAGES->background;
    g_display_list_cursor = base + 2;
    image->second = bank;
}

/* Load the class icon tile at the given byte offset into the icon bank. */
static inline void load_class_icon(u32 offset)
{
    {
        CombatDrawCommand *command = g_display_list_cursor;
        u32 address;

        command->first = 0xFD100000;
        address = (u32)(SPRITE_IMAGES->icon + offset);
        g_display_list_cursor = command + 1;
        command->second = address;
    }
    COMBAT_DRAW_PAIR(0xF5100000, 0x07014060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x077FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5102000, 0x00014060);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC07C);
}

/* Draw the class sprite using class_id for both class lookups. */
void army_org_draw_class_sprite_icon(u8 class_id, s32 x, s32 y)
{
    u8 sprite = class_get_icon_index(class_id, class_id);
    u8 *bank;

    load_sprite_background();
    COMBAT_DRAW_PAIR(0xF5180000, 0x07054150);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0x00054150);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
    /*
     * Size 2 uses the large image. The same size costs two in
     * army_org_get_squad_slot_cost.
     */
    if (class_get_unit_size(class_id, class_id) == 2) {
        load_class_icon(0x3000);
        army_org_draw_panel_icon(x, y, 0x82);
        draw_large_sprite_image(sprite);
        army_org_draw_panel_icon(x + 6, y - 6, 0x83);
    } else {
        class_get_leadership(class_id, class_id);
        /* Table bit 0x80 selects the alternate bank of 16 by 24 images. */
        if (g_class_sprite_table[class_id].flags & 0x80) {
            bank = SPRITE_IMAGES->alternate;
        } else {
            bank = SPRITE_IMAGES->small;
        }
        load_class_icon(0x1000);
        army_org_draw_panel_icon(x, y, 0x82);
        {
            CombatDrawCommand *command = g_display_list_cursor;
            command->first = 0xE3001001;
            g_display_list_cursor = command + 1;
            command->second = 0x8000;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        army_org_load_8bit_panel_texture(bank + 0x200, bank + (sprite * 0x180 + 0x400), 16, 24);
        army_org_draw_panel_icon(x + 10, y - 6, 0x84);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Load the slot background palette at the supplied byte offset. */
static inline void load_equipment_palette(u32 offset)
{
    u8 *palette = ARMY_ORG_PANEL_ASSETS->palette;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette + offset);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Load icon data at 0x200 + (item minus one) * 0x100 in the equipment bank at 0x18. */
static inline void load_icon(u16 item)
{
    CombatDrawCommand *load = g_display_list_cursor;
    u32 base, offset;

    load[0].first = 0xFD500000;
    base = *(u32 *)(g_army_org_workspace + 0x18);
    g_display_list_cursor = load + 1;
    item--;
    offset = ((item & 0xFFFF) << 8) + 0x200;
    load[0].second = base + offset;
    g_display_list_cursor = load + 2;
    load[1].first = 0xF5500000;
    load[1].second = 0x07000000;
    g_display_list_cursor = load + 3;
    load[2].first = 0xE6000000;
    load[2].second = 0;
    g_display_list_cursor = load + 4;
    load[3].first = 0xF3000000;
    load[3].second = 0x0707F400;
    g_display_list_cursor = load + 5;
    load[4].first = 0xE7000000;
    load[4].second = 0;
    g_display_list_cursor = load + 6;
    load[5].first = 0xF5480400;
    load[5].second = 0;
    g_display_list_cursor = load + 7;
    load[6].first = 0xF2000000;
    load[6].second = 0x3C03C;
}

/* Return the player record indexed by the low byte. */
static inline CharacterRecord *lookup_character(s32 player)
{
    return &g_player_character_records[(u8)player].record;
}

/*
 * Draw four equipment positions around the center icons. Member 0xFF leaves the
 * backgrounds empty. A raw zero selects the slot's class default. Resolved IDs control
 * names, icons and comparison highlights without writing back to the character.
 */
void army_org_draw_member_equipment(s32 x, s32 y, s32 member, s32 alpha)
{
    EquipmentDisplay display;
    s32 slot, mask;
    s32 primary, secondary;
    u8 player;
    CharacterRecord *character;
    ArmyOrgPanelAssets *assets;
    CombatDrawCommand *cmd;

    player = member < PLAYER_CHARACTER_TABLE_COUNT ? member : 0;
    secondary = 1;
    primary = 1;
    cmd = g_display_list_cursor;
    assets = ARMY_ORG_PANEL_ASSETS;
    character = lookup_character(player);
    cmd->first = 0xDE000000;
    cmd->second = (u32)D_801EE7E8.squad;
    g_display_list_cursor = cmd + 1;
    army_org_load_4bit_panel_texture(assets->palette + 0x3E0, assets->image + 0x34C8, 16, 16, 2);
    army_org_draw_panel_icon(x + 90, y + 6, 0x13);
    army_org_draw_panel_icon(x + 160, y + 6, 0x13);
    army_org_draw_panel_icon(x + 90, y + 32, 0x13);
    army_org_draw_panel_icon(x + 160, y + 32, 0x13);

    if (member != 255) {
        /*
         * Raw slots use member directly. Inspection callers supply row zero for
         * soldiers.
         */
        display.items[0] = g_player_character_records[member].record.equipment_slot_0;
        display.items[1] = g_player_character_records[member].record.equipment_slot_1;
        display.items[2] = g_player_character_records[member].record.equipment_slot_2;
        display.items[3] = g_player_character_records[member].record.equipment_slot_3;
        /* Only records 1 through 99 replace the initial class pair (1, 1). */
        if ((u32)(member - 1) < 99) {
            primary = character->primary_class_id;
            secondary = character->secondary_class_id;
        } else {
            primary = 1;
        }
        for (slot = 0; slot < 4; slot++) {
            u16 item = display.items[slot];

            if (item == 0) {
                item = g_army_org_default_equipment_getters[slot]((u8)primary, (u8)secondary);
            }
            display.items[slot] = item;
            display.names[slot] = equipment_get_name(item);
        }
    }

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, alpha < 129 ? (alpha | ~0xFF) : -128);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)ARMY_ORG_PANEL_ASSETS->image + 0x5B48);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000240);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x240);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
    /* Class lock bits 1, 2, 4 and 8 follow the four slots in order. */
    for (mask = 1, slot = 0; slot < 4; slot++, mask *= 2) {
        s32 dx, dy, left, top, right, bottom;

        /*
         * Palette offsets distinguish unlocked gear (0x8C0), empty (0x900) and locked
         * gear (0x8E0).
         */
        if (member != 255 && display.items[slot] && !(class_get_equipment_slot_lock_mask((u8)primary, (u8)secondary) & mask)) {
            load_equipment_palette(0x8C0);
        } else if (member == 255 || !display.items[slot]) {
            load_equipment_palette(0x900);
        } else {
            load_equipment_palette(0x8E0);
        }
        dx = (slot & 1) * 174;
        dy = (slot / 2) * 26;
        left = dx + 2;
        top = dy + 6;
        right = dx + 90;
        bottom = dy + 22;
        army_org_draw_scaled_strip_row_0(x + left, y + top, x + right, y + bottom);
    }

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    army_org_panel_set_alpha(alpha);
    if (member != 255) {
        u32 icon_table;
        u8 *work;

        slot = 0;
        do {
            if (display.items[slot] != 0) {
                s32 name_x, name_y, width;

                if (slot & 1) {
                    name_x = x + 177;
                } else {
                    width = func_0005148c(display.names[slot]) - 90;
                    name_x = x - width;
                }
                if (slot / 2) {
                    name_y = y + 33;
                } else {
                    name_y = y + 7;
                }
                /*
                 * Comparison byte 1 highlights effective equipment differing from its
                 * default.
                 */
                if (g_army_org_workspace[0x9F] == 1 &&
                    display.items[slot] != (u16)g_army_org_default_equipment_getters[slot]((u8)primary, (u8)secondary)) {
                    s32 dx = (slot & 1) * 158 + 2;
                    s32 dy = (slot / 2) * 26 + 6;
                    s32 left = x + dx;
                    s32 top = y + dy;
                    army_org_draw_blue_highlight(left, top, left + 104, top + 16, alpha);
                    func_00050604();
                    {
                        CombatDrawCommand *load = g_display_list_cursor;
                        u8 *palette = D_06000080;
                        g_display_list_cursor = load + 1;
                        load[0].first = 0xFD100000;
                        load[0].second = (u32)palette;
                        g_display_list_cursor = load + 2;
                        load[1].first = 0xE8000000;
                        load[1].second = 0;
                        g_display_list_cursor = load + 3;
                        load[2].first = 0xF5000100;
                        load[2].second = 0x07000000;
                        g_display_list_cursor = load + 4;
                        load[3].first = 0xE6000000;
                        load[3].second = 0;
                        g_display_list_cursor = load + 5;
                        load[4].first = 0xF0000000;
                        load[4].second = 0x0703C000;
                        g_display_list_cursor = load + 6;
                        load[5].first = 0xE7000000;
                        load[5].second = 0;
                    }
                }
                func_0004ef34(display.names[slot], name_x, name_y);
                func_00050614();
            }
            slot++;
        } while (slot < 4);
        {
            CombatDrawCommand *load;
            load = g_display_list_cursor;
            work = g_army_org_workspace;
            load[0].first = 0xE3001001;
            load[0].second = 0x8000;
            g_display_list_cursor = load + 1;
            icon_table = ((u32 *)work)[6];
            g_display_list_cursor = load + 2;
            load[1].first = 0xFD100000;
            load[1].second = icon_table;
            g_display_list_cursor = load + 3;
            load[2].first = 0xE8000000;
            load[2].second = 0;
            g_display_list_cursor = load + 4;
            load[3].first = 0xF5000100;
            load[3].second = 0x07000000;
            g_display_list_cursor = load + 5;
            load[4].first = 0xE6000000;
            load[4].second = 0;
            g_display_list_cursor = load + 6;
            load[5].first = 0xF0000000;
            load[5].second = 0x073FC000;
            g_display_list_cursor = load + 7;
            load[6].first = 0xE7000000;
            load[6].second = 0;
        }
        for (slot = 0; slot < 4; slot++) {
            if (display.items[slot] != 0) {
                s32 icon_x, icon_y;

                if (slot & 1) {
                    icon_x = x + 160;
                } else {
                    icon_x = x + 90;
                }
                if (slot / 2) {
                    icon_y = y + 32;
                } else {
                    icon_y = y + 6;
                }
                load_icon(display.items[slot]);
                army_org_draw_panel_icon(icon_x, icon_y, 0x1B);
            }
        }
    }
}

/* === Alignment and movement indicators === */
/*
 * Select one of seven gauge frames. Integer bands start at 0, 15, 29, 43, 58, 72 and
 * 86. The upper clamp keeps alignment 100 in frame 6.
 */
void army_org_draw_alignment_gauge(s32 x, s32 y, u8 value) {
    u16 frame = value / (100.0f / 7.0f);
    if (frame >= 7) {
        frame = 6;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06004830);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(SPRITE_IMAGES->frames + frame * 256));
    COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C03C);
    army_org_draw_panel_icon(x, y, 9);
    COMBAT_DRAW_PAIR(0xD7000000, 0x80008000);
}

/* Draw the base alone for zero. Other indices start at 1 on a three column sheet. */
void army_org_draw_movement_type_icon(u8 index, s32 x, s32 y) {
    s32 frame = index - 1;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x80, ARMY_ORG_PANEL_ASSETS->image + 0x5D0, 0x10, 0xC, 2);
    army_org_draw_panel_icon(x, y, 0x4F);
    if (index == 0) {
        return;
    }
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x400, ARMY_ORG_PANEL_ASSETS->image + 0x3548, 0x40, 0x24, 2);
    PANEL_RECT(x + 10, y, x + 0x1B, y + 0xC, frame % 3 * 17, frame / 3 * 12);
}

/*
 * Draw a legion formation and mark a squad slot from 0 through 4. Indices 0 and 1 share
 * the first of eight rows. On unpack, capacity is one plus the number of soldier groups
 * in the squad at slot 0. Each group counts once regardless of HP.
 */
void army_org_draw_legion_formation_marker(s32 x, s32 y, u16 index, s32 selection) {
    Mark87 marks = D_801EF900;
    s32 row;
    s32 overrideSelection;
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    /*
     * For placement rules see army_org_update_legion_slot_swap_menu. Slot 0 needs a
     * commander, slot 3 requires slot 1 and slot 4 requires slot 2. D_801EF900 supplies
     * only the marker positions.
     */
    row = 0;
    if (index != 0) {
        row = index - 1;
    }
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x360, ARMY_ORG_PANEL_ASSETS->image + 0x1248 + row * 0x80, 0x10, 0x10, 2);
    army_org_draw_panel_icon(x, y, 0x21);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x1A0, ARMY_ORG_PANEL_ASSETS->image + 0x1648, 0x10, 4, 2);
    overrideSelection = 0;
    /*
     * In mode 1 a nonzero halfword at 0x1A8 overrides the slot using one based
     * numbering.
     */
    if (((StatPanelResources *)g_army_org_workspace)->field_1A8 != 0 && g_army_org_workspace[0x9A] == 1) {
        overrideSelection = 1;
        selection = ((StatPanelResources *)g_army_org_workspace)->field_1A8 - 1;
    }
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x1A0, ARMY_ORG_PANEL_ASSETS->image + 0x1648, 0x10, 4, 2);
    /* An overridden marker is visible only when counter bit 0x08 is set. */
    overrideSelection &= -((((StatPanelResources *)g_army_org_workspace)->field_12C & 8) == 0);
    if ((overrideSelection == 0) & ((u16)selection < 5)) {
        /* Each byte encodes three times the high nibble in X and the low nibble in Y. */
        s32 value = marks.v[row][(u16)selection];
        army_org_draw_panel_icon((x + (value >> 4) * 3), y + (value & 0xF), 0x3B);
    }
}

/* Draw eight pixel borders using separate textures for the upper and lower edges. */
void army_org_draw_panel_border(s32 left, s32 top, s32 right, s32 bottom)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette, ARMY_ORG_PANEL_ASSETS->image, 16, 8, 7);
    PANEL_RECT(left, top, right - 8, top + 8, 8, 0);
    PANEL_RECT(left, top, left + 8, bottom, 8, 0);
    PANEL_RECT(right - 8, top, right, bottom, 0, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 64));
    COMBAT_DRAW_PAIR(0xF5500000, 0x0708C240);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0701F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x8C240);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C01C);
    PANEL_RECT(left, bottom - 8, right, bottom, 8, 0);
    PANEL_RECT(right - 8, bottom - 8, right, bottom, 0, 0);
}

/* === Pack slots and stat totals === */
/* Select the palette at the start of the item icon bank at workspace offset 0x1C. */
static inline void load_item_colors(void)
{
    CombatDrawCommand *mode = g_display_list_cursor;
    u8 *bank;
    mode->first = 0xE3001001;
    mode->second = 0x8000;
    bank = *(u8 **)(g_army_org_workspace + 0x1C);
    g_display_list_cursor = mode + 1;
    {
        CombatDrawCommand *image = g_display_list_cursor;
        image->second = (u32)bank;
        g_display_list_cursor = image + 1;
        image->first = 0xFD100000;
        COMBAT_DRAW_PAIR(0xE8000000, 0);
    }
}

/* Select a 256 byte item tile after the 512 byte palette. */
static inline void load_item_texture(u16 item)
{
    u8 *bank;
    u16 tile = item - 1;
    CombatDrawCommand *image = g_display_list_cursor;
    image->first = 0xFD500000;
    bank = *(u8 **)(g_army_org_workspace + 0x1C);
    g_display_list_cursor = image + 1;
    image->second = (u32)(bank + ((u32)tile * 256 + 512));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
}

/*
 * Draw the workspace squad's pack in two staggered rows of five. During unpack, the
 * class capacity sum replaces the initial count of nonzero items. Recheck the ten
 * halfword slots and the ten saved item bytes before raising that sum.
 */
void army_org_draw_squad_item_icons(u16 squad_index, s32 x, s32 y)
{
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
    s32 slot;
    s32 icon_x;
    s32 icon_y;
    s32 column_x, offset;
    s32 count;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0,
                  ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16, 16, 2);
    /*
     * Both passes trust item_count. The first draws a frame even for a vacant slot.
     * army_org_update_squad_item_capacity sums contributions over occupied cells and
     * releases reservations past the new limit without clamping the sum to ten.
     */
    count = ARMY_ORG_WORKSPACE->squads[squad_index].item_count;
    for (slot = 0; slot < count; slot++) {
        column_x = (slot % 5) * 17;
        if (slot < 5) {
            offset = column_x + 8;
            icon_x = x + offset;
        } else {
            offset = column_x - 11;
            icon_x = x + offset;
        }

        if (slot < 5) {
            army_org_draw_panel_icon(icon_x, y, 19);
        } else {
            army_org_draw_panel_icon(icon_x, y + 17, 19);
        }
    }
    load_item_colors();
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    /* The second pass skips zero IDs and preserves gaps between icons. */
    for (slot = 0; slot < count; slot++) {
        if (squad->items[slot] != 0) {
            s32 column_index = slot - (slot / 5) * 5;
            column_x = column_index * 16;
            column_x += column_index;
            if (slot < 5) {
                offset = column_x + 8;
                icon_x = x + offset;
            } else {
                offset = column_x - 11;
                icon_x = x + offset;
            }
            icon_y = y;
            if (slot >= 5) {
                icon_y = y + 17;
            }

            load_item_texture(squad->items[slot]);
            army_org_draw_panel_icon(icon_x, icon_y, 0x1B);
        }
    }
}

/* === Member stat comparison === */
/* Draw the six character stats and optionally mark equipment adjustment changes. */
void army_org_draw_member_stat_totals(s32 x, s32 y, u8 table_mode, s32 character_index)
{
    StatPanelResources *setup_resources = (StatPanelResources *)g_army_org_workspace;
    StatPanelResources *resources;
    CombatDrawCommand *commands;
    u32 load_block;
    u32 set_tile;
    u32 tile_size;
    u32 size_opcode;
    u32 image;
    u8 original_index = character_index;
    u8 selected_index;
    CharacterRecord *record;
    s32 comparison_x;

    army_org_load_4bit_panel_texture((void *)(setup_resources->assets.palette + 0x3A0), (void *)(setup_resources->assets.image + 0x2F48), 32, 48, 2);
    army_org_draw_panel_icon(x, y - 1, 14);

    load_block = 0x073FF200;
    set_tile = 0xF5400800;
    commands = gTitleCardDisplayListCursor;
    resources = (StatPanelResources *)g_army_org_workspace;
    tile_size = 0x000FC0FC;
    commands[0].first = 0xDE000000;
    commands[0].second = (u32)D_060047A0;
    commands[1].first = 0xFD500000;
    image = (u32)resources->assets.image;
    /* Preserve the intermediate display-list cursor updates. */
    gTitleCardDisplayListCursor = commands + 1;
    gTitleCardDisplayListCursor = commands + 2;
    gTitleCardDisplayListCursor = commands + 3;
    commands[2].first = 0xF5500000;
    commands[2].second = 0x07000000;
    gTitleCardDisplayListCursor = commands + 4;
    commands[3].first = 0xE6000000;
    gTitleCardDisplayListCursor = commands + 5;
    commands[4].first = 0xF3000000;
    gTitleCardDisplayListCursor = commands + 6;
    commands[5].first = 0xE7000000;
    gTitleCardDisplayListCursor = commands + 7;
    gTitleCardDisplayListCursor = commands + 8;
    /* Complete the texture-load packet in retail store order. */
    size_opcode = 0xF2000000;
    ((volatile CombatDrawCommand *)commands)[3].second = 0;
    ((volatile CombatDrawCommand *)commands)[4].second = load_block;
    ((volatile CombatDrawCommand *)commands)[5].second = 0;
    ((volatile CombatDrawCommand *)commands)[6].first = set_tile;
    ((volatile CombatDrawCommand *)commands)[6].second = 0;
    ((volatile CombatDrawCommand *)commands)[7].first = size_opcode;
    ((volatile CombatDrawCommand *)commands)[7].second = tile_size;
    commands[1].second = image + 0x948;

    /* An empty selection keeps the panel art and skips the numbers. */
    if (original_index == 0xFF) {
        return;
    }
    /* Preserve the original byte while applying the retail row-zero fallback. */
    character_index &= -(original_index < 100);
    selected_index = character_index;
    /* Table mode zero selects player records, other values select scenario records. */
    if ((u8)table_mode == 0) {
        record = &g_player_character_records[(u8)selected_index].record;
    } else {
        record = &g_scenario_character_records[(u8)selected_index];
    }

    /*
     * Each total is the stored stat plus its signed preview bonus, capped only above at
     * 999. The six indices follow strength, vitality, intelligence, mentality, agility
     * and dexterity.
     */
    if (((StatPanelResources *)g_army_org_workspace)->show_adjustment_delta == 0) {
        s32 plain_x;
        s32 value;

        /* Keep the byte-to-word index conversion local to this draw path for KMC. */
        selected_index = (u8)selected_index;
        value = func_00090e40(record->strength + army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 0), 999);
        plain_x = x + 24;
        army_org_draw_signed_digits(plain_x, y, value, -3);

        value = func_00090e40(record->vitality + army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 1), 999);
        army_org_draw_signed_digits(plain_x, y + 8, value, -3);

        value = func_00090e40(record->intelligence + army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 2), 999);
        army_org_draw_signed_digits(plain_x, y + 16, value, -3);

        value = func_00090e40(record->mentality + army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 3), 999);
        army_org_draw_signed_digits(plain_x, y + 24, value, -3);

        value = func_00090e40(record->agility + army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 4), 999);
        army_org_draw_signed_digits(plain_x, y + 32, value, -3);

        value = func_00090e40(record->dexterity + army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 5), 999);
        army_org_draw_signed_digits(plain_x, y + 40, value, -3);
    } else {
        s16 adjustment;
        s32 value;

        /* Keep the byte-to-word index conversion local to this draw path for KMC. */
        selected_index = (u8)selected_index;
        /*
         * A nonzero byte at 0x9F colors each number by default bonus minus preview
         * bonus. The displayed total still uses the preview bonus.
         */
        adjustment = army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 0);
        army_org_load_difference_palette(army_org_sum_class_equipment_stat_bonus((u8)table_mode, selected_index, 0) - adjustment);
        value = func_00090e40(record->strength + adjustment, 999);
        comparison_x = x + 24;
        army_org_draw_signed_digits(comparison_x, y, value, -3);

        adjustment = army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 1);
        army_org_load_difference_palette(army_org_sum_class_equipment_stat_bonus((u8)table_mode, selected_index, 1) - adjustment);
        value = func_00090e40(record->vitality + adjustment, 999);
        army_org_draw_signed_digits(comparison_x, y + 8, value, -3);

        adjustment = army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 2);
        army_org_load_difference_palette(army_org_sum_class_equipment_stat_bonus((u8)table_mode, selected_index, 2) - adjustment);
        value = func_00090e40(record->intelligence + adjustment, 999);
        army_org_draw_signed_digits(comparison_x, y + 16, value, -3);

        adjustment = army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 3);
        army_org_load_difference_palette(army_org_sum_class_equipment_stat_bonus((u8)table_mode, selected_index, 3) - adjustment);
        value = func_00090e40(record->mentality + adjustment, 999);
        army_org_draw_signed_digits(comparison_x, y + 24, value, -3);

        adjustment = army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 4);
        army_org_load_difference_palette(army_org_sum_class_equipment_stat_bonus((u8)table_mode, selected_index, 4) - adjustment);
        value = func_00090e40(record->agility + adjustment, 999);
        army_org_draw_signed_digits(comparison_x, y + 32, value, -3);

        adjustment = army_org_sum_preview_stat_bonus((u8)table_mode, selected_index, 5);
        army_org_load_difference_palette(army_org_sum_class_equipment_stat_bonus((u8)table_mode, selected_index, 5) - adjustment);
        value = func_00090e40(record->dexterity + adjustment, 999);
        army_org_draw_signed_digits(comparison_x, y + 40, value, -3);
    }
}

/* === Squad and member summaries === */
/*
 * Draw the squad at workspace index, including its leader name, strategy, movement,
 * legion position and available pack slots. Index 0xFF takes the empty path. The lock
 * overlay uses the squad flags supplied by the workspace.
 */
void army_org_draw_squad_summary(u8 index, s32 x, s32 y, s32 alpha)
{
    s32 squad_index = index;
    /* The empty-slot index can reach this point. Only populated slots are dereferenced. */
    u32 squad_address = (u32)ARMY_ORG_WORKSPACE->squads + squad_index * sizeof(ArmyOrgSquad);
    const ArmyOrgSquad *squad = (const ArmyOrgSquad *)squad_address;

    if (squad_index != ARMY_ORG_EMPTY_SLOT && (squad->flags & ARMY_ORG_FLAG_LOCKED)) {
        army_org_draw_locked_panel_overlay(x + 76, y + 2, alpha);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    army_org_draw_panel_icon(x + 4, y + 4, 4);
    army_org_draw_panel_icon(x + 23, y + 4, 0);
    army_org_draw_panel_icon(x + 4, y + 22, 5);
    if (squad_index == ARMY_ORG_EMPTY_SLOT) {
        /*
         * The empty row passes 0xFF through to the movement helper, which skips only
         * zero.
         */
        army_org_draw_movement_type_icon(ARMY_ORG_EMPTY_SLOT, x + 237, y + 20);
    } else {
        /* Strip the high bit from the displayed number. */
        army_org_draw_signed_digits(x + 40, y + 4, squad->number & 0x7F, 2);
        /*
         * On refresh, army_org_get_squad_movement_type collects up to five movement
         * values in cell order and pads with zeroes. army_resolve_squad_movement_type
         * returns the first of seven D_80186FBC entries present in those five, or 7 on
         * a miss.
         */
        army_org_draw_movement_type_icon(squad->field_1D, x + 237, y + 20);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x420,
                  ARMY_ORG_PANEL_ASSETS->image + 0x39C8, 64, 16, 2);
    {
        CombatDrawCommand *command = g_display_list_cursor;
        u32 image = (u32)(ARMY_ORG_PANEL_ASSETS->palette + 0x440);
        g_display_list_cursor = command + 1;
        command->first = 0xFD100000;
        command->second = image;
    }

    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_draw_panel_icon(x + 80, y + 2, 0x18);

    if (squad_index != ARMY_ORG_EMPTY_SLOT && squad->legion != ARMY_ORG_EMPTY_SLOT) {
        ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[squad->legion];
        s32 slot;
        /* A miss leaves slot at 5, outside the marker range unless overridden. */
        for (slot = 0; slot < 5; slot++) {
            if (legion->squads[slot] == squad_index) {
                break;
            }
        }
        army_org_draw_legion_formation_marker(x + 60, y + 2, legion->field_07, (u16)slot);
    }
    if (squad_index != ARMY_ORG_EMPTY_SLOT) {
        army_org_draw_squad_item_icons(squad_index, x + 162, y + 1);
        func_0004ef34(func_00040F70(squad->field_1E), x + 96, y + 2);
        /*
         * The leader byte selects a formation cell. Its contents index the player
         * table. Unpacking obtains this cell from the first saved member position.
         */
        func_0004ef34(&g_player_character_records[squad->members[squad->leader]], x + 42, y + 18);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Load the number sheet used by the compact summary. */
static inline void load_panel_numbers(void)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
}

/* Use the gauge bands for icons 10 (0 to 1), 11 (2 to 4) and 12 (5 to 6). */
static inline void draw_alignment_mark(s32 x, s32 y, u8 alignment)
{
    u16 band = alignment / (100.0f / 7.0f);
    s32 icon;

    if (band > 6) {
        band = 6;
    }
    switch (band) {
        case 0:
        case 1:
            icon = 10;
            break;
        case 5:
        case 6:
            icon = 12;
            break;
        default:
            icon = 11;
            break;
    }
    /* The two's complement expression shifts the mark by 12 minus twice the band. */
    army_org_draw_panel_icon(x + (~(band * 2 - 12) + 1), y + 8, icon);
}

/* Skip leadership zero and use a distinct palette for leadership 2. */
static inline void draw_leadership_icon(s32 x, s32 y, s32 primary, s32 secondary)
{
    s32 badge = class_get_leadership(primary, secondary);
    if (badge) {
        ArmyOrgPanelAssets *assets;
        u8 *palette;

        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        assets = ARMY_ORG_PANEL_ASSETS;
        palette = assets->palette + 0x40;
        if (badge == 2) {
            palette = assets->palette + 0x60;
        }
        army_org_load_4bit_panel_texture(palette, assets->image + ((badge << 7) + 0x450), 16, 16, 2);
        army_org_draw_panel_icon(x, y, 13);
    }
}

/* Draw current and maximum HP as separate three digit fields. */
static inline void draw_hp(s32 x, s32 y, u16 hp, u16 maximum)
{
    army_org_draw_panel_icon(x, y, 2);
    army_org_draw_signed_digits(x + 20, y, hp, -3);
    army_org_draw_panel_icon(x + 42, y, 7);
    army_org_draw_signed_digits(x + 50, y, maximum, -3);
}

/* Draw the footer tile below the capacity field. */
static inline void draw_member_footer(s32 x, s32 y)
{
    CombatDrawCommand *cmd = g_display_list_cursor;
    ArmyOrgPanelAssets *assets = ARMY_ORG_PANEL_ASSETS;

    cmd[0].first = 0xE7000000;
    cmd[0].second = 0;
    g_display_list_cursor = cmd + 1;
    cmd[1].first = 0xD7000002;
    cmd[1].second = 0x80008000;
    g_display_list_cursor = cmd + 2;
    army_org_load_4bit_panel_texture(assets->palette + 0x2E0, assets->image + 0x27A8, 16, 8, 2);
    army_org_draw_panel_icon(x, y, 0x4D);
}

/* Index the element palette in 32 byte steps and image in 128 byte steps. */
static inline void draw_element(s32 x, s32 y, s32 element)
{
    CombatDrawCommand *cmd = g_display_list_cursor;
    ArmyOrgPanelAssets *assets = ARMY_ORG_PANEL_ASSETS;
    cmd->first = 0xDE000000;
    cmd->second = (u32)D_801EE7E8.squad;
    g_display_list_cursor = cmd + 1;
    army_org_load_4bit_panel_texture(assets->palette + ((element << 5) + 0x1E0),
                  assets->image + ((element << 7) + 0x1868), 16, 80, 2);
    army_org_draw_panel_icon(x, y, 0x54);
}

/*
 * Draw the low byte of index as a character, soldier group or empty row. Characters
 * show field_34, level, experience and their class contribution to pack capacity.
 * Soldier groups use class pair (1, 1) and record zero's element, but their own HP.
 */
void army_org_draw_member_summary(s32 index, s32 x, s32 y, s32 alpha)
{
    s32 class_id;
    s32 alternate_id;
    s32 primary, secondary;
    s32 squad;
    s32 character_top;
    s32 soldier_top;
    s32 empty_top;
    s32 member;
    s32 marker_x;
    s32 marker_y;
    s32 slot;
    ArmyOrgMember *entry;
    ArmyOrgPanelAssets *marker_assets;
    ArmyOrgPanelAssets *assets;
    ArmyOrgLegion *legion;
    CharacterRecord56 *character;
    s16 squad_member;

    member = index & 0xFF;
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
        alternate_id = 1;
        class_id = 1;
        character = g_player_character_records;
    } else {
        character = &g_player_character_records[member];
        class_id = character->record.primary_class_id;
        alternate_id = character->record.secondary_class_id;
    }
    /*
     * The empty sentinel shares the class fallback and returns before the soldier path.
     */
    if (member == ARMY_ORG_EMPTY_SLOT) {
        army_org_draw_empty_panel_overlay(x + 104, y + 33, alpha, 0);
        draw_element(x + 14, y + 18, 0);
        empty_top = y + 4;
        load_panel_numbers();
        army_org_draw_panel_icon(x + 2, empty_top, 0);
        army_org_draw_panel_icon(x + 88, empty_top, 1);
        army_org_draw_panel_icon(x + 124, empty_top, 3);
        army_org_draw_panel_icon(x + 198, empty_top, 2);
        army_org_draw_panel_icon(x + 240, empty_top, 7);
        army_org_draw_movement_type_icon(0xFFU, x + 237, y + 20);
        draw_member_footer(x + 168, y + 3);
        return;
    }
    if (ARMY_ORG_WORKSPACE->members[member].flags & 0x10) {
        army_org_draw_locked_panel_overlay(x + 96, y, alpha);
    }
    /*
     * Secondary class 1 skips the gauge background and leadership badge here. Character
     * rows still draw the separate alignment mark below.
     */
    if (alternate_id != 1) {
        army_org_draw_alignment_gauge(x + 32, y + 18, character->record.alignment);
        draw_leadership_icon(x + 2, y + 17, class_id, alternate_id);
    }
    draw_element(x + 14, y + 18, character->record.element);
    assets = ARMY_ORG_PANEL_ASSETS;
    squad_member = member;
    entry = &((ArmyOrgWorkspace *)assets)->members[squad_member];
    army_org_load_4bit_panel_texture(assets->palette + 0x420, assets->image + 0x39C8, 0x40U, 0x10U, 2U);
    marker_x = x + 64;
    marker_y = y + 1;
    /* Member flag 0x08 shows squad assignment. Bit 0x20 adds the legion slot lookup. */
    if (entry->flags & 8) {
        marker_assets = ARMY_ORG_PANEL_ASSETS;
        army_org_load_4bit_panel_texture(marker_assets->palette + 0x420, marker_assets->image + 0x39C8, 0x40U, 0x10U, 2U);
        army_org_draw_panel_icon(marker_x, marker_y, 0x17);
        if (entry->flags & 0x20) {
            squad = army_org_find_member_squad(squad_member) & 0xFF;
            legion = &ARMY_ORG_WORKSPACE->legions[(u8)army_org_find_squad_legion(squad)];
            for (slot = 0; slot < 5; slot++) {
                if (legion->squads[slot] == squad) {
                    break;
                }
            }
            army_org_draw_legion_formation_marker(marker_x - 20, marker_y, legion->field_07, (u16)slot);
        }
    }
    load_panel_numbers();
    if (member < PLAYER_CHARACTER_TABLE_COUNT) {
        draw_alignment_mark(x + 32, y + 18, character->record.alignment);
        character_top = y + 4;
        army_org_draw_panel_icon(x + 2, character_top, 0);
        army_org_draw_panel_icon(x + 88, character_top, 1);
        army_org_draw_panel_icon(x + 124, character_top, 3);
        draw_hp(x + 198, character_top, character->record.hp, character->record.max_hp);
        army_org_draw_signed_digits(x + 19, character_top, (s32)character->field_34, 2);
        army_org_draw_signed_digits(x + 103, character_top, (s32)character->record.level, 0);
        army_org_draw_signed_digits(x + 143, character_top, (s32)character->experience, 0);
        army_org_draw_signed_digits(x + 178, character_top, class_get_item_capacity(class_id, alternate_id), 1);
    } else {
        soldier_top = y + 4;
        /*
         * The helper subtracts maximum HP divided by three with integer truncation at
         * least once and at most three times, even when current HP is zero.
         */
        army_org_draw_signed_digits(x + 8, soldier_top, army_org_count_soldiers_from_hp((u8)member), 1);
        army_org_draw_panel_icon(x + 19, soldier_top, 7);
        army_org_draw_signed_digits(x + 31, soldier_top, 3, 1);
        /*
         * This row prints a literal 1. The capacity updater instead queries class pair
         * (1, 1) for each soldier group.
         */
        army_org_draw_signed_digits(x + 178, soldier_top, 1, 1);
        draw_hp(x + 198, soldier_top, g_player_soldier_hp_table[member], D_80190F82.pool.maximum);
    }

    primary = (u8)class_id;
    secondary = (u8)alternate_id;
    army_org_draw_movement_type_icon(class_get_movement_type(primary, secondary), x + 237, y + 20);
    draw_member_footer(x + 168, y + 3);
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
        func_0004ef34(D_801EE4E8, x + 54, y + 19);
        func_0004ef34((void *)class_get_name(primary, secondary), x + 148, y + 19);
    } else {
        func_0004ef34(character->record.name, x + 54, y + 19);
        func_0004ef34((void *)class_get_name(primary, secondary), x + 148, y + 19);
    }
}

/* === Menu rows and sprite strips === */
#define LOAD_BORDER_TEXTURE(image) { \
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(image)); \
    COMBAT_DRAW_PAIR(0xF5500000, 0x0708C240); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x0701F800); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5400200, 0x0008C240); \
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C01C); \
}

/* Draw a 16 pixel row and frame using one of the three border palette offsets. */
void army_org_draw_bordered_menu_row(PanelBorderAssets *assets, s32 left, s32 top, s32 width, u8 palette)
{
    PanelBorderPalettes colors = D_801EF928;
    s32 right = left + width;
    s32 bottom = top + 16;

    army_org_load_4bit_panel_texture(assets->palette + colors.offsets[palette], assets->image + 0x140, 16, 16, 5);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(right * 4, 12, 12) | COMBAT_DRAW_FIELD(bottom * 4, 0, 12),
                     COMBAT_DRAW_FIELD(left * 4, 12, 12) | COMBAT_DRAW_FIELD(top * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    LOAD_BORDER_TEXTURE(assets->image + 0x1C0);
    PANEL_RECT(left - 4, top - 4, right, top + 4, 8, 0);
    PANEL_RECT(left - 4, top - 4, left + 4, bottom, 8, 0);
    PANEL_RECT(right - 4, top - 4, right + 4, bottom, 0, 0);
    LOAD_BORDER_TEXTURE(assets->image + 0x200);
    PANEL_RECT(left - 4, bottom - 4, right, bottom + 4, 8, 0);
    PANEL_RECT(right - 4, bottom - 4, right + 4, bottom + 4, 0, 0);
}

#define LOAD_PANEL_PALETTE(address) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(address)); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/*
 * Draw the sort key and direction at visible row plus first. A nonzero list selects a
 * roster group directly. Inventory uses the active tab code minus one. Selection
 * affects position and palette without reordering records here.
 */
void army_org_draw_sort_criterion_row(PanelBorderAssets *assets, PanelMenuSelection *selection, u8 list, s32 row, s32 x, s32 y)
{
    s32 adjustment = 0, palette;
    u8 label, flags;
    s8 *text;
    s32 index;

    if (list) {
        u8 group = g_army_org_workspace[0x9D];
        label = D_80193A51[group].values[row + selection->first];
        flags = D_80193A51[group].flags[row + selection->first];
    } else {
        index = row + selection->first;
        label = D_801939E9[(u8)((g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] - 1)].values[index];
        flags = D_801939E9[(u8)((g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] - 1)].flags[index];
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    row += selection->first;
    /* The cursor wins if it coincides with the saved position in mode 5. */
    if (row == selection->cursor) {
        palette = 1;
        if (g_army_org_workspace[0x9A] != 0) adjustment = 4;
    } else {
        palette = 0;
        if (row == selection->alternate && g_army_org_workspace[0x9A] == 5) {
            palette = 2;
            adjustment = 4;
        }
    }
    x += adjustment;
    army_org_draw_bordered_menu_row(assets, x, y, 72, palette);
    army_org_load_4bit_panel_texture(assets->palette + 0x80, assets->image + 0x240, 16, 64, 1);
    /* The direction bit and its inverse select opposing tiles. */
    PANEL_RECT(x + 40, y, x + 56, y + 16, 0, (flags & 1) * 16);
    {
        u8 *palette_image = assets->palette + 0xA0;
        LOAD_PANEL_PALETTE(palette_image);
    }
    PANEL_RECT(x + 56, y, x + 72, y + 16, 0, ((~flags & 1) * 16) + 32);
    if (palette) {
        func_00050604();
        LOAD_PANEL_PALETTE(D_06000080);
    }
    if (list == 0) {
        text = D_801EE3C8[label];
    } else {
        text = D_801EE3E0[label];
    }
    func_0004ef34(text, (u32)strlen(text) < 5 ? x + 8 : x + 4, y);
    func_00050614();
}

#define WORDS_PER_LINE(w) (1 > (w) / 8 ? 1 : (w) / 8)
#define LOAD_COUNT(w, h) ((((w) * (h) + 1) >> 1) - 1)
#define DXT(w) ((2048 + WORDS_PER_LINE(w) - 1) / WORDS_PER_LINE(w))
#define RECT_FIRST(x, y) ((0xE4000000 | COMBAT_DRAW_FIELD((x) * 4, 12, 12)) | COMBAT_DRAW_FIELD((y) * 4, 0, 12))

/* Draw a nonzero frame index in strips of at most 2048 image bytes. */
void army_org_draw_sprite_frame_strips(s32 x, s32 y, u8 index)
{
    s16 width, height, strip;
    s32 row, final_strips;
    u32 image_offset;

    if (index != 0) {
        index--;
        image_offset = D_801EEDA8[index];
        width = D_801EEDD4[index][0];
        height = D_801EEDD4[index][1];
        row = 0;
        final_strips = 0;
        strip = 2048 / width;
        do {
            {
                CombatDrawCommand *command = g_display_list_cursor;
                u32 address;
                command->first = 0xFD500000;
                address = SPRITE_IMAGES->frame_bank + image_offset + width * row;
                g_display_list_cursor = command + 1;
                command->second = address;
            }
            COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 |
                COMBAT_DRAW_FIELD(LOAD_COUNT(width, strip) < 2047 ? LOAD_COUNT(width, strip) : 2047, 12, 12) |
                COMBAT_DRAW_FIELD(DXT(width), 0, 12));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480000 | COMBAT_DRAW_FIELD((width + 7) >> 3, 9, 9), 0x00080200);
            COMBAT_DRAW_PAIR(0xF2000000,
                COMBAT_DRAW_FIELD((width - 1) * 4, 12, 12) | COMBAT_DRAW_FIELD((strip - 1) * 4, 0, 12));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(RECT_FIRST(x + width, y + row + strip),
                COMBAT_DRAW_FIELD(x * 4, 12, 12) | COMBAT_DRAW_FIELD((y + row) * 4, 0, 12));
            COMBAT_DRAW_PAIR(0xE1000000, 0);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            row += strip;
            if (strip >= height - row) {
                strip = height - row;
                final_strips++;
            }
        } while (final_strips < 2);
    }
}
