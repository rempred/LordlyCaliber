/*
 * Shared stage map panels, list navigation and route markers.
 * Panel fields 0x22 and 0x23 carry the first message index and header style for the message
 * callback. D_80214AF8 holds consecutive strings and D_80214C30 gives the line count at each
 * starting index. Keep those tables aligned when adding text.
 *
 * List callers pass a ScenarioCursor layout through ShopCategoryRow. Tune the visible count
 * in the caller for a local layout change. The route helper updates three marker bytes
 * alongside the cells in D_801F36C4.
 */
#include "common/types.h"
#include "game/stage_map_camera_pointer.h"
#include "game/combat_draw_commands.h"
#include "game/ovl09_draw.h"
#include "game/ovl16_rectangle.h"
#include "game/panel_constructor.h"
#include "game/panel_list_aliases.h"
#include "game/rect_0015f964.h"
#include "game/scenario_item_views.h"
#include "game/scenario_loader_165fc0.h"
#include "game/scenario_loader_draw.h"

typedef struct {
    u8 pad0[0xC8];
    u8 *image;
    u8 *palette;
} PanelTextures;

typedef struct ShopCategoryRow {
    s16 first_index;
    u16 field_02;
    u16 field_04;
    s16 last_index;
    u16 field_08;
} ShopCategoryRow;

typedef double f64;

static const s8 s_blankTerrain[8] = "  ";

/* Use an array to keep KMC from emitting a second copy of the double. */
static const f64 D_80214E48[1] = { 41.0 };

extern s32 D_80214F4C;
extern u8 g_high_res_mode;
extern u16 *D_800C4C4C;
extern const u16 D_80212518[];
extern const u8 D_80212410[];
extern u8 D_80213648[];
extern s32 D_801F0DE0[];
extern s32 D_801F0DE8[];
extern s32 D_801F36C4[];
extern u8 D_80213780;
extern u8 D_80213781;
extern void *D_80214EAC;
extern void *D_80214EA4;
extern void *D_80214EA8;
extern void *D_80214F54;
extern void *D_80214E88;
void *D_80214F58;
void *D_80214E8C;

