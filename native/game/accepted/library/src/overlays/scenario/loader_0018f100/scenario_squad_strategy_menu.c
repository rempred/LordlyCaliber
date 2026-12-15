/*
 * Stage map strategy editor for the squad indexed by D_801F3658. D_80197207 is the strategy
 * byte at offset 0x17 of each 25 byte SquadRecord. D_8021B2C0 mirrors the saved choice and
 * D_8021B2C4 tracks the highlight.
 *
 * To change the four choices, keep the input bounds, help keys and D_80186FC4 labels together.
 * The stored row is zero based. Opening the menu copies it directly into both indices without
 * a range check.
 */
#include "common/bcopy.h"
#include "game/combat_draw_commands.h"
#include "game/dialogue_text.h"
#include "game/map_unit.h"
#include "game/panel_constructor.h"
#include "game/panel_rect_call.h"
#include "game/scenario_18f100_panels.h"
#include "game/scenario_loader_draw.h"

/* This member view preserves the order of the cursor update and left edge load. */
typedef struct {
    u8 pad_00[0x7C];
    s32 left;
} ClipBounds;

extern s32 D_801F3658;
extern Panel *D_8021B1E0;

static s32 D_8021B2C0;
static s32 D_8021B2C4;

extern u8 D_80197207[][25];
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern u16 *D_801F0CA0;
extern const u8 *const D_80186FC4[];
extern u8 D_8021B200[];
extern u8 D_8021B208[];
extern u8 D_8021B1E4;
extern void *D_801F3654;
extern s32 D_801F0DE0;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;

void func_00052284(Panel *);
void func_0015DF10(u32 value);
void stage_map_set_draw_alpha(s32 fade);
void panel_draw_selection_cursor(s32 x, s32 y);
void stage_map_draw_icon_24(int x, int y);
s32 map_unit_get_command_menu_mode(void *unit_slot);

/* === Strategy selection === */
/*
 * Open the panel or process one update. Return 1 while open and 0 when cancel closes it.
 * Confirm writes the highlighted row immediately and keeps the menu open, so a later cancel
 * preserves that choice.
 */
s32 scenario_update_squad_strategy_menu(void)
{
    s32 active = 1;
    if (D_8021B1E0 == 0) {
        D_8021B2C0 = D_8021B2C4 = D_80197207[D_801F3658][0];
        D_8021B1E0 = func_00051eb0(0x400, 0, scenario_draw_squad_strategy_menu, 0x9C, 0x58, 0xA4, 0x5C, 0x71, 0x58, 0xD7, 0x9E);
    } else if (D_8021B1E0->field26 == 0) {
        /*
         * Only process input with field26 clear. Panel 0x300 blocks changes while help is
         * open.
         */
        if ((*D_800C4BDC & D_801F0CA0[3]) && func_0005526c(0x300) == 0) {
            /* Rows 0 through 3 use consecutive help keys 0x3200F through 0x32012. */
            func_00054e24((D_8021B2C4 + 0xF) | 0x32000, 0x200, 0x98, 0x20, 0xA8, 0x30, 0x18, 0x14, 0x128, 0x3C);
            func_0015DF10(0x10);
            return 1;
        }
        if (func_0005526c(0x300) == 0) {
            /* Either direction takes priority over the buttons, even at a list boundary. */
            if (*D_800C4C4C & 0x800) {
                if (D_8021B2C4 != 0) {
                    D_8021B2C4--;
                    func_0015DF10(2);
                }
            } else if (*D_800C4C4C & 0x400) {
                if (D_8021B2C4 < 3) {
                    D_8021B2C4++;
                    func_0015DF10(2);
                }
            } else if (*D_800C4BDC & D_801F0CA0[0]) {
                /* Move the saved marker and commit to the squad in the same update. */
                D_8021B2C0 = D_8021B2C4;
                D_80197207[D_801F3658][0] = D_8021B2C4;
                func_0015DF10(0);
            } else if (*D_800C4BDC & D_801F0CA0[1]) {
                func_00052284(D_8021B1E0);
                active = 0;
                D_8021B1E0 = 0;
                func_0015DF10(1);
            }
        }
    }
    return active;
}

/* === Labels and selection markers === */
/*
 * bcopy takes its source first. Copy 20 bytes and bracket only the highlighted
 * label with the text style calls.
 */
#define DRAW_LABEL(index, offset) { \
    label_y = y + offset; \
    bzero(text, sizeof(text)); \
    bcopy(D_80186FC4[index], text, 20); \
    if (D_8021B2C4 == index) func_0004fe04(D_8021B200); \
    func_0004ef34(text, label_x, label_y); \
    if (D_8021B2C4 == index) func_0004fe04(D_8021B208); \
}
#define RECT_COORD(v) ((u32)(s32)((float)(v) * 4.0f) & 0xFFF)

