/*
 * Army organization inventory, sorting, trade and squad comparison windows.
 * InventoryRange at workspace 0x1BDA selects a stock index from the halfwords at
 * 0x1BEE. The tab at 0x9D selects a code from 0x1E00, with equipment below 7 and items
 * from 7 up. Keep list prices, order limits and transaction writers in sync. For
 * formation changes check both the preview in func_000C0EDC and the later squad
 * refresh.
 */
#include "common/bcopy.h"
#include "common/ob64_runtime_strings.h"
#include "game/army_org.h"
#include "game/army_org_class_panel_draw.h"
#include "game/army_org_draw_calls.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_org_menu_panel.h"
#include "game/army_org_panel_draw.h"
#include "game/army_org_squad_panel.h"
#include "game/army_org_window_calls.h"
#include "game/character_equipment.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/equipment_data.h"
#include "game/scenario_item_effect.h"
#include "game/scenario_panel_rect.h"

/* The menu headers supply the inventory and player record views used here.
 * Keep the alternate declarations private to the scenario header. */
#define ScenarioInventory ScenarioItemInventory
#define g_item_inventory scenario_item_inventory_view
#define g_player_character_records scenario_player_records_view
#include "game/scenario_item_views.h"
#undef g_player_character_records
#undef g_item_inventory
#undef ScenarioInventory

typedef struct {
    s16 cursor;
    u16 first, visible, last;
    s16 alternate;
} InventoryRange;

typedef s8 InventoryLabel[8];

typedef union {
    struct {
        InventoryLabel *equipment;
        InventoryLabel *items;
    } labels;
    PanelBorderAssets border;
} InventoryMenuAssets;

typedef struct {
    u8 reserved[0x1C];
    u32 icon_bank;
    u8 field_20[0x38];
    void *numbers;
    u8 pad_5C[0x9A - 0x5C];
    u8 mode;
    u8 pad_9B[0x1E24 - 0x9B];
    InventoryMenuAssets *menu;
} InventoryAssets;

#define INVENTORY_ASSETS ((InventoryAssets *)g_army_org_workspace)

typedef struct {
    u8 reserved[0x1BDA];
    s16 index;
} SaleList;

/*
 * The quantity control at 0x174 stores maximum, position and step index at 0x176, 0x178
 * and 0x17A after its minimum.
 */
typedef struct {
    u8 reserved[0x176];
    u16 stock;
    u16 quantity;
    u16 field_17A;
} EquipmentOrder;

static const s8 D_801EEE00[12] = "Element:";
static const s8 D_801EEE0C[8] = "Effect";
static const s8 D_801EEE14[8] = "Invalid";
static const s8 D_801EEE1C[8] = "Target:";
static const u8 D_801EEE24[8] = "Execute";
static const u8 D_801EEE2C[12] = "Continue";
static const u8 D_801EEE38[8] = "Cancel";
static const u8 D_801EEE40[4] = "Yes";
static const u8 D_801EEE44[4] = "No";
const u8 D_801EEE48[16] = "Execute Sort";
static const u8 D_801EEE58[24] = "\016   Arrange\020cManually\017";
static const u8 D_801EEE70[4] = "Buy";
const u8 D_801EEE74[76] = "Returns character to reserves.\nUnit disbands when the leader is returned.";
const u8 D_801EEEC0[44] = "Changes position of characters in the unit.";
const u8 D_801EEEEC[12] = "(Soldier)";
const u8 D_801EEEF8[20] = "Character Reserves";
const u8 D_801EEF0C[20] = "(Unit Disband)";

/* Each 12-byte item row has its price six bytes from the start. */
extern u16 D_8018E6D2[][6];
extern u8 D_06000100[];
extern u8 D_06000120[];
extern u8 D_060000C0[];
extern u8 D_060063C8[];
extern u8 D_06005EC0[];
extern const s8 D_801EF938[];
extern const s8 D_801EF93C[];
extern s8 *D_801EE404[];
extern s8 *D_801EE46C[];
extern s8 *g_army_org_item_category_names[];
extern s8 *D_801EE494[];
extern s8 *D_801EE4A4[];
extern s8 *D_80187BD4[];
extern u8 D_060001A0[];
extern u8 D_06003FE8[];
extern u8 D_06005E30[];

extern u32 g_player_goth;

int func_0005148c(void *text);
int strlen(const s8 *text);
int equipment_get_inflict_flags(int equipment_id);
u8 equipment_get_protect_flags(int equipment_id);
u8 item_get_category(int equipment_id);
u8 item_get_squad_pack_exclusion(s32 item);
u8 item_get_use_flags(s32 item);
void army_org_draw_scaled_strip_row_1(s32 left, s32 top, s32 right, s32 bottom);
u16 army_org_count_or_remove_squad_items(u8 remove, u16 id);
u16 army_org_count_or_remove_equipment_overrides(u8 remove, u16 equipment);
extern s32 army_org_get_class_equipment_set_price(u8 class_id);
extern s32 army_org_calc_class_change_equipment_cost(s32 character, s32 class_id);
extern u8 class_get_item_capacity(s32 primary_class, s32 secondary_class);

/* === Inventory detail panel === */
/* Return the panel coordinate plus the supplied displacement. */
static inline s32 panel_coord(s32 base, s32 offset)
{
    return base + offset;
}