/* The terrain and prompt strings share a loaded span with the writable panel state. */
static s8 s_terrain_3F30[8] = "Highway";
static s8 s_terrain_3F38[8] = "Bridge";
static s8 s_terrain_3F40[8] = "Plain";
static s8 s_terrain_3F48[8] = "Barrens";
static s8 s_terrain_3F50[8] = "Forest";
static s8 s_terrain_3F58[8] = "Marsh";
static s8 s_terrain_3F60[12] = "Highlands";
static s8 s_terrain_3F6C[8] = "River";
static s8 s_terrain_3F74[16] = "Snowy Highway";
static s8 s_terrain_3F84[16] = "Snowy Bridge";
static s8 s_terrain_3F94[12] = "Snowy Plain";
static s8 s_terrain_3FA0[16] = "Snowy Barrens";
static s8 s_terrain_3FB0[16] = "Snowy Forest";
static s8 s_terrain_3FC0[16] = "Snowy Highlands";
static s8 s_terrain_3FD0[12] = "Stronghold";
static s8 s_terrain_3FDC[12] = "Castle Wall";
static s8 s_terrain_3FE8[12] = "Castle Gate";
static s8 s_terrain_3FF4[12] = "Castle Gate";
static s8 s_terrain_4000[8] = "Castle";
static s8 s_terrain_4008[20] = "Within Castle Wall";
static s8 s_terrain_401C[20] = "Within Castle Wall";
static s8 s_terrain_4030[20] = "Within Castle Wall";
static s8 s_terrain_4044[8] = "Bridge";
static s8 s_terrain_404C[16] = "Malefic Woods";
static s8 s_terrain_405C[12] = "Generator";
static s8 s_terrain_4068[12] = "Building";
static s8 s_terrain_4074[24] = "Before the Castle Gate";
static s8 s_terrain_408C[28] = "Before the Castle Gate(Air)";
static s8 s_prompt_40A8[40] = "No usable items are in the inventory.";
static s8 s_prompt_40D0[36] = "No enemy units with the character";
static s8 s_prompt_40F4[36] = "information ascertained were found.";
static s8 s_prompt_4118[44] = "You cannot enlist any more characters to";
static s8 s_prompt_4144[44] = "the battalion. Please remove a character";
static s8 s_prompt_4170[44] = "from the battalion in the Organize Screen.";
static s8 s_prompt_419C[32] = "This cannot be used on the unit";
static s8 s_prompt_41BC[28] = "which belongs to a legion.";
static s8 s_prompt_41D8[28] = "On hich character do you";
static s8 s_prompt_41F4[24] = "want to use the item?";
static s8 s_prompt_420C[28] = "You are about to use %s.";
static s8 s_prompt_4228[12] = "Proceed?";
static s8 s_prompt_4234[48] = "Relocation of Legion Leader is not permitted.";
static s8 s_prompt_4264[48] = "Relocation is not permitted because the link";
static s8 s_prompt_4294[44] = "to the Legion Core cannot be established.";
static s8 s_prompt_42C0[48] = "Relocation is not permitted because the link";
static s8 s_prompt_42F0[36] = "to the Legion Core will be cut off.";
static s8 s_prompt_4314[32] = "The group will start moving.";
static s8 s_prompt_4334[40] = "The group will stop at this location.";
static s8 s_prompt_435C[16] = "%s was found.";
static s8 s_prompt_436C[24] = "No items were located.";
static s8 s_prompt_4384[20] = "%s was persuaded";
static s8 s_prompt_4398[24] = "to join your battalion.";
static s8 s_prompt_43B0[44] = "The enemy was unstirred by your persuasion.";
static s8 s_prompt_43DC[32] = "Cannot be used in this mission.";
static s8 s_prompt_43FC[24] = " joined your battalion.";
static s8 s_prompt_4414[12] = " was found.";
static s8 s_prompt_4420[24] = " has been brought back";
static s8 s_prompt_4438[28] = "to life as an Angel Knight.";
static s8 s_prompt_4454[24] = "turned into a zombie.";
static s8 s_prompt_446C[32] = "You cannot add any more units";
static s8 s_prompt_448C[16] = "to this legion.";
static s8 s_prompt_449C[36] = "This character is not capable of";
static s8 s_prompt_44C0[32] = "becoming a leader of the unit.";
static s8 s_prompt_44E0[36] = "This character is not capable of";
static s8 s_prompt_4504[24] = "commanding the legion.";
static s8 s_prompt_451C[32] = "You have an insufficient fund.";
static s8 s_prompt_453C[44] = "You cannot purchase any more of this item.";
static s8 s_prompt_4568[36] = "The inventory of this unit is full.";
static s8 s_prompt_458C[36] = "The item will be sent to the depot.";
static s8 s_prompt_45B0[20] = "Will the unit of %s";
static s8 s_prompt_45C4[12] = "equip %s?";
static s8 s_prompt_45D0[36] = "Legion Leader cannot be replaced.";
static s8 s_prompt_45F4[48] = "Replacement is not permitted because the link";
static s8 s_prompt_4624[40] = "to the Legion Core is not established.";
static s8 s_prompt_464C[48] = "Replacement is not permitted because the link";
static s8 s_prompt_467C[36] = "to the Legion Core will be cut off.";
static s8 s_prompt_46A0[24] = "Which unit do you want";
static s8 s_prompt_46B8[24] = "to add to the legion?";
static s8 s_prompt_46D0[28] = "This unit will be removed";
static s8 s_prompt_46EC[20] = "from the legion.";
static s8 s_prompt_4700[36] = "You are about to purchase %s x%d.";
static s8 s_prompt_4724[12] = "Proceed?";
static s8 s_prompt_4730[48] = "The commander of battalion cannot be changed.";
static s8 s_prompt_4760[32] = "%s will be sent to the depot.";
static s8 s_prompt_4780[24] = "%s will be equipped.";
static s8 s_prompt_4798[28] = "Leader cannot be replaced.";
static s8 s_prompt_47B4[36] = "Dead character cannot be replaced.";
static s8 s_prompt_47D8[40] = "Petrified character cannot be replaced.";
static s8 s_prompt_4800[40] = "This soldier is required to maintain";
static s8 s_prompt_4828[48] = "the legion, and therefore cannot be replaced.";
static s8 s_prompt_4858[36] = "The maximum number of items that";
static s8 s_prompt_487C[32] = "the unit can carry will change.";
static s8 s_prompt_489C[44] = "A character needs to be assigned to a unit.";
static s8 s_prompt_48C8[28] = "Select the unit to exchange";
static s8 s_prompt_48E4[20] = "the character with.";
static s8 s_prompt_48F8[52] = "You cannot add any more characters to this unit.";
static s8 s_prompt_492C[32] = "There is not enough space for";
static s8 s_prompt_494C[32] = "L-sized character to be added.";
static s8 s_prompt_496C[32] = "You cannot place a character";
static s8 s_prompt_498C[40] = "right next to the L-sized character.";
static s8 s_prompt_49B4[24] = "Unit Leader cannot be";
static s8 s_prompt_49CC[24] = "removed from the unit.";
static s8 s_prompt_49E4[36] = "This character is already selected.";
static s8 s_prompt_4A08[44] = "If this soldier is removed, a unit within";
static s8 s_prompt_4A34[36] = "the legion will not be maintained.";
static s8 D_80214A58[4] = "Yes";
static s8 D_80214A5C[4] = "No";

