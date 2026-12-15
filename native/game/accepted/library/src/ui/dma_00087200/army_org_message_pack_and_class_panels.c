/*
 * Army organization callbacks for portrait text, roster excess, squad packs and class
 * equipment. PanelAssets reads the item and equipment banks, the class selection at
 * 0x5E8, pack range at 0x1BE4 and four stock indices at 0x1BEE. Window page selects the
 * alpha layer. Check army_org_build_class_requirement_chart for chart scaling and
 * army_org_can_change_class for the tests behind the preview.
 */
#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/army_org_class_panel_draw.h"
#include "game/army_org_draw_calls.h"
#include "game/army_org_menu_panel.h"
#include "game/army_org_motion.h"
#include "game/army_org_panel_draw.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_sprite_preview.h"
#include "game/army_org_squad_panel.h"
#include "game/boot_euler_matrix.h"
#include "game/character_equipment.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/equipment_data.h"
#include "game/ovl01_sprite.h"
#include "game/sprite_sequence.h"

typedef struct {
    u8 pad_00[0x18];
    u32 equipment_bank;
    u32 item_bank;
    u8 pad_20[0x38];
    void *image_58;
    u8 pad_5C[8];
    u8 *assets_64;
    void *images[2];
    void *palettes[2];
    u8 pad_78[0x22];
    u8 field_9A;
    u8 pad_9B[0x5E8 - 0x9B];
    u16 selected_class;
    u8 pad_5EA[0x1BE4 - 0x5EA];
    PanelScrollRange range;
    u8 pad_1BEC[2];
    u16 inventory_indices[4];
    u16 values_1BF6[3];
    u16 field_1BFC;
    u16 equipment[4];
    u8 pad_1C06[0x1ED0 - 0x1C06];
    CombatDrawVertex *radial_vertices;
} PanelAssets;

typedef char PanelEquipmentOffsetCheck[ARMY_ORG_OFFSETOF(PanelAssets, equipment) == 0x1BFE ? 1 : -1];

/* PanelText starts its 48 row pointers at offset 0x500 in the window payload. */
typedef struct {
    u8 pad_00[0x500];
    s8 *rows[48];
    u8 field_5C0;
    u8 first;
    u8 field_5C2;
    u8 visible;
    u8 count;
    u8 row_height;
} PanelText;

#define PANEL_ASSETS ((PanelAssets *)g_army_org_workspace)

const ArmyOrgPanelLists D_801EE7E8 = {
    {
        { 0xE7000000, 0x00000000 },
        { 0xE7000000, 0x00000000 },
        { 0xE3000A01, 0x00000000 },
        { 0xE7000000, 0x00000000 },
        { 0xD9000000, 0x00000000 },
        { 0xD9FFFFFF, 0x00200404 },
        { 0xE200001C, 0x0F0A4000 },
        { 0xFC121824, 0xFF33FFFF },
        { 0xFA000000, 0xFFFFFFFF },
        { 0xE3000F00, 0x00000000 },
        { 0xE3000C00, 0x00080000 },
        { 0xE3001001, 0x00000000 },
        { 0xE3001201, 0x00003000 },
        { 0xE3001402, 0x00000C00 },
        { 0xE7000000, 0x00000000 },
        { 0xDF000000, 0x00000000 },
    },
    {
        { 0xE7000000, 0x00000000 },
        { 0xE3001001, 0x00008000 },
        { 0xD7000002, 0x80008000 },
        { 0xDF000000, 0x00000000 },
    }
};

extern CombatDrawCommand data_000db980[];
extern const double D_801EF930;
extern u8 D_06003FE8[];
extern u32 g_player_goth;
extern u8 D_06000120[];
extern u8 D_060000C0[];

s32 army_org_get_roster_excess_counts(u8 *a, u8 *b);
void army_org_draw_panel_icon_to_right(s32 x, s32 y, s32 right, s32 index);
void army_org_draw_sprite_frame_strips(s32 x, s32 y, u8 index);
void army_org_step_class_change_motion(ArmyOrgMotion *motion, s32 *x, s32 *y);
extern void army_org_draw_scaled_strip_row_1(s32 x0, s32 y0, s32 x1, s32 y1);