/* Load the palette for one adjustment or resistance value. */
static inline void load_stat_palette(u32 palette)
{
    COMBAT_DRAW_PAIR(0xFD100000, palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Choose the palette from the sign of a single adjustment. */
static inline void select_stat_palette(s32 value)
{
    if (value > 0) {
        load_stat_palette((u32)D_06000100);
    } else if (value < 0) {
        load_stat_palette((u32)D_06000120);
    } else {
        load_stat_palette((u32)D_060000C0);
    }
}

typedef struct {
    u8 pad_00[ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)];
    s16 alpha[2];
} WindowLayers;

#define WINDOW_LAYERS(win) ((const WindowLayers *)(win))

/* In the three inline list renderers, direct layer reads keep KMC's loop scheduling. */
static inline s16 window_alpha(const ArmyOrgWindow *window, u8 page)
{
    const WindowLayers *layers = WINDOW_LAYERS(window);

    return layers->alpha[page];
}

/*
 * Draw details for the selected inventory entry on the requested window page. Equipment
 * shows the adjustments for one ID. Item rows use category and target mode labels. The
 * item use controller takes its single member path for target mode 1.
 */
void army_org_draw_inventory_entry_details(s32 unused, s32 address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)address;
    s32 alpha = window_alpha(window, page);
    s32 x, y, row, length;
    u8 *state;
    s8 text[64];
    u16 id;
    s32 item;
    u8 inflict, protect;
    s8 *name;

    if (!alpha) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    state = g_army_org_workspace;
    if (CATEGORY(state) < 7) {
        /*
         * Resolve the list index to a stock row before looking up the equipment
         * category.
         */
        id = g_equipment_inventory[ROW_INDEX(state, SELECTION(state))].equipment_id;
        item = (u16)id;
        name = D_801EE404[(u8)equipment_get_category(item)];
        {
            s32 center = func_0005148c(name) / 2 - 52;
            func_0004ef34(name, x - center, y + 2);
        }
        /* Only bits 1 through 3 participate in the choice of effect label. */
        inflict = equipment_get_inflict_flags(item) & 14;
        protect = equipment_get_protect_flags(item) & 14;
        if ((inflict != 0) | (protect != 0)) {
            text[0] = 14;
            strcpy_0002c950((unsigned char *)(text + 1), (const unsigned char *)D_801EEE00);
            strcat_0002ca20((unsigned char *)text, (const unsigned char *)D_801EF938);
            strcat_0002ca20((unsigned char *)text, (const unsigned char *)D_80187BD4[(u8)equipment_get_element(item)]);
            length = strlen(text);
            text[length] = 15;
            text[length + 1] = 0;
            func_0004ef34(text, x + 2, y + 16);
            /*
             * Inflict takes priority. Shifting to the first set bit yields label 1, 2
             * or 3.
             */
            if (inflict) {
                s32 index = 0;
                do {
                    inflict >>= 1;
                    ++index;
                } while (!(inflict & 1));
                text[0] = 14;
                strcpy_0002c950((unsigned char *)(text + 1), (const unsigned char *)D_801EE4A4[index]);
                strcat_0002ca20((unsigned char *)text, (const unsigned char *)D_801EF93C);
                strcat_0002ca20((unsigned char *)text, (const unsigned char *)D_801EEE0C);
                length = strlen(text);
                text[length] = 15;
                text[length + 1] = 0;
            } else if (protect) {
                s32 index;
                /*
                 * Test the full protection byte for the special label before scanning
                 * masked bits.
                 */
                if ((u8)equipment_get_protect_flags(item) == 0x2E) {
                    index = 8;
                } else {
                    index = 0;
                    do {
                        protect >>= 1;
                        ++index;
                    } while (!(protect & 1));
                }
                text[0] = 14;
                strcpy_0002c950((unsigned char *)(text + 1), (const unsigned char *)D_801EE4A4[index]);
                strcat_0002ca20((unsigned char *)text, (const unsigned char *)D_801EF93C);
                strcat_0002ca20((unsigned char *)text, (const unsigned char *)D_801EEE14);
                length = strlen(text);
                text[length] = 15;
                text[length + 1] = 0;
            }
            func_0004ef34(text, x + 8, y + 29);
        } else {
            func_0004ef34((void *)D_801EEE00, x + 4, y + 16);
            func_0004ef34(D_80187BD4[(u8)equipment_get_element(item)], x + 32, y + 29);
        }
        load_panel_numbers();
        /* Both tables are called seven times. The seventh row prints only resistance. */
        for (row = 0; row < 7; row++) {
            s32 stat = D_801EF298[row](id);
            s32 resistance = D_801EF2B0[row](id);
            if (row < 6) {
                select_stat_palette(stat);
                army_org_draw_signed_digits(panel_coord(x, row / 3 * 54 + 20), panel_coord(y, row % 3 * 10 + 44), stat, -4);
            }
            select_stat_palette(resistance);
            army_org_draw_signed_digits(x + 74, panel_coord(y, row * 10 + 80), resistance, -4);
        }
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
        army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3A0, ARMY_ORG_PANEL_ASSETS->image + 0x2F48, 32, 48, 2);
        /* Match the two columns of three stat labels to the number positions above. */
        for (row = 0; row < 7; row++) {
            if (row < 6) {
                CombatDrawCommand *rectangle;
                CombatDrawCommand *cmd;
                s32 dx, dy, x0, y0;
                u32 s_field, t_base;
                s32 dy_clip, y_clip;

                COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0);
                rectangle = g_display_list_cursor++;
                dx = row / 3 * 54 + 4;
                x0 = x + dx;
                {
                    u32 hi = COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x0 + 22)), 12, 12);
                    dy = row % 3 * 10 + 44;
                    y0 = y + dy;
                    rectangle->first = COMBAT_DRAW_FIELD(0xe4, 24, 8) | hi |
                                       COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y0 + 8)), 0, 12);
                }
                rectangle->second = COMBAT_DRAW_FIELD(0, 24, 3) |
                                    COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x0)), 12, 12) |
                                    COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y0)), 0, 12);
                cmd = g_display_list_cursor++;
                cmd->first = COMBAT_DRAW_FIELD(0xe1, 24, 8);
                t_base = (row * 8) << 5;
                s_field = COMBAT_DRAW_FIELD(0 - PANEL_CLIP(x0, PANEL_QUARTER(x0), 1 << 10), 16, 16);
                dy_clip = row % 3 * 10 + 44;
                y_clip = y + dy_clip;
                cmd->second = s_field | COMBAT_DRAW_FIELD(t_base - PANEL_CLIP(y_clip, y_clip << 2, 1 << 10), 0, 16);
                COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xf1, 24, 8),
                    COMBAT_DRAW_FIELD(1 << 10, 16, 16) | COMBAT_DRAW_FIELD(1 << 10, 0, 16));
                COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0);
            }
            army_org_draw_panel_icon(x + 72, panel_coord(y, row * 10 + 80), 0x27);
        }
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060063C8);
        for (row = 0; row < 7; row++) {
            s32 dy = row * 10 + 80;
            if (!(row & 1)) {
                load_stat_palette((u32)(D_06005EC0 + row * 16));
            }
            PANEL_RECT(x + 4, y + dy, x + 12, y + dy + 8, (row & 1) * 8, 0);
            army_org_draw_panel_icon(x + 16, y + dy, 0x50);
            {
                COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0);
                {
                    CombatDrawCommand *rectangle = g_display_list_cursor++;
                    s32 dy_clip;
                    rectangle->first = COMBAT_DRAW_FIELD(0xe4, 24, 8) |
                                       COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x + 68)), 12, 12) |
                                       COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y + dy + 8)), 0, 12);
                    rectangle->second = COMBAT_DRAW_FIELD(0, 24, 3) |
                                        COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x + 36)), 12, 12) |
                                        COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y + dy)), 0, 12);
                    COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe1, 24, 8),
                        COMBAT_DRAW_FIELD(((0) << 5) - PANEL_CLIP(x + 36, PANEL_QUARTER(x + 36), 1 << 10), 16, 16) |
                        COMBAT_DRAW_FIELD(((16 + row * 8) << 5) -
                            PANEL_CLIP(y + dy_clip, (dy_clip = row * 10 + 80, (y + dy_clip) << 2), 1 << 10), 0, 16));
                    COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xf1, 24, 8),
                        COMBAT_DRAW_FIELD(1 << 10, 16, 16) | COMBAT_DRAW_FIELD(1 << 10, 0, 16));
                }
                COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0);
            }
        }
    } else {
        id = g_item_inventory[ROW_INDEX(state, SELECTION(state))].field00;
        func_0004ef34(D_801EE46C[item_get_category(id)], x + 4, y + 4);
        func_0004ef34(g_army_org_item_category_names[item_get_category(id)], x + 32, y + 17);
        func_0004ef34((void *)D_801EEE1C, x + 4, y + 34);
        func_0004ef34(D_801EE494[item_get_target_mode(id)], x + 32, y + 47);
    }
}

/* === Inventory rows and tabs === */
#define ACTIVE_MODE ((INVENTORY_ASSETS->mode != 0) & (INVENTORY_ASSETS->mode < 3))

/* Load the small palette used for inventory labels and numbers. */
static inline void inventory_palette(u8 *palette)
{
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* The first 512 bytes hold the palette. Each nonzero ID selects a 256 byte tile. */
#define LOAD_INVENTORY_ICON(bank, id) { \
    u32 palette = (bank); \
    u16 tile; \
    u32 offset; \
    COMBAT_DRAW_PAIR(0xFD100000, palette); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000); \
    tile = (id) - 1; \
    offset = tile * 256 + 512; \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xFD500000, (bank) + offset); \
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5480400, 0); \
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C); \
}

/*
 * Draw up to eight entries starting at first, with last inclusive. Workspace byte
 * 0x1DFE chooses the detail column. The first pass draws text and icons and the second
 * adds numeric details using the same row map.
 */