/* Convert a row to its vertical offset using the same pitch as the four labels. */
static inline s32 row_offset(s32 row, s32 inset)
{
    return row * 15 + inset;
}

/*
 * Draw one page of the strategy panel. The bar and moving cursor follow the highlight. A
 * separate marker stays at the confirmed row until the next write.
 */
void scenario_draw_squad_strategy_menu(Panel *panel, s32 page)
{
    u8 text[256];
    s32 left_edge, x, y, selected_y, label_x, label_y;
    CombatDrawCommand *scissor;
    if (!PANEL_ALPHA(panel, page)) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    label_x = x + 32;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    selected_y = y + row_offset(D_8021B2C4, 6);
    stage_map_draw_selection_highlight(x, x + 110, selected_y, selected_y + 14, 0);
    stage_map_set_draw_alpha(PANEL_ALPHA(panel, page));
    DRAW_LABEL(0, 6);
    DRAW_LABEL(1, 21);
    DRAW_LABEL(2, 36);
    DRAW_LABEL(3, 51);
    {
        CombatDrawCommand *sync = g_display_list_cursor;
        label_y = y + 6;
        sync->first = 0xE7000000;
        sync->second = 0;
        g_display_list_cursor = sync + 1;
        /* Extend the clip region left and above the panel for the cursor and header. */
        left_edge = ((ClipBounds *)panel)->left;
        scissor = g_display_list_cursor++;
        left_edge -= 10;
    }
    scissor->first = 0xED000000 | ((left_edge >= 0 ? RECT_COORD(left_edge) : 0) << 12)
                    | (PANEL_RECT(panel, 1) - 8 >= 0 ? RECT_COORD(PANEL_RECT(panel, 1) - 8) : 0);
    scissor->second = ((PANEL_RECT(panel, 2) == 320 ? 319 * 4 : RECT_COORD(PANEL_RECT(panel, 2))) << 12)
                    | (PANEL_RECT(panel, 3) == 240 ? 239 * 4 : RECT_COORD(PANEL_RECT(panel, 3)));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    /*
     * The low nibble offsets the cursor horizontally. A set high nibble advances it toward 5,
     * then it recedes toward zero.
     */
    panel_draw_selection_cursor(x + (D_8021B1E4 & 15) - 9, label_y + D_8021B2C4 * 15 + 2);
    if (D_8021B1E4 & 0xF0) {
        ++D_8021B1E4;
        if ((D_8021B1E4 & 15) >= 5) D_8021B1E4 &= 15;
    } else {
        --D_8021B1E4;
        if (!(D_8021B1E4 & 15)) D_8021B1E4 |= 0xF0;
    }
    scenario_strategy_draw_header_strip(x + 4, y - 4, panel);
    scenario_strategy_draw_current_row_marker(x + 14, y + row_offset(D_8021B2C0, 5));
}

#undef DRAW_LABEL
#undef RECT_COORD

/* Draw the 80 by 8 header strip at the supplied screen origin. */
void scenario_strategy_draw_header_strip(s32 x, s32 y, Panel *panel)
{
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F3654);
    COMBAT_DRAW_PAIR(0xF5100000, 0x7080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x753F062);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5102A00, 0x80200);
    COMBAT_DRAW_PAIR(0xF2000000, 0x14C03C);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | ((((x + 80) << 2) & 0xFFF) << 12) | (((y + 8) << 2) & 0xFFF),
                     (((x << 2) & 0xFFF) << 12) | ((y << 2) & 0xFFF));
    COMBAT_DRAW_PAIR(0xE1000000, 0x100);
    COMBAT_DRAW_PAIR(0xF1000000, 0x4000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
}

/* Place the saved row marker and synchronize the display list. */
void scenario_strategy_draw_current_row_marker(int x, int y)
{
    stage_map_draw_icon_24(x, y);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* === Return to the command menu === */
/* On close, restore state 4 at group 2, row 0 and refresh the mode from the current unit. */
void func_00191DE8(void)
{
    MapUnit **unit_slot;
    if (scenario_update_squad_strategy_menu() == 0) {
        D_801F0DE0 = 4;
        unit_slot = &g_map_unit_ptrs[D_801F3658];
        D_801F0FE1 = map_unit_get_command_menu_mode(*unit_slot);
        D_801F0FDF = 2;
        D_801F0FE0 = 0;
    }
}