typedef struct {
    u8 pad_00[ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)];
    s16 alpha[2];
} WindowLayers;

static inline s16 window_alpha(const ArmyOrgWindow *window, u8 page)
{
    const WindowLayers *layers = (const WindowLayers *)window;

    return layers->alpha[page];
}

/* === Messages and roster limits === */
/*
 * Draw the active 40 by 48 portrait if loaded, then the visible text rows. The window
 * supplies the origin and row spacing comes from its data.
 */
void army_org_draw_portrait_message(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = window_alpha(window, page);
    s32 x;
    s32 y;
    PanelText *text;
    s32 row;
    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    {
        PanelAssets *assets = PANEL_ASSETS;
        /* The active halfword at 0x24EC selects both image and palette. */
        u16 portrait = ARMY_ORG_SPRITE_PREVIEW->active;
        if (assets->images[portrait] != 0) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
            army_org_load_8bit_panel_texture(assets->palettes[portrait], assets->images[portrait], 0x28, 0x30);
            army_org_draw_panel_icon(x + 4, y + 4, 0x1C);
            army_org_draw_panel_border(x + 4, y + 4, x + 0x2C, y + 0x34);
        }
    }
    text = window->data;
    for (row = 0; row < text->visible; row++) {
        /* Stop issuing text calls at count even on a partially filled last page. */
        if (text->first + row < text->count) {
            func_0004ef34(((PanelText *)window->data)->rows[text->first + row], x + 0x34,
                       y + 6 + row * text->row_height);
        }
    }
}

/*
 * Show excess squads above 29 and members above 95 using internal counts. Each field
 * has one digit. The first nonzero results occur at 30 squads and 96 members.
 */
void army_org_draw_roster_excess_counts(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)(u32)window_address;
    s16 alpha = window_alpha(window, page);
    s32 x;
    s32 y;
    u8 values[2];
    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    load_panel_numbers();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    /*
     * Only the two output bytes feed the panel. The helper also returns an excess flag.
     */
    army_org_get_roster_excess_counts(&values[0], &values[1]);
    {
        s32 first = values[0];
        s32 second = values[1];
        /* Negate each excess for the palette only. The number remains positive. */
        army_org_load_difference_palette(-first);
        army_org_draw_signed_digits(x + 0x24, y + 9, first, 1);
        army_org_load_difference_palette(-second);
        army_org_draw_signed_digits(x + 0x48, y + 9, second, 1);
    }
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x560, ARMY_ORG_PANEL_ASSETS->image + 0x44F8, 0x30, 0x10, 2);
    army_org_draw_panel_icon(x + 8, y + 4, 0x74);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x580, ARMY_ORG_PANEL_ASSETS->image + 0x4678, 0x20, 0x10, 2);
    army_org_draw_panel_icon(x + 0x30, y + 4, 0x75);
}

/* === Selected squad pack === */
/* Bias the workspace base by the selected squad stride so squads[0] refers to it. */
static inline ArmyOrgWorkspace *selected_squad_origin(void)
{
    s32 slot = ((ArmyOrgSelection *)g_army_org_workspace)->squad;
    return (ArmyOrgWorkspace *)(g_army_org_workspace + sizeof(ArmyOrgSquad) * slot);
}

/* Draw a zero based item tile after the 0x200 byte palette in the item bank. */
static inline void draw_item_tile(u16 tile, s32 top, s32 x, u8 *state)
{
    u32 image_offset = tile * 256 + 512;

    COMBAT_DRAW_PAIR(0xFD500000, (u32)((const PanelAssets *)state)->item_bank + image_offset);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    army_org_draw_panel_icon(x + 4, top, 0x1B);
}

/* Convert a nonzero item ID to its tile index. */
static inline void draw_item_at(s32 top, s32 item, s32 x, u8 *state)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    draw_item_tile((u16)(item - 1), top, x, state);
}