static inline void draw_inventory(ArmyOrgWindow *window, u8 page)
{
    InventoryRange *range = (InventoryRange *)(g_army_org_workspace + 0x1BDA);
    s32 x, y = window->current[1], row, top, slot, index;
    u16 id;
    s8 label[16];
    s8 *detail = 0, *name;
    s32 count, visible;

    if (!WINDOW_LAYERS(window)->alpha[page]) {
        return;
    }
    army_org_panel_set_alpha(WINDOW_LAYERS(window)->alpha[page]);
    for (row = 0; row < 8; row++) {
        u16 *item;
        u8 dim;
        top = row * 16 + y;
        x = window->current[0];
        slot = row + range->first;
        index = ROW_INDEX(g_army_org_workspace, slot);
        /* In mode 2 shift both the saved row and the cursor row four pixels right. */
        if ((range->alternate == slot || range->cursor == slot) && INVENTORY_ASSETS->mode == 2) {
            x += 4;
        }
        if (slot <= range->last) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
            army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0, ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16, 16, 2);
            army_org_draw_panel_icon(x + 4, top + 20, 0x13);
            dim = 0;
            if (CATEGORY(g_army_org_workspace) < 7) {
                item = &g_equipment_inventory[index].equipment_id;
            } else {
                item = &g_item_inventory[index].field00;
            }
            /*
             * Item use mode dims entries with use bit 0 clear.
             * army_org_update_item_use_menu also rejects a stack whose total equals its
             * assigned count.
             */
            if (g_army_org_workspace[0x1E2C] & 1) {
                if (CATEGORY(g_army_org_workspace) >= 7 && !(item_get_use_flags(*item) & 1)) {
                    dim++;
                }
            }
            if (dim) {
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
                COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                COMBAT_DRAW_PAIR(0xFA000000, WINDOW_LAYERS(window)->alpha[page] <= 128
                    ? (0xFFFFFF00 | WINDOW_LAYERS(window)->alpha[page]) : 0xFFFFFF80);
                COMBAT_DRAW_PAIR(0xFD500000, (u32)ARMY_ORG_PANEL_ASSETS->image + 0x5B48);
                COMBAT_DRAW_PAIR(0xF5500000, 0x07000240);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5400200, 0x240);
                COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
                inventory_palette(ARMY_ORG_PANEL_ASSETS->palette + 0x8E0);
                army_org_draw_scaled_strip_row_1(x + 20, top + 24, x + 108, top + 32);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
                army_org_panel_set_alpha(WINDOW_LAYERS(window)->alpha[page]);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            /* The current row has priority if both selections coincide. */
            if (range->cursor == slot && ACTIVE_MODE) {
                army_org_draw_blue_highlight(window->current[0], top + 20, window->current[2], top + 36,
                                             WINDOW_LAYERS(window)->alpha[page]);
                load_highlight_palette();
            } else if (range->alternate == slot && INVENTORY_ASSETS->mode == 2) {
                army_org_draw_red_highlight(window->current[0], top + 20, window->current[2], top + 36,
                                             WINDOW_LAYERS(window)->alpha[page]);
                load_highlight_palette();
            }
            if (CATEGORY(g_army_org_workspace) < 7) {
                id = g_equipment_inventory[index].equipment_id;
                name = equipment_get_name(id);
                switch (g_army_org_workspace[0x1DFE]) {
                case 0:
                    /*
                     * A leading 14 takes a five byte copy followed by 15. bcopy takes
                     * source first.
                     */
                    if ((u8)D_801EE404[equipment_get_category(id)][0] == 14) {
                        bcopy(D_801EE404[equipment_get_category(id)], label, 5);
                        label[5] = 15;
                        label[6] = 0;
                    } else {
                        bcopy(D_801EE404[equipment_get_category(id)], label, 4);
                        label[4] = 0;
                    }
                    break;
                case 5:
                    /*
                     * Detail 5 uses the eight-byte labels that also hold the name sort keys.
                     */
                    detail = INVENTORY_ASSETS->menu->labels.equipment[id];
                    break;
                }
            } else {
                id = g_item_inventory[index].field00;
                name = item_get_name(id);
                switch (g_army_org_workspace[0x1DFE]) {
                case 0:
                    /*
                     * The format test reads an equipment label with this ID even though
                     * the copy uses the item category.
                     */
                    if ((u8)D_801EE404[equipment_get_category(id)][0] == 14) {
                        bcopy(g_army_org_item_category_names[item_get_category(id)], label, 5);
                        label[5] = 15;
                        label[6] = 0;
                    } else {
                        bcopy(g_army_org_item_category_names[item_get_category(id)], label, 4);
                        label[4] = 0;
                    }
                    break;
                case 5:
                    detail = INVENTORY_ASSETS->menu->labels.items[id];
                    break;
                }
            }
            switch (g_army_org_workspace[0x1DFE]) {
            case 0:
                {
                    s32 offset = (33 - func_0005148c(label)) / 2;
                    s32 left = x + 115;
                    func_0004ef34(label, offset + left, top + 21);
                }
                break;
            case 2:
                /* Items use fixed label 8 here. Equipment supplies the element index. */
                detail = D_80187BD4[CATEGORY(g_army_org_workspace) < 7 ? (u8)equipment_get_element(id) : 8];
                bcopy(detail, label, 5);
                label[5] = 0;
                {
                    s32 offset = (33 - func_0005148c(label)) / 2;
                    s32 left = x + 115;
                    func_0004ef34(label, offset + left, top + 21);
                }
                break;
            case 5:
                func_0004ef34(detail, x + 115, top + 21);
                break;
            }
            func_0004ef34(name, x + 20, top + 21);
            func_00050614();
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            /* Workspace words 6 and 7 point to the equipment and item icon banks. */
            if (CATEGORY(g_army_org_workspace) < 7) {
                LOAD_INVENTORY_ICON(((u32 *)g_army_org_workspace)[6], id);
                army_org_draw_panel_icon(x + 4, top + 20, 0x1B);
            } else {
                LOAD_INVENTORY_ICON(((u32 *)g_army_org_workspace)[7], id);
                army_org_draw_panel_icon(x + 4, top + 20, 0x1B);
            }
        }
    }
    {
        CombatDrawCommand *command = g_display_list_cursor;
        u8 *state = g_army_org_workspace;
        command->first = 0xDE000000;
        command->second = (u32)D_060047F0;
        g_display_list_cursor = command + 1;
        army_org_load_4bit_panel_texture(D_06000180, (void *)((u32 *)state)[22], 80, 17, 2);
    }
    for (row = 0; row < 8; row++) {
        top = row * 16 + y;
        x = window->current[0];
        slot = row + range->first;
        index = ROW_INDEX(g_army_org_workspace, slot);
        if ((range->alternate == slot || range->cursor == slot) && INVENTORY_ASSETS->mode == 2) {
            x += 4;
        }
        if (slot <= range->last) {
            if ((range->cursor == slot && ACTIVE_MODE) ||
                (range->alternate == slot && INVENTORY_ASSETS->mode == 2)) {
                inventory_palette(D_060001A0);
            } else {
                inventory_palette(D_06000180);
            }
            if (CATEGORY(g_army_org_workspace) < 7) {
                switch (g_army_org_workspace[0x1DFE]) {
                /* Detail 3 shows reserved copies over total copies. */
                case 3:
                    army_org_draw_magnitude_digits(x + 111, top + 24, g_equipment_inventory[index].equipped_count, 2);
                    army_org_draw_panel_icon(x + 126, top + 24, 25);
                    army_org_draw_magnitude_digits(x + 135, top + 24, g_equipment_inventory[index].total_count, 2);
                    break;
                case 1:
                    /*
                     * Detail 1 prints the magnitude of strength on tab code 2 and
                     * physical resistance elsewhere. A negative adjustment loses its
                     * sign here.
                     */
                    if (CATEGORY(g_army_org_workspace) == 2) {
                        army_org_draw_magnitude_digits(x + 121, top + 24, equipment_get_strength_bonus(g_equipment_inventory[index].equipment_id), -4);
                    } else {
                        army_org_draw_magnitude_digits(x + 121, top + 24, equipment_get_physical_resistance_bonus(g_equipment_inventory[index].equipment_id), -4);
                    }
                    break;
                case 4:
                    /* Detail 4 shows the full price before the sale division by four. */
                    army_org_draw_magnitude_digits(x + 107, top + 24, g_equipment_table[g_equipment_inventory[index].equipment_id].price, -6);
                    break;
                case 8:
                    /*
                     * Detail 8 counts removable overrides over equipped copies. Passing
                     * zero leaves reservations in place.
                     */
                    army_org_draw_magnitude_digits(x + 111, top + 24, army_org_count_or_remove_equipment_overrides(0, g_equipment_inventory[index].equipment_id), 2);
                    army_org_draw_panel_icon(x + 126, top + 24, 25);
                    army_org_draw_magnitude_digits(x + 135, top + 24, g_equipment_inventory[index].equipped_count, 2);
                    break;
                }
            } else {
                switch (g_army_org_workspace[0x1DFE]) {
                case 3:
                    /*
                     * For excluded items two tiles replace the assigned count. The
                     * total stays visible.
                     */
                    if (!item_get_squad_pack_exclusion(g_item_inventory[index].field00)) {
                        army_org_draw_magnitude_digits(x + 111, top + 24, g_item_inventory[index].field02, 2);
                    } else {
                        army_org_draw_panel_icon(x + 112, top + 27, 57);
                        army_org_draw_panel_icon(x + 119, top + 27, 57);
                    }
                    army_org_draw_panel_icon(x + 126, top + 24, 25);
                    army_org_draw_magnitude_digits(x + 135, top + 24, g_item_inventory[index].field03, 2);
                    break;
                case 4:
                    army_org_draw_magnitude_digits(x + 107, top + 24, D_8018E6D2[g_item_inventory[index].field00][0], -6);
                    break;
                case 8:
                    /*
                     * Here the pair is removable pack copies over all assigned copies.
                     */
                    army_org_draw_magnitude_digits(x + 111, top + 24, army_org_count_or_remove_squad_items(0, g_item_inventory[index].field00), 2);
                    army_org_draw_panel_icon(x + 126, top + 24, 25);
                    army_org_draw_magnitude_digits(x + 135, top + 24, g_item_inventory[index].field02, 2);
                    break;
                }
            }
        }
    }
    x = window->current[0];
    army_org_load_8bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x5E0, ARMY_ORG_PANEL_ASSETS->image + 0x4B08, 112, 14);
    if (g_army_org_workspace[0x1E2C] & 1) {
        /* Keep the decrement separate so KMC preserves the second flag load. */
        count = 8;
        count--;
    } else {
        count = 8;
    }
    /* Bit 0 selects a single tab image. Otherwise only nonzero codes consume space. */
    if (g_army_org_workspace[0x1E2C] & 1) {
        PANEL_RECT(x + 4, y + 5, x + 18, y + 19, 84, 0);
    } else {
        for (row = 0, visible = 0; row < count; row++) {
            if ((g_army_org_workspace + row)[0x1E00]) {
                s32 left = (x + 4) + visible * 15;
                u32 intensity = g_army_org_workspace[0x9D] == row ? 255 : 96;
                COMBAT_DRAW_PAIR(0xFA000000, (intensity << 24) | (intensity << 16) |
                                 (intensity << 8) | (u8)WINDOW_LAYERS(window)->alpha[page]);
                PANEL_RECT(left, y + 5, left + 14, y + 19, ((g_army_org_workspace + row)[0x1E00] - 1) * 14, 0);
                visible++;
            }
        }
    }
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)WINDOW_LAYERS(window)->alpha[page]);
    army_org_panel_reset_scissor();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06003FE8);
    army_org_draw_panel_icon(x + 32, y - 3, 0x2C);
    /* Keep the header icon in step with the detail column selected above. */
    switch (g_army_org_workspace[0x1DFE]) {
    case 0:
        army_org_draw_panel_icon(x + 116, y - 3, 0x31);
        break;
    case 3:
        army_org_draw_panel_icon(x + 106, y - 3, 0x2E);
        break;
    case 1:
        if (CATEGORY(g_army_org_workspace) == 2) {
            army_org_draw_panel_icon(x + 116, y - 3, 0x35);
        } else {
            army_org_draw_panel_icon(x + 116, y - 3, 0x36);
        }
        break;
    case 2:
        army_org_draw_panel_icon(x + 116, y - 3, 0x33);
        break;
    case 4:
        army_org_draw_panel_icon(x + 126, y - 3, 0x32);
        break;
    case 5:
        army_org_draw_panel_icon(x + 118, y - 3, 0x34);
        break;
    case 8:
        army_org_draw_panel_icon(x + 98, y - 3, 0x38);
        army_org_draw_panel_icon(x + 127, y - 3, 0x30);
        army_org_draw_panel_icon(x + 136, y - 3, 0x2F);
        break;
    }
    /* Window bit 0x04 enables the cursor in selection modes 1 and 2. */
    if ((window->flags & 4) && ACTIVE_MODE) {
        draw_menu_cursor(x - 8, (range->cursor - range->first) * 16 + y + 23);
    }
    army_org_draw_list_scrollbar(window, (PanelScrollRange *)range, 24, -12);
}