/* Selection result, options and clash panel state. */
u8 D_80214A60 = 1;
u8 D_80214A61 = 0;
u8 D_80214A62 = 0;
u8 D_80214A63 = 0;
static u16 D_80214A64 = 0;
u8 D_80214A66 = 0;
u8 D_80214A67 = 0;
u8 D_80214A68 = 0;
static u8 D_80214A69 = 0;
static u16 D_80214A6A = 0;
u8 *D_80214A6C = 0;
s8 *D_80214A70[27] = {
    (s8 *)s_blankTerrain, s_terrain_3F30, s_terrain_3F38, s_terrain_3F40,
    s_terrain_3F48, s_terrain_3F50, s_terrain_3F58, s_terrain_3F60,
    s_terrain_3F6C, s_terrain_3F74, s_terrain_3F84, s_terrain_3F94,
    s_terrain_3FA0, s_terrain_3FB0, s_terrain_3FC0, s_terrain_3FD0,
    s_terrain_3FDC, s_terrain_3FE8, s_terrain_3FF4, s_terrain_4000,
    s_terrain_4008, s_terrain_401C, s_terrain_4030, s_terrain_4044,
    s_terrain_404C, s_terrain_405C, s_terrain_4068,
};
s8 *D_80214ADC = s_terrain_4074;
s8 *D_80214AE0 = s_terrain_408C;
static u32 D_80214AE4[3] = { 0 };
static u32 D_80214AF0[2] = { 0xDF000000, 0 };

/* The line count for each starting prompt is stored in D_80214C30. */
s8 *D_80214AF8[76] = {
    s_prompt_40A8, s_prompt_40D0, s_prompt_40F4, s_prompt_4118,
    s_prompt_4144, s_prompt_4170, s_prompt_419C, s_prompt_41BC,
    s_prompt_41D8, s_prompt_41F4, s_prompt_420C, s_prompt_4228,
    s_prompt_4234, s_prompt_4264, s_prompt_4294, s_prompt_42C0,
    s_prompt_42F0, s_prompt_4314, s_prompt_4334, s_prompt_435C,
    s_prompt_436C, s_prompt_4384, s_prompt_4398, s_prompt_43B0,
    s_prompt_43DC, s_prompt_43FC, s_prompt_4414, s_prompt_4420,
    s_prompt_4438, s_prompt_4454, s_prompt_446C, s_prompt_448C,
    s_prompt_449C, s_prompt_44C0, s_prompt_44E0, s_prompt_4504,
    s_prompt_451C, s_prompt_453C, s_prompt_4568, s_prompt_458C,
    s_prompt_45B0, s_prompt_45C4, s_prompt_45D0, s_prompt_45F4,
    s_prompt_4624, s_prompt_464C, s_prompt_467C, s_prompt_46A0,
    s_prompt_46B8, s_prompt_46D0, s_prompt_46EC, s_prompt_4700,
    s_prompt_4724, s_prompt_4730, s_prompt_4760, s_prompt_4780,
    s_prompt_4798, s_prompt_47B4, s_prompt_47D8, s_prompt_4800,
    s_prompt_4828, s_prompt_4858, s_prompt_487C, s_prompt_489C,
    s_prompt_48C8, s_prompt_48E4, s_prompt_48F8, s_prompt_492C,
    s_prompt_494C, s_prompt_496C, s_prompt_498C, s_prompt_49B4,
    s_prompt_49CC, s_prompt_49E4, s_prompt_4A08, s_prompt_4A34,
};
static u32 D_80214C28[2] = { 0xDF000000, 0 };
static u8 D_80214C30[76] = {
    1, 2, 2, 3, 3, 3, 2, 2, 0, 0, 0, 0, 1, 2, 2, 2,
    2, 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 2, 2,
    2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 1, 2, 2, 2, 2, 0,
    0, 0, 0, 0, 0, 1, 0, 0, 1, 1, 1, 2, 2, 2, 2, 1,
    2, 2, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2,
};
static u8 D_80214C7C = 0;
static u8 D_80214C7D = 0;
static u16 D_80214C7E = 0;
s8 D_80214C80[3] = { -1, -1, -1 };
static u8 D_80214C83 = 0;
u8 D_80214C84[3] = { 0 };
static u8 D_80214C87 = 1;
static u32 D_80214C88[2] = { 0 };