/* Load item colors and draw the icon at the visible row's 16 pixel pitch. */
static inline void draw_squad_item_icon(s32 item, s32 y, s32 row, s32 x)
{
    u8 *state;

    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    state = g_army_org_workspace;
    {
        u32 bank = ((const PanelAssets *)state)->item_bank;
        COMBAT_DRAW_PAIR(0xFD100000, bank);
    }
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    draw_item_at(row * 16 + y + 24, item, x, state);
}

/*
 * Draw the leader and up to five pack positions for the squad at 0x18C. The pack cursor
 * uses capacity minus one as its last index. In func_000d70a0 a replacement releases
 * the old reservation and assigns a free copy of the new item. The stock list's final
 * row removes an item instead.
 */
void army_org_draw_squad_pack_list(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s32 x = window->current[0];
    s32 y = window->current[1];
    s16 alpha = window_alpha(window, page);
    PanelScrollRange *range = &PANEL_ASSETS->range;
    s32 count, row;
    u32 squad_slot;
    u8 *state;

    if (alpha == 0) {
        return;
    }

    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 255) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        state = g_army_org_workspace;
        cmd->first = 0xFC119623;
        cmd->second = 0xFF2FFFFF;
        squad_slot = ((ArmyOrgSelection *)state)->squad;
        g_display_list_cursor = cmd + 1;
    }

    /* The panel tests the selection against 0x80 before indexing the workspace. */
    if (squad_slot < 128) {
        ArmyOrgSquad *squad = (ArmyOrgSquad *)(state + sizeof(ArmyOrgSquad) * squad_slot +
                                                ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads));
        /*
         * The leader field indexes one of nine formation cells, which supplies the
         * member ID.
         */
        func_0004ef34(&g_player_character_records[squad->members[squad->leader]], x + 4, y + 6);
        /*
         * item_count includes vacant positions. The caller keeps first plus each
         * visible row within the ten item slots.
         */
        count = selected_squad_origin()->squads[0].item_count;
        for (row = 0; (count < 5 ? row < count : row < 5); row++) {
            s32 slot = row + range->first;
            s32 item = selected_squad_origin()->squads[0].items[slot];

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
            army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0,
                          ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16, 16, 2);
            army_org_draw_panel_icon(x + 4, y + row * 16 + 24, 0x13);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            /* Mode 1 highlights the destination even when its item ID is zero. */
            if ((s16)range->field_00 == slot && PANEL_ASSETS->field_9A == 1) {
                army_org_draw_blue_highlight(x, y + row * 16 + 24, window->current[2], y + row * 16 + 40,
                              window_alpha(window, page));
                if (item) {
                    load_highlight_palette();
                    func_0004ef34(item_get_name(item), x + 20, y + row * 16 + 25);
                    func_00050614();
                }
            } else if (item) {
                func_0004ef34(item_get_name(item), x + 20, y + row * 16 + 25);
            }
            if (item) {
                draw_squad_item_icon(item, y, row, x);
            }
        }
    }
    army_org_panel_reset_scissor();
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x4E0, ARMY_ORG_PANEL_ASSETS->image + 0x3C48, 32, 8, 2);
    army_org_draw_panel_icon(x + 42, y - 3, 0x2D);
    {
        u16 tail_slot;
        CombatDrawCommand *cmd;
        u8 *panel;
        cmd = g_display_list_cursor;
        cmd->first = 0xE7000000;
        panel = g_army_org_workspace;
        cmd->second = 0;
        tail_slot = ((ArmyOrgSelection *)panel)->squad;
        g_display_list_cursor = cmd + 1;
        if (tail_slot < 128) {
            army_org_draw_list_scrollbar(window, range, 24, -12);
            /*
             * The cursor uses any nonzero mode and subtracts first to obtain a screen
             * row.
             */
            if (PANEL_ASSETS->field_9A) {
                draw_menu_cursor(x - 8, ((s16)range->field_00 - range->first) * 16 + y + 26);
            }
        }
    }
}