/* Draw the current page of inventory rows and the corresponding scrollbar. */
void army_org_draw_inventory_list(s32 unused, s32 window_address, u8 page)
{
    draw_inventory((ArmyOrgWindow *)window_address, page);
}

/* === Dialogs and sort order === */
/*
 * Place the cursor at field_E7 times 16. In phase 15 of func_000d60bc, result 0
 * advances to copying both drafts back, 1 resumes editing and 2 reloads the originals
 * before resuming.
 */
void army_org_draw_three_choice_dialog(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = window_alpha(window, page);
    s32 x = window->current[0];
    s32 y = window->current[1];

    if (alpha == 0) {
        return;
    }
    army_org_panel_set_alpha(alpha);
    func_0004ef34((void *)D_801EEE24, x + 21, y + 2);
    func_0004ef34((void *)D_801EEE2C, x + 21, y + 18);
    func_0004ef34((void *)D_801EEE38, x + 21, y + 34);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060059E8);
    {
        s32 row_offset = window->field_E7 * 16;
        s32 cursor_y = y + 4;
        army_org_draw_panel_icon(x + 3, row_offset + cursor_y, 0x46);
    }
}

/*
 * Draw two labels and choose between cursor positions 14 pixels apart using bit 0 of
 * field_E7.
 */
void army_org_draw_two_choice_dialog(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = window_alpha(window, page);
    s32 x = window->current[0];
    s32 y = window->current[1];

    if (alpha == 0) {
        return;
    }
    army_org_panel_set_alpha(alpha);
    func_0004ef34((void *)D_801EEE40, x + 21, y + 2);
    func_0004ef34((void *)D_801EEE44, x + 21, y + 14);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060059E8);
    {
        s32 row_offset = (window->field_E7 & 1) * 14;
        s32 cursor_y = y + 4;
        army_org_draw_panel_icon(x + 3, row_offset + cursor_y, 0x46);
    }
}