void func_0015DF10(u32 sound);
int __builtin_abs(int value);
s32 strlen(const s8 *);
void *resource_load_decompressed(u32 handle);
void *resource_free(void *ptr);

void stage_map_draw_message_header_style_1(s32 x, s32 y);
void stage_map_draw_message_header_style_2(s32 x, s32 y);

/* === Choices and messages === */
/*
 * Draw the two strings and move the pointer between y offsets 4 and 18 using the low
 * selection bit.
 */
void stage_map_draw_two_choice_panel(struct Panel *panel, s32 page) {
    if (PANEL_ALPHA(panel, page) != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        u8 selection = panel->field22;
        CombatDrawCommand *command = g_display_list_cursor;
        s32 dy;
        s32 offset;
        command->first = 0xE7000000;
        command->second = 0;
        g_display_list_cursor = command + 1;
        dy = (selection & 1) * 14 + 4;
        func_000523b4(PANEL_ALPHA(panel, page));
        func_0004ef34(D_80214A58, x + 0x15, y + 2);
        func_0004ef34(D_80214A5C, x + 0x15, y + 0xE);
        {
            s32 frame = D_80214F4C;
            /*
             * Frames 0 through 7 give x offsets of 0, 1, 2, 3, 3, 2, 1, 0 before subtracting
             * two.
             */
            if (frame < 4) {
                offset = frame;
            } else {
                offset = 7 - frame;
            }
        }
        panel_draw_selection_cursor(x + offset - 2, y + dy);
    }
}

/*
 * Draw consecutive lines at 16 pixel intervals, then draw the optional header above the
 * panel.
 */
void stage_map_draw_message_panel(struct Panel *panel, s32 page) {
    if (PANEL_ALPHA(panel, page) != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        CombatDrawCommand *command = g_display_list_cursor;
        s32 i;
        command->first = 0xE7000000;
        command->second = 0;
        g_display_list_cursor = command + 1;
        func_000523b4(PANEL_ALPHA(panel, page));
        /* The draw path sign extends the starting byte. The sizing path uses it unsigned. */
        for (i = 0; i < D_80214C30[(s8)panel->field22]; i++) {
            s32 dy = i * 16 + 5;
            func_0004ef34(D_80214AF8[(s8)panel->field22 + i], x + 4, y + dy);
        }
        if ((s8)panel->field23 != 0) {
            /* Extend the top clip by 12 pixels for the header at y minus 10. */
            stage_map_set_scissor(PANEL_RECT(panel, 0), PANEL_RECT(panel, 1) - 12, PANEL_RECT(panel, 2), PANEL_RECT(panel, 3));
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
            if ((s8)panel->field23 == 1) {
                stage_map_draw_message_header_style_1(x + 6, y - 10);
            } else if ((s8)panel->field23 == 2) {
                stage_map_draw_message_header_style_2(x + 6, y - 10);
            }
        }
    }
}