/* === Class requirements and equipment animation === */
#define WORK g_army_org_workspace
#define ASSETS (PANEL_ASSETS->assets_64)
#define BANK (PANEL_ASSETS->equipment_bank)

static inline double ring_pi(void)
{
    return D_801EF930;
}

/* Load a small palette for the chart or price digits. */
static inline void load_palette(u32 address)
{
    COMBAT_DRAW_PAIR(0xFD100000, address);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Load the 256 color palette for equipment or other panel sprites. */
static inline void load_equipment_palette(u32 palette)
{
    COMBAT_DRAW_PAIR(0xFD100000, palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Step the sequence at the workspace offset and draw its frame relative to (x, y). */
static inline void draw_panel_sprite(s32 offset, s32 x, s32 y, s32 dy)
{
    SpriteSequence *sequence = (SpriteSequence *)(WORK + offset);
    func_0006e660(sequence);
    army_org_draw_sprite_frame_strips(x + sequence->x, y + (sequence->y + dy), sequence->frame);
}

/* Draw the 256 byte equipment tile indexed by the nonzero ID. */
static inline void draw_equipment_tile(u16 item, s32 x, s32 y)
{
    u16 tile = item - 1;
    u32 offset = tile * 256 + 512;
    COMBAT_DRAW_PAIR(0xFD500000, BANK + offset);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    army_org_draw_panel_icon(x, y, 0x1B);
}

/* Emit the six triangles that meet at the chart center. */
static inline void draw_ring_faces(void)
{
    COMBAT_DRAW_PAIR(0x06000204, 0x00000406);
    COMBAT_DRAW_PAIR(0x06000608, 0x0000080A);
    COMBAT_DRAW_PAIR(0x06000A0C, 0x00000C02);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Apply the page alpha and choose the opaque or blended chart mode. */
static inline void set_ring_alpha(s32 alpha)
{
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)alpha);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 255) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
}

/*
 * Draw the selected member's requirement chart and advance the four equipment
 * sequences. The chart builder scales the current class to 135 for size 2 or 185
 * otherwise. It expands positive gaps below 16 by adding 16 before clamping again.
 * Deficit flags still compare raw stats with the requirement bytes.
 */
static inline void draw_equipment_panel(u8 *buffer, ArmyOrgWindow *window, u8 page)
{
    u16 equipment[4];
    s32 dx, dy, last_dx, last_dy;
    s32 x, y, index, member, portrait;
    s32 mask, palette_offset;
    const CharacterRecord *character;
    SpriteSequence *sequence;

    if (!window_alpha(window, page))
        return;
    x = window->current[0];
    y = window->current[1];
    /*
     * This project's bcopy takes the source first. Copy the prepared vertices from the
     * pointer at 0x1ED0 into the draw buffer at +0x4C0.
     */
    bcopy(PANEL_ASSETS->radial_vertices, buffer + 0x4C0, 0x210);
    portrait = ARMY_ORG_SPRITE_PREVIEW->active;
    member = (s16)((ArmyOrgSelection *)WORK)->member;
    character = &g_player_character_records[member].record;
    army_org_panel_reset_scissor();
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)window_alpha(window, page));
    COMBAT_DRAW_PAIR(0xDE000000, (u32)data_000db980);
    if ((member != 0) & (member < PLAYER_CHARACTER_TABLE_COUNT)) {
        COMBAT_DRAW_PAIR(0x0100700E, (u32)(buffer + 0x4C0));
        draw_ring_faces();
        COMBAT_DRAW_PAIR(0x0100E01C, (u32)(buffer + 0x530));
        /*
         * Bits 0 through 5 at 0x7C mark unmet strength, vitality, intelligence,
         * mentality, agility and dexterity minima. Emit a sector if either adjacent
         * axis is short.
         */
        if (WORK[0x7C] & 3) {
            COMBAT_DRAW_PAIR(0x050E1012, 0);
        }
        if (WORK[0x7C] & 6) {
            COMBAT_DRAW_PAIR(0x050E1214, 0);
        }
        if (WORK[0x7C] & 0x0C) {
            COMBAT_DRAW_PAIR(0x050E1416, 0);
        }
        if (WORK[0x7C] & 0x18) {
            COMBAT_DRAW_PAIR(0x050E1618, 0);
        }
        if (WORK[0x7C] & 0x30) {
            COMBAT_DRAW_PAIR(0x050E181A, 0);
        }
        /* Mask 0x21 joins the last axis back to the first. */
        if (WORK[0x7C] & 0x21) {
            COMBAT_DRAW_PAIR(0x050E1A10, 0);
        }
        draw_ring_faces();
        COMBAT_DRAW_PAIR(0x0100C018, (u32)(buffer + 0x610));
        COMBAT_DRAW_PAIR(0x06000204, 0x406);
        COMBAT_DRAW_PAIR(0x06080A0C, 0x00080C0E);
        COMBAT_DRAW_PAIR(0x06101214, 0x00101416);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        set_ring_alpha(window_alpha(window, page));
        army_org_load_4bit_panel_texture(ASSETS + 0x260, ASSETS + 0xB920, 16, 8, 6);
        army_org_draw_panel_icon_to_right(108, 33, 134, 0x69);
        /* Omit the interval when both bound bytes at 0x7D and 0x7E are 0xFF. */
        if ((*(u32 *)(WORK + 0x7C) & 0xFFFF00) == 0xFFFF00) {
            palette_offset = 0;
        } else {
            /*
             * Map 0 through 100 to a 25 pixel span. The character mark starts two
             * pixels left of the bounds' origin.
             */
            army_org_draw_panel_icon_to_right((s32)(WORK[0x7D] / 100.0f * 25.0f + 108.0f), 33,
                          (s32)(WORK[0x7E] / 100.0f * 25.0f + 108.0f), 0x6B);
            /*
             * Alignment outside the inclusive bounds sets bit 0x40, selecting offset
             * 0x20.
             */
            palette_offset = (WORK[0x7C] >> 1) & 32;
        }
        army_org_load_4bit_panel_texture(ASSETS + (palette_offset + 0x280), ASSETS + 0xB960, 16, 65, 2);
        army_org_draw_panel_icon(112, 20, 0x61);
        army_org_draw_panel_icon((s32)((character->alignment / 100.0f * 25.0f + 106.0f) - 0.0f), 28, 0x6D);
        load_palette((u32)ASSETS + 0x2C0);
        army_org_draw_panel_icon(108, 38, 0x64);
        army_org_draw_panel_icon(133, 38, 0x64);
        army_org_draw_panel_icon(106, 41, 0x63);
        army_org_draw_panel_icon(132, 41, 0x62);
        mask = 1;
        for (index = 0; index < 6; index++) {
            float angle, radius = 33.0f;
            s32 left, top;
            /*
             * The vertical labels sit five pixels closer to the center than the other
             * four.
             */
            if (((index == 0) | (index == 3)) != 0)
                radius = 28.0f;
            angle = (index * 60.0f + 90.0f) / 180.0f * ring_pi();
            left = (s32)(func_00020bf0(angle) * radius);
            top = (s32)(-sinf(angle) * radius);
            if (mask & WORK[0x7C]) {
                load_palette((u32)ASSETS + 0x2A0);
            } else {
                load_palette((u32)ASSETS + 0x280);
            }
            mask *= 2;
            army_org_draw_panel_icon(left + 52, top + 49, (u16)(index + 0x5B));
        }
    } else {
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        set_ring_alpha(window_alpha(window, page));
    }

    load_equipment_palette((u32)ASSETS + 0x20);
    draw_panel_sprite(0x1E30, x, y, 0);
    load_equipment_palette(BANK);
    for (index = 0; index < 4; index++) {
        sequence = (SpriteSequence *)(WORK + 0x1E60) + index;
        equipment[index] = 0;
        /*
         * Read the incoming frame before stepping the sequence. Frame 1 uses target
         * defaults and frames 2 and above use the cached effective equipment at 0x1BFE.
         */
        if (sequence && sequence->flags) {
            if (sequence->frame >= 2) {
                /* KMC adds the slot displacement before the equipment array offset. */
                equipment[index] = ((u16 *)((u32)WORK + (index << 1)))
                    [ARMY_ORG_OFFSETOF(PanelAssets, equipment) / sizeof(u16)];
            } else if (sequence->frame == 1) {
                u8 class_id = WORK[0x5E9];
                equipment[index] = g_army_org_default_equipment_getters[index](class_id, class_id);
            }
            /* Leave incoming frame 3 for the pass after the member sprite. */
            if (sequence->frame != 3) {
                func_0006e660(sequence);
                army_org_step_class_change_motion((ArmyOrgMotion *)(WORK + 0x1ED4) + index, &dx, &dy);
                if (equipment[index]) {
                    /* The sequence update can change the frame. */
                    switch (sequence->frame) {
                    case 2:
                    case 3:
                        draw_equipment_tile(equipment[index], (index & 1) * 22 + dx + 30,
                                            index / 2 * 4 + dy + 140);
                        break;
                    case 1:
                        draw_equipment_tile(equipment[index], (index & 1) * 22 + dx + 250,
                                            index / 2 * 22 + dy + 56);
                        break;
                    }
                }
                equipment[index] = 0;
            }
        }
    }
    sequence = (SpriteSequence *)(WORK + 0x1E30);
    if ((!sequence->flags || sequence->frame) && ARMY_ORG_SPRITE_PREVIEW->tables[portrait]) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3001001, 0);
        COMBAT_DRAW_PAIR(0xE200001C, 0x005041C8);
        COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x1403BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        /*
         * The family check in func_000d0150 enables this byte for families 1, 2 and 5.
         * Final class eligibility has additional tests.
         */
        if (WORK[0x60C]) {
            func_00070988(ARMY_ORG_SPRITE_PREVIEW->tables[portrait], x + 34, window->current[3] - 2);
        }
        army_org_panel_reset_scissor();
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    army_org_panel_set_alpha(window_alpha(window, page));
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    load_equipment_palette((u32)ASSETS + 0x20);
    draw_panel_sprite(0x1E40, x, y, 20);
    draw_panel_sprite(0x1E50, x, y, 0);
    load_equipment_palette(BANK);
    /* Only deferred nonzero equipment IDs remain for this pass. */
    for (index = 0; index < 4; index++) {
        if (equipment[index]) {
            sequence = (SpriteSequence *)(WORK + 0x1E60) + index;
            if (sequence->flags) {
                func_0006e660(sequence);
                army_org_step_class_change_motion((ArmyOrgMotion *)(WORK + 0x1ED4) + index, &last_dx, &last_dy);
                draw_equipment_tile(equipment[index], (index & 1) * 22 + last_dx + 30,
                                    index / 2 * 4 + last_dy + 140);
            }
        }
    }
}