/* Clip horizontally and optionally vertically in quarter pixel coordinates. */
static inline void clip_menu_window(ArmyOrgWindow *window, s32 use_window_height)
{
    CombatDrawCommand *clip;
    u32 top_left, bottom_right;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    clip = g_display_list_cursor++;
    top_left = window->current[0] >= 0
        ? COMBAT_DRAW_FIELD((s32)(window->current[0] * 4.0f), 12, 12) | 0xED000000
        : 0xED000000;
    if (use_window_height) {
        u32 fields = top_left;
        if (window->current[1] >= 0) {
            fields |= COMBAT_DRAW_FIELD((s32)(window->current[1] * 4.0f), 0, 12);
        }
        clip->first = fields;
    } else {
        clip->first = top_left;
    }

    if (use_window_height) {
        u32 right = window->current[2] == 320
            ? 0x4FC000 : COMBAT_DRAW_FIELD((s32)(window->current[2] * 4.0f), 12, 12);
        if (window->current[3] != 240) {
            bottom_right = right | COMBAT_DRAW_FIELD((s32)(window->current[3] * 4.0f), 0, 12);
        } else {
            bottom_right = right | 0x3BC;
        }
        clip->second = bottom_right;
    } else {
        if (window->current[2] != 320) {
            bottom_right = COMBAT_DRAW_FIELD((s32)(window->current[2] * 4.0f), 12, 12) | 0x3BC;
        } else {
            bottom_right = 0x4FC3BC;
        }
        clip->second = bottom_right;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Show up to five sort criteria for the active inventory category. The secondary range
 * at 0x1BE4 includes a header at cursor position -1.
 */
static inline void draw_menu_rows(ArmyOrgWindow *window, u8 page)
{
    s32 x, y, count, row, cursor;
    u8 list_index;
    PanelBorderAssets *assets;
    PanelMenuSelection *ranges;

    if (WINDOW_LAYERS(window)->alpha[page] == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    assets = &INVENTORY_ASSETS->menu->border;
    ranges = (PanelMenuSelection *)(g_army_org_workspace + 0x1BE4);
    army_org_panel_set_alpha(WINDOW_LAYERS(window)->alpha[page]);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    army_org_load_4bit_panel_texture(D_06000180, INVENTORY_ASSETS->numbers, 80, 17, 2);
    /*
     * The tab code is one based. Each category owns an inclusive final criterion index.
     */
    list_index = (g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] - 1;
    count = D_801939E9[list_index].last + 1;
    if (count > 5) {
        count = 5;
    }
    for (row = 0; row < count; row++) {
        army_org_draw_magnitude_digits(x + 8, (row * 22 + y) + 44, ranges->first + row + 1, 1);
    }
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    army_org_panel_reset_scissor();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_load_4bit_panel_texture(assets->palette, assets->image, 16, 8, 6);
    army_org_draw_horizontal_divider(x - 4, y + 28, window->current[2] + 4);
    army_org_load_4bit_panel_texture(assets->palette + 0x20, assets->image + 0x40, 32, 16, 2);
    clip_menu_window(window, 0);
    army_org_draw_panel_icon(x + 16, y - 3, 0x37);
    army_org_draw_panel_icon(x + 64, y + 28, 0x20);
    if (INVENTORY_ASSETS->mode >= 3) {
        COMBAT_DRAW_PAIR(0xFA000000, 0x80808080);
    }
    clip_menu_window(window, 1);
    /* The header sits outside the scrollable numbered rows. */
    army_org_draw_bordered_menu_row(assets, x + 8, y + 8, 92, ranges->cursor == -1);
    army_org_panel_set_alpha(WINDOW_LAYERS(window)->alpha[page]);
    if (ranges->cursor == -1 || INVENTORY_ASSETS->mode >= 3) {
        load_highlight_palette();
    }
    func_0004ef34((void *)D_801EEE48, x + 14, y + 8);
    func_00050614();
    for (row = 0; row < count; row++) {
        army_org_draw_sort_criterion_row(assets, ranges, 0, row, x + 20, (y + 40) + row * 22);
    }
    army_org_panel_reset_scissor();
    cursor = ranges->cursor;
    if (cursor >= 0) {
        draw_menu_cursor(x - 8, (cursor - ranges->first) * 22 + y + 40);
    } else {
        draw_menu_cursor(x - 8, y + 8);
    }
    army_org_draw_list_scrollbar(window, (PanelScrollRange *)ranges, 36, -12);
}

/* Draw inventory sorting controls. army_org_update_inventory_sort_menu handles edits. */
void army_org_draw_inventory_sort_menu(s32 unused, s32 window_address, u8 page)
{
    draw_menu_rows((ArmyOrgWindow *)window_address, page);
}

/*
 * Show up to three criteria for the roster group at 0x9D using the primary range. The
 * two header choices occupy positions -2 and -1 above the criteria.
 */
static inline void draw_tabbed_menu_rows(ArmyOrgWindow *window, u8 page)
{
    s32 x, y, count, row, cursor;
    s32 visible_tab_count;
    u8 list_index;
    PanelBorderAssets *assets;
    PanelMenuSelection *ranges;

    if (WINDOW_LAYERS(window)->alpha[page] == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    assets = &INVENTORY_ASSETS->menu->border;
    ranges = (PanelMenuSelection *)(g_army_org_workspace + 0x1BDA);
    army_org_panel_set_alpha(WINDOW_LAYERS(window)->alpha[page]);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    army_org_load_4bit_panel_texture(D_06000180, INVENTORY_ASSETS->numbers, 80, 17, 2);
    list_index = g_army_org_workspace[0x9D];
    count = D_80193A51[list_index].last + 1;
    if (count > 3) {
        count = 3;
    }
    for (row = 0; row < count; row++) {
        army_org_draw_magnitude_digits(x + 8, (row * 22 + y) + 86, ranges->first + row + 1, 1);
    }

    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    if (INVENTORY_ASSETS->mode >= 3) {
        COMBAT_DRAW_PAIR(0xFA000000, 0x80808080);
    }
    /* The roster controller dispatches army_org_sort_roster_orders from position -2. */
    army_org_draw_bordered_menu_row(assets, x + 8, y + 24, 92, ranges->cursor == -2);
    army_org_draw_bordered_menu_row(assets, x + 8, y + 46, 92, ranges->cursor == -1);
    army_org_panel_set_alpha(WINDOW_LAYERS(window)->alpha[page]);
    army_org_load_8bit_panel_texture(assets->palette + 0xE0, assets->image + 0x440, 48, 16);
    /* Skip absent tabs while retaining the group index for texture and intensity. */
    for (row = 0, visible_tab_count = 0; row < 3; row++) {
        if ((g_army_org_workspace + row)[0x1E00] != 0) {
            s32 left = (x + 4) + (visible_tab_count * 15);
            s32 right = left + 14;
            u32 intensity = g_army_org_workspace[0x9D] == row ? 0xFF : 0x60;
            COMBAT_DRAW_PAIR(0xFA000000, (intensity << 24) | (intensity << 16) |
                             (intensity << 8) | (u8)WINDOW_LAYERS(window)->alpha[page]);
            PANEL_RECT(left, y + 5, right, y + 19, row * 13, 0);
            visible_tab_count++;
        }
    }
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)WINDOW_LAYERS(window)->alpha[page]);
    if (ranges->cursor == -2 || INVENTORY_ASSETS->mode >= 3) {
        load_highlight_palette();
    }
    func_0004ef34((void *)D_801EEE48, x + 14, y + 24);
    func_00050614();
    if (ranges->cursor == -1 || INVENTORY_ASSETS->mode >= 3) {
        load_highlight_palette();
    }
    func_0004ef34((void *)D_801EEE58, x + 10, y + 46);
    func_00050614();
    for (row = 0; row < count; row++) {
        army_org_draw_sort_criterion_row(assets, ranges, 1, row, x + 20, (y + 82) + row * 22);
    }
    army_org_panel_reset_scissor();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    cursor = ranges->cursor;
    if (cursor >= 0) {
        draw_menu_cursor(x - 8, (cursor - ranges->first) * 22 + y + 82);
    } else {
        draw_menu_cursor(x - 8, cursor * 22 + y + 68);
    }
    army_org_load_4bit_panel_texture(assets->palette, assets->image, 16, 8, 6);
    army_org_draw_horizontal_divider(x - 4, y + 68, window->current[2] + 4);
    army_org_load_4bit_panel_texture(assets->palette + 0x20, assets->image + 0x40, 32, 16, 2);
    army_org_draw_panel_icon(x + 16, y - 3, 0x37);
    army_org_draw_panel_icon(x + 64, y + 68, 0x20);
    army_org_draw_list_scrollbar(window, (PanelScrollRange *)ranges, 80, -12);
}

/* Draw the window page for the roster sort controls. */
void army_org_draw_tabbed_sort_menu(s32 unused, s32 window_address, u8 page)
{
    draw_tabbed_menu_rows((ArmyOrgWindow *)window_address, page);
}

/* === Squad pack stock === */
/* Load a palette with the tile and count commands supplied by the caller. */
static inline void select_item_palette(u32 palette, u32 count, u32 tile_mode)
{
    COMBAT_DRAW_PAIR(0xFD100000, palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(tile_mode, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, count);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw a stock icon from the item bank at workspace offset 0x1C. */
static inline void finish_stock_icon(u16 tile, s32 top, s32 left, u8 *state)
{
    u32 offset = tile * 256 + 512;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, ((InventoryAssets *)state)->icon_bank + offset);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    army_org_draw_panel_icon(left, top, 0x1B);
}

/* Convert the item ID to a zero based tile and inset it by four pixels. */
static inline void draw_stock_tile(s32 top, s32 item, s32 x, u8 *state)
{
    finish_stock_icon((u16)(item - 1), top, x + 4, state);
}

/*
 * Return the horizontal cursor offset. Step 1 advances the frame at 0x60B, step 2 reads
 * it and table value 99 resets both frame and offset.
 */
static inline s32 stock_cursor_offset(u8 step)
{
    ArmyOrgCursorOffsets pattern = D_801EF8E8;
    s32 offset;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060059E8);
    if (step) {
        u8 *state = g_army_org_workspace;
        u8 frame = state[0x60B];
        offset = pattern.offsets[frame];
        if (step == 1) {
            state[0x60B] = frame + 1;
        }
        if (offset == 99) {
            offset = 0;
            g_army_org_workspace[0x60B] = 0;
        }
    } else {
        offset = 0;
    }
    return offset;
}

/* Position the item name next to its icon on a 16 pixel row. */
static inline void draw_stock_name(s32 item, s32 x, s32 y, s32 row)
{
    s8 *name;
    s32 label_offset = 7;
    label_offset += row * 16;
    name = item_get_name(item);
    func_0004ef34(name, x + 20, y + label_offset);
}

/* Select the text palette for the highlighted stock entry. */
static inline void load_stock_highlight(void)
{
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

/*
 * Draw six stock positions for the pack editor. army_org_build_squad_pack_item_list
 * supplies inventory indices, and func_000d70a0 sets last to the number of entries so
 * the last position can remove a packed item.
 */
void army_org_draw_squad_pack_stock_list(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = window_alpha(window, page);
    PanelScrollRange *range;
    s32 x, y = window->current[1], row, slot, cursor_y, cursor_x;
    u8 step;
    s32 offset;
    u16 palette_offset;
    u32 tile_mode, count_mode;
    if (alpha == 0) {
        return;
    }
    army_org_panel_set_alpha(alpha);
    range = (PanelScrollRange *)(g_army_org_workspace + 0x1BDA);
    for (row = 0; row < 6; row++) {
        u32 index;
        s32 top = row * 16 + y;
        x = window->current[0];
        slot = row + range->first;
        index = ((u16 *)(g_army_org_workspace + 0x1BEE))[slot];
        if (slot == (s16)range->field_00 && INVENTORY_ASSETS->mode) {
            x += 4;
        }
        if (slot < range->last) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
            army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0, ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16,
                          16, 2);
            army_org_draw_panel_icon(x + 4, top + 6, 0x13);
        }
        /* The removal choice has its own tile and no inventory counts. */
        if (slot == range->last) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06005E30);
            army_org_draw_panel_icon(x + 4, top + 6, 0x13);
        } else if (slot < range->last) {
            /* Reuse index for the item ID. ID 0xFF suppresses both name and icon. */
            index = (u32)g_item_inventory[(u16)index].field00;
            if ((s16)range->field_00 == slot) {
                army_org_draw_blue_highlight(window->current[0], top + 6, window->current[2], top + 22,
                              window_alpha(window, page));
                if (index != 0xFF) {
                    load_stock_highlight();
                    draw_stock_name(index, x, y, row);
                    func_00050614();
                }
            } else if (index != 0xFF) {
                draw_stock_name(index, x, y, row);
            }
            if (index != 0xFF) {
                u8 *state;
                u32 bank;
                COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                state = g_army_org_workspace;
                bank = ((InventoryAssets *)state)->icon_bank;
                COMBAT_DRAW_PAIR(0xFD100000, bank);
                COMBAT_DRAW_PAIR(0xE8000000, 0);
                COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
                draw_stock_tile((row * 16 + y) + 6, index, x, state);
            }
        }
    }
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        u8 *state = g_army_org_workspace;

        cmd->first = 0xDE000000;
        cmd->second = (u32)D_060047F0;
        g_display_list_cursor = cmd + 1;
        army_org_load_4bit_panel_texture(D_06000180, (u8 *)((u32 *)state)[0x58 / 4], 80, 17, 2);
    }
    row = 0;
    tile_mode = 0xF5000100;
    count_mode = 0x0703C000;
    for (; row < 6; row++) {
        s32 index;

        slot = row + range->first;
        x = window->current[0];
        if (slot == (s16)range->field_00 && INVENTORY_ASSETS->mode) {
            x += 4;
        }
        index = ((u16 *)(g_army_org_workspace + 0x1BEE))[slot];
        if ((s16)range->field_00 == slot) {
            select_item_palette((u32)D_060001A0, count_mode, tile_mode);
        } else {
            select_item_palette((u32)D_06000180, count_mode, tile_mode);
        }
        /*
         * field02 counts assignments and field03 counts all copies. Placement requires
         * field02 below field03.
         */
        if (slot < range->last) {
            s32 top = (row * 16 + y) + 11;
            army_org_draw_magnitude_digits(x + 111, top, g_item_inventory[index].field02, 2);
            army_org_draw_panel_icon(x + 126, top, 0x19);
            army_org_draw_magnitude_digits(x + 135, top, g_item_inventory[index].field03, 2);
        }
    }

    x = window->current[0];
    army_org_panel_reset_scissor();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06003FE8);
    army_org_draw_panel_icon(x + 32, y - 3, 0x2C);
    army_org_draw_panel_icon(x + 106, y - 3, 0x2E);
    army_org_draw_list_scrollbar(window, range, 6, -12);
    cursor_x = x - 8;
    cursor_y = ((s16)range->field_00 - range->first) * 16 + y + 8;
    /*
     * While the destination is being chosen, 0x1E22 dims the stock cursor and adds a
     * second mark.
     */
    if (g_army_org_workspace[0x1E22]) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFA6);
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    /* Advance the animation only while the stock side has mode zero. */
    step = INVENTORY_ASSETS->mode == 0 ? 1 : 2;
    offset = stock_cursor_offset(step);
    army_org_draw_panel_icon(cursor_x + offset, cursor_y, 0x46);
    if (g_army_org_workspace[0x1E22]) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
        {
            CombatDrawCommand *cmd = g_display_list_cursor;
            cmd->first = 0xE200001C;
            cmd->second = 0x00504240;
            g_display_list_cursor = cmd + 1;
        }
        palette_offset = data_000dadd0.palettes.panel_offset;
        army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + palette_offset, ARMY_ORG_PANEL_ASSETS->image + 0x8F0,
                      16, 16, 2);
        army_org_draw_panel_icon((cursor_x - 4) + offset, cursor_y - 8, 0x3F);
    }
}