/* High resolution doubles screen coordinates and halves the texture step from 1024 to 512. */
#define SCALED_PIXEL(value) ((s32)((u32)(value) << shift))
#define CLAMP_PIXEL(value) OVL16_POSITIVE(SCALED_PIXEL(value))
#define RECT_STEP ((s16)(1 << step))
#define CLIP_PRODUCT(value) (((s16)SCALED_PIXEL(value) * RECT_STEP) >> 7)
#define CLIP_DELTA(value) (RECT_STEP < 0 ? (CLIP_PRODUCT(value) > 0 ? CLIP_PRODUCT(value) : 0) \
                                         : OVL16_MIN_ZERO(CLIP_PRODUCT(value)))

/* The horizontal clip tests a halfword, the vertical clip a full word. */
#define DRAW_SHEET_RECT(x, y, right, bottom) { \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(CLAMP_PIXEL(right), 12, 12) | \
                     COMBAT_DRAW_FIELD(CLAMP_PIXEL(bottom), 0, 12), \
                     XY_WORD(CLAMP_PIXEL(x), CLAMP_PIXEL(y))); \
    COMBAT_DRAW_PAIR(0xE1000000, \
        COMBAT_DRAW_FIELD((s16)SCALED_PIXEL(x) < 0 ? -CLIP_DELTA(x) : 0, 16, 16) | \
        COMBAT_DRAW_FIELD(SCALED_PIXEL(y) < 0 ? -CLIP_DELTA(y) : 0, 0, 16)); \
    COMBAT_DRAW_PAIR(0xF1000000, COMBAT_DRAW_FIELD(1 << step, 16, 16) | COMBAT_DRAW_FIELD(1 << step, 0, 16)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Draw the first header from image offset 0xF20 with palette offset 0x100. */
void stage_map_draw_message_header_style_1(s32 x, s32 y) {
    s32 step = 10;
    s32 shift = (g_high_res_mode ? 3 : 0) | 2;
    if (g_high_res_mode) {
        step = 9;
    }
    stage_map_load_palette_16((u32)(((PanelTextures *)g_panel_list)->palette + 0x100));
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(((PanelTextures *)g_panel_list)->image + 0xF20));
    COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x70FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC03C);
    DRAW_SHEET_RECT(x, y, x + 63, y + 16);
}

/* Draw the narrower second header from image offset 0x1120 with palette offset 0x120. */
void stage_map_draw_message_header_style_2(s32 x, s32 y) {
    s32 step = 10;
    s32 shift = (g_high_res_mode ? 3 : 0) | 2;
    if (g_high_res_mode) {
        step = 9;
    }
    stage_map_load_palette_16((u32)(((PanelTextures *)g_panel_list)->palette + 0x120));
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(((PanelTextures *)g_panel_list)->image + 0x1120));
    COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x70BF2AB);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400600, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0xBC03C);
    DRAW_SHEET_RECT(x, y, x + 47, y + 16);
}

/* === Shared scrolling rules === */
/*
 * Update the cursor in place using the first matching repeat mask. Halfwords at +0, +2, +4
 * and +6 hold selection, window origin, visible count and inclusive last index. Selection
 * stops at the ends. An empty list can have last index equal to negative one.
 */