/* Use the callback's draw buffer and window page for the chart and moving equipment. */
void army_org_draw_class_change_preview(s32 buffer, s32 window_address, u8 page)
{
    draw_equipment_panel((u8 *)buffer, (ArmyOrgWindow *)window_address, page);
}

/* === Class set stock and cost === */
/* Return the row displacement added to the panel origin. */
static inline s32 equipment_y(long last, long y)
{
    return y + last;
}

/* Stretch a background strip across the equipment label area. */
static inline void draw_capacity_area(s32 y, s32 x, s32 row)
{
    s32 upper = equipment_y(row * 16 + 8, y);
    army_org_draw_scaled_strip_row_1(x + 22, upper, x + 110, upper + 8);
}

/* Restore the slot's alpha and render mode after drawing a strip. */
static inline void restore_slot_alpha(s32 alpha)
{
    COMBAT_DRAW_PAIR(0xFA000000, (u32)(0xFFFFFF00 | (u8)alpha));
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 255) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
}

/* Shade a row whose equipment stack has reached 99. */
static inline void draw_capacity_strip(s32 x, s32 y, s32 row, s32 alpha)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFA000000, alpha <= 128 ? (u32)(0xFFFFFF00 | (u8)alpha) : 0xFFFFFF80);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)ARMY_ORG_PANEL_ASSETS->image + 0x5B48);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000240);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x240);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
    {
        u32 palette = (u32)ARMY_ORG_PANEL_ASSETS->palette + 0x8E0;
        COMBAT_DRAW_PAIR(0xFD100000, palette);
    }
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    draw_capacity_area(y, x, row);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
}