/* === Sales and equipment purchases === */
#define SALE_RECT(sync, x0, y0, x1, y1, s, t) { \
    COMBAT_DRAW_PAIR((sync), 0); \
    { \
        CombatDrawCommand *rectangle = g_display_list_cursor++; \
        rectangle->first = COMBAT_DRAW_FIELD(0xe4, 24, 8) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x1)), 12, 12) | \
                           COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y1)), 0, 12); \
        rectangle->second = COMBAT_DRAW_FIELD(0, 24, 3) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x0)), 12, 12) | \
                            COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y0)), 0, 12); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe1, 24, 8), \
            COMBAT_DRAW_FIELD(((s) << 5) - PANEL_CLIP(x0, PANEL_QUARTER(x0), 1 << 10), 16, 16) | \
            COMBAT_DRAW_FIELD(((t) << 5) - PANEL_CLIP(y0, (y0) << 2, 1 << 10), 0, 16)); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xf1, 24, 8), \
            COMBAT_DRAW_FIELD(1 << 10, 16, 16) | COMBAT_DRAW_FIELD(1 << 10, 0, 16)); \
    } \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Return the listed price for an equipment or item stock index. */
static inline u16 inventory_entry_price(s32 equipment, u16 entry)
{
    s32 price, id;

    if (equipment) {
        id = g_equipment_inventory[entry].equipment_id;
        price = g_equipment_table[(u16)id].price;
    } else {
        id = g_item_inventory[entry].field00;
        price = D_8018E6D2[(u16)id][0];
    }
    return price;
}

/* The source price is a table halfword. KMC retains signed division's
 * round-toward-zero adjustment before the shift. */
static inline s32 sale_unit_price(s32 listed_price)
{
    u16 table_price = (u16)listed_price;
    s32 dividend = table_price;

    if (listed_price < 0) {
        dividend = listed_price + 3;
    }
    /*
     * Quarter the unit price before multiplying by quantity. Three items listed at 11
     * yield 6.
     */
    return dividend >> 2;
}

/*
 * Display the sale quantity, maximum and proceeds. army_org_update_inventory_sale_menu
 * sets the maximum to total minus assigned or equipped copies. It credits the same
 * truncated unit price and caps the balance at 9999999. This panel shows the order
 * amount before that cap.
 */
void army_org_draw_sale_quantity_and_total(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = window_alpha(window, page);
    u32 pipe_sync;
    u32 display_list;
    s32 image_mode;
    u32 end_word;
    u32 render_tile;
    u32 tile_extent;
    s32 quantity_x;
    s32 amount_x;
    s32 x, y;
    u16 entry;
    s32 quantity;
    s32 price;
    s32 unit_price;
    u8 *state;

    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    /* Read the selected stock index from the same list as the inventory panel. */
    entry = *(u16 *)&ARMY_ORG_WORKSPACE->list_entries[((SaleList *)g_army_org_workspace)->index];
    price = inventory_entry_price(CATEGORY(g_army_org_workspace) < 7, entry);
    state = g_army_org_workspace;
    quantity = *(u16 *)(state + 0x178);
    unit_price = sale_unit_price(price);
    amount_x = x + 76;
    pipe_sync = 0xE7000000;
    display_list = 0xDE000000;
    image_mode = 2;
    end_word = 0x073FF200;
    render_tile = 0xF5400800;
    tile_extent = 0x000FC0FC;

    COMBAT_DRAW_PAIR(display_list, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, end_word);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(render_tile, 0);
    COMBAT_DRAW_PAIR(0xF2000000, tile_extent);
    /*
     * During the sale the controller reduces quantity by ten for 11 or more remaining,
     * otherwise by one, when the counter at 0x12C is divisible by three.
     */
    army_org_draw_alternate_magnitude_digits(amount_x, y + 10, unit_price * quantity, 7);
    quantity_x = x + 12;
    army_org_draw_alternate_magnitude_digits(quantity_x, y + 10, quantity, 2);
    army_org_draw_alternate_magnitude_digits(x + 38, y + 10, *(u16 *)(state + 0x176), 2);
    COMBAT_DRAW_PAIR(display_list, (u32)D_060047F0);
    army_org_load_4bit_panel_texture(D_06000180, INVENTORY_ASSETS->numbers, 80, 17, image_mode);
    army_org_draw_panel_icon(x + 28, y + 10, 0x19);
    /* A nonzero step index moves the digit marker seven pixels left. */
    army_org_draw_panel_icon(*(u16 *)(state + 0x17A) ? x + 13 : x + 20, y + 19, 0x39);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x320, ARMY_ORG_PANEL_ASSETS->image + 0x2828, 48, 32, image_mode);
    army_org_draw_panel_icon(x + 128, y + 12, 0x1A);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    army_org_draw_panel_icon(quantity_x, y - 6, 0x4E);
    army_org_draw_panel_icon(amount_x, y - 6, 0x24);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x840, ARMY_ORG_PANEL_ASSETS->image + 0x5AC8, 16, 8, 11);
    SALE_RECT(pipe_sync, x + 64, window->current[1], x + 68, window->current[3], 0, 0);
    if (INVENTORY_ASSETS->mode == 2) {
        draw_menu_cursor(x - 8, y + 10);
    }
}

/*
 * Display a whole set order. For valid stock indices and positive set price,
 * army_org_get_class_equipment_set_purchase_limit takes the minimum of 99, Goth divided
 * by set price and 99 minus total copies for each nonzero default. Repeated defaults
 * are tested per slot.
 */