void stage_map_update_list_cursor(ShopCategoryRow *row_arg) {
    ScenarioCursor *row = (ScenarioCursor *)row_arg;
    s16 selected = row->field00;
    s16 first = row->field02;
    u16 keys = *D_800C4C4C;

    /* Up and down move the window only at its edge. Sound 2 follows a change of selection. */
    if (keys & 0x800) {
        if (selected == first) {
            if (selected != 0) {
                row->field02 = first - 1;
            }
        }
        row->field00 = (row->field00 > 0) ? (row->field00 - 1) : 0;
        if (selected != row->field00) {
            func_0015DF10(2);
        }
    } else if (keys & 0x400) {
        if (selected == (row->field04 - 1) + first) {
            if (first < row->field06 - (row->field04 - 1)) {
                row->field02 = first + 1;
            }
        }
        /*
         * If the caller supplied a last index of negative one, down can copy it into the
         * selection.
         */
        row->field00 = (row->field00 < row->field06) ? (row->field00 + 1) : row->field06;
        if (selected != row->field00) {
            func_0015DF10(2);
        }
    } else if (keys & 0x2) {
        /* Page up by a full window. Beyond the first page, select the new bottom row. */
        row->field02 = (first - row->field04 >= 0) ? (first - row->field04) : 0;
        row->field00 = (row->field00 - (row->field04 - 1) > 0)
            ? ((row->field04 - 1) + row->field02)
            : row->field00;
        /* For page and scroll inputs, an origin change alone also triggers the sound. */
        if (selected != row->field00 || first != row->field02) {
            func_0015DF10(2);
        }
    } else if (keys & 0x1) {
        /*
         * The last full window begins at last minus visible count plus one, bounded below by
         * zero.
         */
        row->field02 = (first + row->field04 < row->field06 - (row->field04 - 1))
            ? (first + row->field04)
            : ((row->field06 - (row->field04 - 1) < 0) ? 0 : row->field06 - (row->field04 - 1));
        /*
         * Select the new first row only when more than a window remains from the old
         * selection.
         */
        row->field00 = (row->field00 + (row->field04 - 1) < row->field06)
            ? row->field02
            : row->field00;
        if (selected != row->field00 || first != row->field02) {
            func_0015DF10(2);
        }
    } else if (keys & 0x8) {
        /* Scroll up one row. Carry the selection only if it would fall below the window. */
        if (selected == (row->field04 - 1) + first) {
            if (row->field02 != 0) {
                row->field00 = selected - 1;
            }
        }
        row->field02 = (row->field02 > 0) ? (row->field02 - 1) : 0;
        if (selected != row->field00 || first != row->field02) {
            func_0015DF10(2);
        }
    } else if (keys & 0x4) {
        /* Scroll down one row. Carry the selection only if it would fall above the window. */
        if (selected == first) {
            if (selected < row->field06 - (row->field04 - 1)) {
                row->field00 = selected + 1;
            }
        }
        row->field02 = (row->field02 < row->field06 - (row->field04 - 1))
            ? (row->field02 + 1)
            : ((row->field06 - (row->field04 - 1) < 0) ? 0 : row->field06 - (row->field04 - 1));
        if (selected != row->field00 || first != row->field02) {
            func_0015DF10(2);
        }
    }
}

/* === Numbers and message layout === */
/*
 * Draw the absolute signed value from right to left. Width zero selects up to three places,
 * positive widths pad with zeros and negative widths suppress leading zeros.
 */
void stage_map_draw_magnitude_digits(s32 x, s32 y, u32 value, s32 digits)
{
    s32 skipLeading = 0;
    s32 magnitude;
    s32 number = (s32)value;
    s32 digitX;
    s32 column;
    magnitude = __builtin_abs(number);
    if (digits == 0) {
        if (magnitude < 10) {
            digits = 1;
        } else {
            digits = magnitude < 100 ? 2 : 3;
        }
    } else if (digits < 0) {
        digits = -digits;
        skipLeading = 1;
    }
    number = magnitude;
    digitX = x + (digits - 1) * 7;
    /*
     * The loop keeps the ones digit even for zero and drops digits beyond the requested
     * width.
     */
    for (column = 0; column < digits; number /= 10, digitX -= 7, column++) {
        s32 digit = number % 10;
        if (((skipLeading != 0) & (number == 0)) && column != 0) {
            continue;
        }
        OVL16_GFX(0xE7000000, 0);
        OVL16_RECT(digitX, y, digitX + 7, y + 9, digit * 7 * 32, 0, 1024, 1024);
        OVL16_GFX(0xE7000000, 0);
    }
    OVL16_GFX(0xE7000000, 0);
}

/*
 * Open the message starting at first with the requested top and style. Size the panel for the
 * longest line and store both lookup bytes for the drawing callback.
 */
void stage_map_open_message_panel(s32 top, u8 first, u8 style)
{
    s32 i = 0;
    s32 count = D_80214C30[(u8)first];
    s32 max_width = 0;
    s32 center, left, width, bytes;
    s32 anchor;
    Panel *panel;
    for (; i < count; i++) {
        bytes = strlen(D_80214AF8[(u8)first + i]);
        /* Round the byte length up to pairs. Each pair reserves 11 pixels. */
        bytes = bytes / 2 + (bytes & 1);
        if (max_width < bytes) max_width = bytes;
    }
    bytes = max_width;
    anchor = top + 4;
    center = anchor + count * 8;
    width = bytes * 11;
    /*
     * The extra nine pixels bring the horizontal centering span to 320. Height adds eight
     * pixels.
     */
    left = (311 - width) / 2;
    panel = func_00051eb0(0x100, 0, stage_map_draw_message_panel, 156, center - 4, 164, center + 4,
                         left, top, left + width + 9, top + count * 16 + 8);
    panel->field22 = first;
    panel->field23 = style;
}