/* Draw the equipment name alongside its icon. */
static inline void draw_equipment_label(int row, s32 x, int y, u16 id)
{
    void *label = equipment_get_name(id);
    func_0004ef34(label, x + 22, equipment_y(row * 16 + 5, y));
}

/* Look up the icon by equipment slot and draw it at the compacted row position. */
static inline void draw_equipment_icon(u16 *equipment, int row, s32 slot, s32 x, int y)
{
    u8 *state;
    u32 bank;
    u32 offset;
    s32 top;

    state = g_army_org_workspace;
    bank = ((PanelAssets *)state)->equipment_bank;
    COMBAT_DRAW_PAIR(0xFD100000, bank);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    top = row * 16;
    top += y;
    top += 4;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    offset = (u16)(equipment[slot] - 1) * 256 + 512;
    COMBAT_DRAW_PAIR(0xFD500000, ((PanelAssets *)state)->equipment_bank + offset);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    army_org_draw_panel_icon(x + 4, top, 0x1B);
}

/*
 * Draw equipped and total copies. A missing inventory row (0x1FF) gets only the
 * separator.
 */
static inline void draw_stock_values(int index, s32 y, s32 x, long row_offset)
{
    s32 number_x;
    s32 top;

    top = row_offset + y;
    top += 8;
    number_x = x + 113;
    if (index == EQUIPMENT_INVENTORY_NOT_FOUND) {
        army_org_draw_panel_icon(x + 128, top, 0x19);
    } else {
        u8 used = g_equipment_inventory[index].equipped_count;
        u8 total = g_equipment_inventory[index].total_count;
        army_org_draw_magnitude_digits(number_x, top, used, 2);
        army_org_draw_panel_icon(x + 128, top, 0x19);
        army_org_draw_magnitude_digits(x + 137, top, total, 2);
    }
}