static inline void draw_equipment_order(ArmyOrgWindow *window, EquipmentOrder *state, s32 x, s32 y, s32 quantity)
{
    s32 price = 0;
    u32 image_op = 0xFD500000;
    u32 set_tile = 0xF5500000;
    u32 block_op = 0xF3000000;
    u32 size_op = 0xF2000000;
    u32 legend = (u32)D_060047A0;
    u32 end_word = 0x073FF200;
    u32 render_tile = 0xF5400800;
    u16 stock;
    u32 tile_extent;
    u32 call_list = 0xDE000000;
    u32 load_tile = 0x07000000;
    u32 load_sync = 0xE6000000;
    u32 pipe = 0xE7000000;
    {
        tile_extent = 0x000FC0FC;
        COMBAT_DRAW_PAIR(call_list, legend);
        COMBAT_DRAW_PAIR(image_op, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
        COMBAT_DRAW_PAIR(set_tile, load_tile);
        COMBAT_DRAW_PAIR(load_sync, 0);
        COMBAT_DRAW_PAIR(block_op, end_word);
        COMBAT_DRAW_PAIR(pipe, 0);
        COMBAT_DRAW_PAIR(render_tile, 0);
        COMBAT_DRAW_PAIR(size_op, tile_extent);
    }
    /* The class byte at 0x5E9 selects a full set, including defaults already owned. */
    price = army_org_get_class_equipment_set_price(g_army_org_workspace[0x5E9]);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    army_org_load_4bit_panel_texture(D_06000180, ((void **)g_army_org_workspace)[22], 80, 17, 2);
    army_org_draw_panel_icon(x + 61, y + 8, 0x19);
    army_org_draw_magnitude_digits(x + 69, y + 8, state->stock, 2);
    army_org_draw_panel_icon(state->field_17A ? x + 47 : x + 54, y + 18, 0x39);
    {
        COMBAT_DRAW_PAIR(call_list, legend);
        COMBAT_DRAW_PAIR(image_op, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
        COMBAT_DRAW_PAIR(set_tile, load_tile);
        COMBAT_DRAW_PAIR(load_sync, 0);
        COMBAT_DRAW_PAIR(block_op, end_word);
        COMBAT_DRAW_PAIR(pipe, 0);
        COMBAT_DRAW_PAIR(render_tile, 0);
        COMBAT_DRAW_PAIR(size_op, tile_extent);
        stock = state->stock;
    }
    /*
     * Warn for either exceeded limit. Equality with the maximum or available funds
     * passes that comparison.
     */
    if (quantity > stock ||
        g_player_goth < (u32)(price * state->quantity)) {
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_06000120);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, load_tile);
        COMBAT_DRAW_PAIR(load_sync, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(pipe, 0);
    } else {
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_060000C0);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, load_tile);
        COMBAT_DRAW_PAIR(load_sync, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(pipe, 0);
    }
    army_org_draw_alternate_magnitude_digits(x + 46, y + 8, quantity, 2);
    /* Multiply the full set price by the requested number of sets. */
    army_org_draw_alternate_magnitude_digits(x + 10, y + 34, quantity * price, -7);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x320, ARMY_ORG_PANEL_ASSETS->image + 0x2828, 48, 32, 2);
    army_org_draw_panel_icon(x + 86, y + 10, 0x53);
    army_org_draw_panel_icon(x + 66, y + 36, 0x1A);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x300, ARMY_ORG_PANEL_ASSETS->image + 0x27E8, 16, 8, 4);
    army_org_panel_reset_scissor();
    army_org_draw_panel_icon_to_right_and_sync(x, window->current[1] + 24, window->current[2], 0x56);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x320, ARMY_ORG_PANEL_ASSETS->image + 0x2828, 48, 32, 2);
    army_org_draw_panel_icon(x + 10, y + 22, 0x23);
    draw_menu_cursor(x - 8, y + 8);
}

/*
 * Draw the selected page's order from EquipmentOrder. The controller in func_000cd3e8
 * checks funds and quantity before adding copies and debiting Goth.
 */