/* === Map indicators and route state === */
/* Move icon 0x3F through an eight frame cycle, six pixels higher below the view threshold. */
void stage_map_draw_bobbing_marker(s32 x, s32 y) {
    u8 frame;
    s32 offset;
    f32 view_value = *((f32 *)D_8018F58C);
    D_80214C7C = (D_80214C7C + 1) & 7;
    if (view_value < D_80214E48[0]) {
        y -= 6;
    }
    frame = D_80214C7C;
    if (frame < 4) {
        offset = frame;
    } else {
        offset = 7 - frame;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, -1);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    stage_map_load_icon_texture((void *)D_80212518, (void *)D_80212410, 16, 32, 2);
    stage_map_draw_icon(x, y + offset + 8, 0x3F);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Update the three bytes at buffer when the chooser changes state. Return true when cell zero
 * is occupied, the panel byte differs from negative one or the map state is 0x2A.
 */
s32 stage_map_update_route_panel_markers(void *buffer)
{
    u8 *markers = buffer;
    s32 i;
    s32 result;
    if ((D_801F0DE0[0] == 1) | (D_801F0DE0[0] == 8)) {
        u8 state = D_80213780;
        /*
         * Cache both edges. Only a transition to ready with a result other than 0xFF adds a
         * marker.
         */
        if (state != D_80214C87) {
            D_80214C87 = state;
            if (state && D_80213781 != 255) {
                /*
                 * Mark just the first empty cell. State 1 writes 1 and state 8 writes 2.
                 * Cells stay unchanged.
                 */
                for (i = 0; i < 3; i++) {
                    if (D_801F36C4[i] == -1) {
                        if (D_801F0DE0[0] == 1) {
                        markers[i] = 1;
                    } else {
                        markers[i] = 2;
                    }
                        break;
                    }
                }
            }
        }
    }
    /*
     * Substate 2 clears only the initial run of empty slots, even after a marker was just
     * set.
     */
    for (i = 0; i < 3; i++) {
        if (D_801F36C4[i] != -1) break;
        if (D_801F0DE8[0] == 2) markers[i] = 0;
    }
    result = 1;
    if (D_801F36C4[0] == -1 && D_80214C80[0] == -1)
        result = D_801F0DE0[0] == 42;
    return result;
}

/*
 * Fill the rectangle with 0x1236FF90. Arguments pair the x bounds first, then the y bounds.
 */
void stage_map_draw_selection_highlight(s32 x0, s32 x1, s32 y0, s32 y1, u32 unused) {
    COMBAT_DRAW_PAIR(0xE2001E01, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFA000000, 0x1236FF90);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | (((x1 << 2) & 0xFFF) << 12) | ((y1 << 2) & 0xFFF), (((x0 << 2) & 0xFFF) << 12) | ((y0 << 2) & 0xFFF));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE200001C, 0xF0A4000);
    COMBAT_DRAW_PAIR(0xE2001E01, 1);
}

/* === Shared resources === */
/* Load the shared sprite image and palette into separate globals. */
void stage_map_load_shared_sprite_textures(void) {
    D_80214A6C = resource_load_decompressed(0x1DE9BC0);
    D_80214EAC = resource_load_decompressed(0x1DE9FA4);
}

/* Release both handles. Only the image pointer is cleared. */
void stage_map_free_shared_sprite_textures(void) {
    resource_free(D_80214A6C);
    resource_free(D_80214EAC);
    D_80214A6C = 0;
}

/* Remove both clash panels, release their four resources and clear D_80214A68. */
void stage_map_release_clash_panels(void) {
    panel_destroy(D_80214EA4);
    panel_destroy(D_80214EA8);
    resource_free(D_80214F54);
    resource_free(D_80214E88);
    resource_free(D_80214F58);
    resource_free(D_80214E8C);
    D_80214A68 = 0;
}