/*
 * Draw four slot backgrounds for the selected class and pack nonempty entries into
 * consecutive rows. Keep the index list from army_org_build_class_equipment_indices
 * aligned with the same four default getters.
 */
static inline void draw_class_equipment_panel(ArmyOrgWindow *window, u8 page)
{
    s32 alpha = window_alpha(window, page);
    s32 x, y, slot, row;
    u16 selected_class;
    u8 class_id;
    u16 equipment[4];

    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    selected_class = PANEL_ASSETS->selected_class;

    army_org_panel_set_alpha(alpha);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0, ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16, 16, 2);
    class_id = ((u32)selected_class) & 0xff;
    for (slot = 0; slot < 4; slot++) {
        army_org_draw_panel_icon(x + 4, y + slot * 16 + 4, 0x13);
        equipment[slot] = g_army_org_default_equipment_getters[slot](class_id, class_id);
    }
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        u8 *state = g_army_org_workspace;
        cmd->first = 0xDE000000;
        cmd->second = (u32)D_060047F0;
        g_display_list_cursor = cmd + 1;
        army_org_load_4bit_panel_texture(D_06000180, ((PanelAssets *)state)->image_58, 80, 17, 2);
    }
    row = 0;
    for (slot = 0; slot < 4; slot++) {
        int index;
        long row_offset;

        index = PANEL_ASSETS->inventory_indices[slot];
        /* A zero default produces 0xFFFF and consumes no stock row. */
        if (index == 0xffff) {
            continue;
        }
        row_offset = row * 16;
        draw_stock_values(index, y, x, row_offset);
        row++;
    }
    row = 0;
    for (slot = 0; slot < 4; slot++) {
        if (equipment[slot] != 0) {
            u16 index = PANEL_ASSETS->inventory_indices[slot];
            /*
             * Unlike the count pass, this lookup assumes a valid stock index for each
             * nonzero ID. The strip tests equality with 99.
             */
            if (g_equipment_inventory[index].total_count == EQUIPMENT_INVENTORY_MAX_STACK) {
                draw_capacity_strip(x, y, row, alpha);
                restore_slot_alpha(alpha);
                COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            } else {
                COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                restore_slot_alpha(window_alpha(window, page));
                COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
            draw_equipment_icon(equipment, row, slot, x, y);
            draw_equipment_label(row, x, y, equipment[slot]);
            row++;
        }
    }
    army_org_panel_reset_scissor();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06003FE8);
    army_org_draw_panel_icon(x + 32, y - 5, 0x2C);
    army_org_draw_panel_icon(x + 108, y - 5, 0x2E);
}