void army_org_draw_class_set_order(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s32 x, y;
    EquipmentOrder *state;
    s32 quantity;

    if (window_alpha(window, page) == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    state = (EquipmentOrder *)g_army_org_workspace;
    quantity = state->quantity;
    func_0004ef34((void *)D_801EEE70, x + 10, y + 4);

    draw_equipment_order(window, state, x, y, quantity);
}

/* Load the palette for the class change charge. */
static inline void load_palette(u32 address)
{
    COMBAT_DRAW_PAIR(0xFD100000, address);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Return zero for a disabled preview or class 0xFF. Otherwise return the cost of
 * missing defaults for this character and target class.
 */
static inline u32 selection_value(u32 character, u32 class_id, u32 enabled)
{
    if ((enabled != 0) & (class_id != 0xFF)) {
        return army_org_calc_class_change_equipment_cost(character, class_id);
    }
    return 0;
}

/*
 * Draw the member's class change charge using slot as the alpha layer. Each nonzero
 * target default costs its price unless a free stock copy exists or the ID matches a
 * raw or effective slot. Each requirement is checked independently without reserving
 * copies.
 */
void army_org_draw_class_change_cost(void *unused, u8 *screen, s32 slot)
{
    s32 x, y;
    s32 opacity = *(s16 *)(screen + (u8)slot * 2 + 0xE0);
    u8 *state;
    u32 value;
    if (opacity == 0) {
        return;
    }
    x = *(s32 *)(screen + 0xC);
    y = *(s32 *)(screen + 0x10);
    COMBAT_DRAW_PAIR(0xFA000000, opacity | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (opacity == 255) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    state = g_army_org_workspace;
    COMBAT_DRAW_PAIR(0xFD500000, (u32)((ArmyOrgPanelAssets *)state)->image + 0x948);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    /* Read member and class low bytes and the preview enable byte at 0x60C. */
    value = selection_value(state[0x18B], state[0x5E9], state[0x60C]);
    /* Compare all digits against Goth before displaying only the low four. */
    if (value > g_player_goth) {
        load_palette((u32)D_06000120);
    } else {
        load_palette((u32)D_060000C0);
    }

    army_org_draw_alternate_magnitude_digits(x + 4, y + 6, (int)(value), -4);
    army_org_load_4bit_panel_texture((void *)(ARMY_ORG_PANEL_ASSETS->palette + 0x300),
                  (void *)(ARMY_ORG_PANEL_ASSETS->image + 0x27E8), 18, 8, 4);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_draw_4x4_tile(x + 7, y - 6, 3);
    army_org_draw_panel_icon_to_right_and_sync(x + 11, y - 6, *(s32 *)(screen + 0x14), 0x56);
    army_org_load_4bit_panel_texture((void *)(ARMY_ORG_PANEL_ASSETS->palette + 0x320),
                  (void *)(ARMY_ORG_PANEL_ASSETS->image + 0x2828), 48, 16, 2);
    army_org_draw_panel_icon(x + 36, y + 7, 0x1A);
    load_class_labels(g_army_org_workspace);
    army_org_draw_panel_icon(x + 4, y - 7, 0x4B);
}

/* === Formation comparisons === */
/* Display the value below 10000 and the supplied bound otherwise. */
static inline void draw_squad_number(s32 digits, s32 bound, s32 value, s32 top, s32 left)
{
    if (value < 10000)
        bound = value;
    army_org_draw_signed_digits(left, top, bound, digits);
}

/*
 * Compare an original squad with its exchange draft in four columns. Each column maps
 * nine cells to attack rows through data_000dbdd8.rows. Attack sums power times attack
 * count. The second total sums physical and magic defense. Pack capacity is shared
 * across the columns.
 */
void army_org_draw_squad_draft_comparison(s32 unused, s32 window_address, u8 page)
{
    struct {
        s32 movement;
        s32 attack, stats;
        s32 base_attack, base_stats;
        s32 capacity;
        s32 preview_attack, preview_stats, preview_capacity;
    } numbers;
    s32 column_x;
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    u8 *workspace;
    u8 selected;
    u8 comparison;
    ArmyOrgSquad *before;
    ArmyOrgSquad *after;
    s32 attack_y;
    s32 stats_y;
    s32 x;
    s32 y;
    s32 column;
    CombatDrawCommand *scissor;
    s32 *base_stats_out;
    s32 *base_attack_out;

    if (window_alpha(window, page) == 0)
        return;

    x = window->current[0];
    y = window->current[1] - 1;
    load_squad_numbers();
    workspace = g_army_org_workspace;

    /*
     * Window 0x12 pairs the first selection with draft 30 at 0x17D0. The other side
     * uses draft 31 at 0x1806. func_000d60bc copies each 0x36 byte draft back on
     * acceptance and calls army_org_refresh_squad for both.
     */
    if (window->id == 0x12) {
        comparison = 30;
        selected = workspace[0x193];
    } else {
        comparison = 31;
        selected = workspace[0x195];
    }

    before = &ARMY_ORG_WORKSPACE->squads[selected];
    after = &ARMY_ORG_WORKSPACE->squads[comparison];
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3A0, ARMY_ORG_PANEL_ASSETS->image + 0x2F48, 32,
                  48, 2);
    column = 0;
    army_org_draw_panel_icon(x + 46, y + 42, 0x27);
    army_org_draw_panel_icon(x + 88, y + 42, 0x27);
    base_attack_out = &numbers.base_attack;
    load_squad_numbers();
    base_stats_out = &numbers.base_stats;
    attack_y = y + 13;
    stats_y = y + 23;
    column_x = 24;
    for (; column < 4; column++) {
        s32 left = x + column_x;

        numbers.attack = 0;
        numbers.stats = 0;
        numbers.preview_attack = 0;
        numbers.preview_stats = 0;
        numbers.base_attack = 0;
        numbers.base_stats = 0;

        /*
         * Use the proposed outputs from each call. The second call overwrites the
         * shared baseline outputs.
         */
        func_000C0EDC(before, column, &numbers.movement, &numbers.attack, &numbers.stats,
                      base_attack_out, base_stats_out, &numbers.capacity);
        func_000C0EDC(after, column, &numbers.movement, &numbers.preview_attack,
                      &numbers.preview_stats, base_attack_out, base_stats_out,
                      &numbers.preview_capacity);

        /*
         * Color by the complete difference before limiting either displayed total to
         * 9999.
         */
        army_org_load_difference_palette(numbers.preview_attack - numbers.attack);
        draw_squad_number(-4, 9999, numbers.preview_attack, attack_y, left);
        army_org_load_difference_palette(numbers.preview_stats - numbers.stats);
        {
            s32 value = numbers.preview_stats;
            army_org_draw_signed_digits(left, stats_y, value >= 10000 ? 9999 : value, -4);
        }
        column_x += 34;
    }
    army_org_load_difference_palette(numbers.preview_capacity - numbers.capacity);
    army_org_draw_signed_digits(x + 52, y + 44, numbers.preview_capacity, -2);
    /*
     * The two icons compare stored movement bytes. The movement output from the helper
     * is unused here.
     */
    if (before->field_1D != after->field_1D)
        army_org_draw_panel_icon(x + 120, y + 43, 0x44);
    draw_squad_column_labels(x, y);
    army_org_draw_squad_movement_icon(before->field_1D, x + 88, y + 41);
    if (before->field_1D != after->field_1D)
        army_org_draw_squad_movement_icon(after->field_1D, x + 122, y + 41);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x2E0, ARMY_ORG_PANEL_ASSETS->image + 0x27A8, 16,
                  8, 2);
    army_org_draw_panel_icon(x + 34, y + 43, 0x4D);
    /*
     * Use the original squad's legion slot. army_org_validate_member_move can block the
     * loss of a soldier group when the commander's soldier slot count plus one equals
     * the number of squads in that legion.
     */
    if (before->legion != ARMY_ORG_EMPTY_SLOT) {
        ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[before->legion];
        for (column = 0; column < 5; column++) {
            if (legion->squads[column] == selected)
                break;
        }
        army_org_draw_legion_formation_marker(x + 4, y + 39, legion->field_07, (u16)column);
    }
    draw_squad_bottom(x, y, window);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        u32 upper_left, lower_right;
        scissor = g_display_list_cursor++;
        upper_left =
            (0xED000000 | (window->current[0] < 0
                               ? 0
                               : COMBAT_DRAW_FIELD((s32)(window->current[0] * 4.0f), 12, 12))) |
            (window->current[1] < 0 ? 0
                                    : COMBAT_DRAW_FIELD((s32)(window->current[1] * 4.0f), 0, 12));
        scissor->first = upper_left;
        lower_right = (window->current[2] == 320
                           ? 0x4FC000
                           : COMBAT_DRAW_FIELD((s32)(window->current[2] * 4.0f), 12, 12)) |
                      (window->current[3] == 240
                           ? 0x3BC
                           : COMBAT_DRAW_FIELD((s32)(window->current[3] * 4.0f), 0, 12));
        scissor->second = lower_right;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Clear the movement marker and load the squad number sheet. */
static inline void setup_squad_numbers(s32 *marker, u32 end_word, u32 render_tile, u32 tile_extent)
{
    *marker = 0;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, end_word);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(render_tile, 0);
    COMBAT_DRAW_PAIR(0xF2000000, tile_extent);
}

/*
 * Compare one selected squad with a proposed edit. In func_000C0EDC the active edit can
 * remove a member, exchange two cells or substitute the selected member. Removing the
 * leader zeros both proposed totals, capacity and movement. Placement checks live in
 * army_org_check_formation_action.
 */
void army_org_draw_squad_formation_preview(s32 unused, s32 window_address, u8 page)
{
    s32 column_x, origin_y;
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    ArmyOrgSquad *squad;
    s32 x, y, column, slot;
    s32 capacity;
    struct {
        s32 marker, first, second, previous_first, previous_second, next_capacity;
    } stats;
    u8 selected, empty;

    if (window_alpha(window, page) == 0) {
        return;
    }
    x = window->current[0];
    origin_y = window->current[1];
    load_squad_numbers();
    selected = g_army_org_workspace[0x18D];
    squad = (ArmyOrgSquad *)((u32)ARMY_ORG_WORKSPACE->squads + selected * sizeof(*squad));
    capacity = 0;
    y = origin_y - 1;
    empty = 1;
    if (selected < 0x80) {
        slot = 0;
        capacity = slot;
        /*
         * Scan all nine cells for pack contributions. For placement,
         * army_org_check_formation_action tests the selected cell's neighbors using
         * D_801EF474 and D_801EF480. A size 2 arrival needs clear neighbors and a size
         * 2 neighbor can block any arrival.
         */
        for (; slot < 9; ++slot) {
            u8 member = squad->members[slot];
            if (member != ARMY_ORG_EMPTY_SLOT) {
                CharacterRecord *record;
                /*
                 * Soldier IDs use player row zero for this preview.
                 * army_org_update_squad_item_capacity uses class pair (1, 1) for them
                 * when refreshing the pack.
                 */
                record = &g_player_character_records[0].record;
                if (member < 100)
                    record = &g_player_character_records[member].record;
                empty = 0;
                /*
                 * Pack space and formation cost use different sums. The mode 2 cost
                 * check adds two for size 2 or one otherwise, subtracts the outgoing
                 * cost if occupied and rejects six or more.
                 */
                capacity +=
                    class_get_item_capacity(record->primary_class_id, record->secondary_class_id);
            }
        }
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3A0, ARMY_ORG_PANEL_ASSETS->image + 0x2F48, 32,
                  48, 2);
    army_org_draw_panel_icon(x + 46, y + 43, 0x27);
    army_org_draw_panel_icon(x + 88, y + 43, 0x27);
    setup_squad_numbers(&stats.marker, 0x073FF200, 0xF5400800, 0x000FC0FC);

    /* At 0x9AC20 retail clears the marker for an invalid squad. Only the valid path initializes
     * next_capacity before the later marker test. */
    if (selected >= 0x80) {
        stats.marker = 0;
    } else {
        stats.next_capacity = 0;
        {
            s32 *second_ptr, *first_before;
            s32 first_y, second_y;
            column = 0;
            second_ptr = &stats.second;
            first_before = &stats.previous_first;
            first_y = y + 13;
            second_y = y + 23;
            column_x = 24;
        next_column: {
                s32 left, value, shown, fits;
                stats.first = 0;
                stats.second = 0;
                stats.previous_first = 0;
                stats.previous_second = 0;
                /*
                 * The helper writes proposed attack and combined defense followed by
                 * their baselines. Its leader preview bits at 0xA4 give an occupied
                 * candidate cell (0x100) priority over a replacement member (0x400). It
                 * clears both after the scan.
                 */
                func_000C0EDC(squad, column, &stats.marker, &stats.first, second_ptr, first_before,
                              &stats.previous_second, &stats.next_capacity);
                /* Compare the raw totals even if both will display 9999. */
                army_org_load_difference_palette(stats.first - stats.previous_first);
                shown = 9999;
                value = stats.first;
                left = x + column_x;
                fits = value < 10000;
                if (fits)
                    shown = value;
                army_org_draw_signed_digits(left, first_y, shown, -4);
                army_org_load_difference_palette(stats.second - stats.previous_second);
                value = stats.second;
                fits = value <= 9999;
                shown = fits ? value : 9999;
                army_org_draw_signed_digits(left, second_y, shown, -4);
            }
            column++;
            column_x += 34;
            if (column < 4)
                goto next_column;
        }
        /*
         * Capacity is the proposed sum of class contributions. On commit,
         * army_org_commit_squad updates the pack and marks newly assigned members with
         * 0x08. Only new assignments without the soldier flag reduce free_members.
         */
        army_org_load_difference_palette(stats.next_capacity - capacity);
        army_org_draw_signed_digits(x + 52, y + 44, stats.next_capacity, -2);
        if (empty || stats.marker != squad->field_1D)
            army_org_draw_panel_icon(x + 120, y + 43, 0x44);
    }
    draw_squad_column_labels(x, y);
    /*
     * The original icon requires an occupied squad. On the valid path a zero proposed
     * capacity suppresses the new icon.
     */
    if (!empty)
        army_org_draw_squad_movement_icon(squad->field_1D, x + 88, y + 41);
    /*
     * In mode 1 the helper reuses five movement bytes across both scans. A shorter
     * proposal can retain a trailing old type. The first D_80186FBC priority present
     * wins, so compare against the freshly cleared input in
     * army_org_get_squad_movement_type after a removal.
     */
    if (stats.next_capacity) {
        if (empty && stats.marker != ARMY_ORG_EMPTY_SLOT) {
            army_org_draw_squad_movement_icon((u8)stats.marker, x + 122, y + 41);
        } else if (stats.marker != squad->field_1D) {
            army_org_draw_squad_movement_icon((u8)stats.marker, x + 122, y + 41);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x2E0, ARMY_ORG_PANEL_ASSETS->image + 0x27A8, 16,
                  8, 2);
    army_org_draw_panel_icon(x + 34, y + 43, 0x4D);
    if (!empty) {
        if (squad->legion != ARMY_ORG_EMPTY_SLOT) {
            ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[squad->legion];

            /*
             * Use the original squad's link to locate its slot in the legion formation.
             */
            for (slot = 0; slot < 5; slot++) {
                if (legion->squads[slot] == selected)
                    break;
            }
            army_org_draw_legion_formation_marker(x + 4, y + 39, legion->field_07, (u16)slot);
        }
    }
    draw_squad_bottom(x, y, window);
}