/* Draw stock for the window's selected page without changing inventory. */
void army_org_draw_class_set_stock(s32 unused, s32 window_address, u8 page)
{
    draw_class_equipment_panel((ArmyOrgWindow *)window_address, page);
}

/*
 * Show the entire default set price and three counts from
 * army_org_count_class_change_availability. Existing gear gives no discount here. For
 * the charge to a particular member see army_org_calc_class_change_equipment_cost.
 */
void army_org_draw_class_set_price_and_counts(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = window_alpha(window, page);
    s32 x, y, slot;
    s32 price;
    u8 class_id;

    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    load_panel_numbers();
    slot = 0;
    price = 0;
    class_id = g_army_org_workspace[0x5E9];
    /* Add each nonzero slot at full price, including repeated IDs. */
    for (; slot < 4; slot++) {
        u16 equipment = g_army_org_default_equipment_getters[slot](class_id, class_id);
        if (equipment != 0) {
            price += g_equipment_table[equipment].price;
        }
    }
    /* Exact funds use the ordinary palette. Compare before formatting six digits. */
    if (price > g_player_goth) {
        load_palette((u32)D_06000120);
    } else {
        load_palette((u32)D_060000C0);
    }
    army_org_draw_alternate_magnitude_digits(x + 4, y + 38, price, -6);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    army_org_load_4bit_panel_texture(D_06000180, PANEL_ASSETS->image_58, 80, 17, 2);
    /*
     * At 0x1BF6 show N current members. The last field at 0x1BFA adds A other members
     * passing army_org_can_change_class, including its event flag 3 and field_36 == 99
     * checks for targets 0x22 and 0x23.
     */
    army_org_draw_magnitude_digits(x + 8, y + 14, PANEL_ASSETS->values_1BF6[0], -2);
    army_org_draw_panel_icon(x + 24, y + 14, 0x19);
    /*
     * The middle field adds to N the minimum of A and each default's total minus
     * equipped count. Its producer narrows each stock index to u8 and tests slots
     * independently.
     */
    army_org_draw_magnitude_digits(x + 33, y + 14, PANEL_ASSETS->values_1BF6[1], -2);
    army_org_draw_panel_icon(x + 49, y + 14, 0x19);
    army_org_draw_magnitude_digits(x + 58, y + 14, PANEL_ASSETS->values_1BF6[2], -2);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x300, ARMY_ORG_PANEL_ASSETS->image + 0x27E8, 16, 8, 4);
    army_org_panel_reset_scissor();
    army_org_draw_panel_icon_to_right_and_sync(x, window->current[1] + 28, window->current[2], 0x56);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x320, ARMY_ORG_PANEL_ASSETS->image + 0x2828, 48, 32, 2);
    army_org_draw_panel_icon(x + 54, y + 40, 0x1A);
    army_org_draw_panel_icon(x + 8, y + 26, 0x23);
}
