/*
 * Edit the selected unit's route and idle orders in the stage menu.
 * Draw the option rows and confirmation prompts and return the
 * two choices through D_80214A62 and D_80214A63.
 */
#include "common/types.h"
#include "game/cold_boot_loader_panels.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/dialogue_text.h"
#include "game/loader_2447a0_texture.h"
#include "game/ovl14_slot_callbacks.h"
#include "game/ovl16_list.h"
#include "game/panel_constructor.h"
#include "game/panel_rect_call.h"
#include "game/rect_0015f964.h"
#include "game/scenario_loader_165fc0.h"
#include "game/scenario_loader_draw.h"
#include "game/stage_map_order_labels.h"
#include "game/stage_map_request.h"
#include "game/texture_load_calls.h"

typedef struct {
    s16 v[8];
} Rect167;

typedef struct {
    Rect167 r[4];
} Rects167;

typedef struct {
    Rect167 r[3];
} Rects167b;

typedef struct {
    void *words[4];
} Lookup4;

typedef struct {
    void *words[9];
} Lookup9;

typedef struct {
    Lookup4 labels;
    Lookup4 options;
    Lookup9 descriptions;
    u32 pad44;
    u8 *buffers[2];
} LookupSet;

extern u8 D_80214A60;
extern u8 D_8021EEF8;
extern u8 D_8021EEF9;
extern u8 D_8021EEFA;
extern u8 D_8021EEFB;
static u8 D_80220F00;
static u8 D_80220F01;
static u8 D_80220F02;
typedef struct {
    u8 pad00[0x5C];
    u8 field5C, flags, selection, cursor;
    u8 item, row, columns[2];
    Panel *panels[4];
    u8 mode, field75, field76, panel_index, pulse, highlight_alpha;
} SelectionState;

extern u8 *D_8021EEF4;
#define SELECTION_STATE ((SelectionState *)D_8021EEF4)
extern s32 D_80214F4C;
extern u8 D_800E7A32[];
extern u8 D_800E7A33;
extern s32 D_800E7A54;
extern s16 D_800E91D0;
static const Rects167 D_80220CF0 = {{
    {{84, 120, 92, 128, 84, 120, 236, 144}},
    {{228, 136, 236, 144, 178, 144, 236, 176}},
    {{68, 34, 76, 42, 68, 34, 134, 106}},
    {{156, 44, 164, 52, 110, 44, 210, 101}}
}};
extern u8 D_800E9C0A[];
static const Rects167b D_80220D30 = {{
    {{84, 118, 92, 126, 84, 118, 236, 142}},
    {{228, 134, 236, 142, 178, 142, 236, 174}},
    {{156, 74, 164, 82, 106, 74, 214, 101}}
}};
extern u8 D_80214A61;
extern u8 D_80214A62;
extern u8 D_80214A63;
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern u8 D_80220F20;
extern u8 D_80213648[];
extern u8 D_8021EEB8[];
extern u8 D_8021EED8[];

Lookup4 g_order_prompts = {{
    g_order_confirm_prompt, g_order_cancel_action, g_order_proceed_prompt, 0
}};
Lookup4 g_order_options = {{
    g_order_option_label_0, g_order_option_label_1, g_order_option_label_2, g_order_option_label_3
}};
Lookup9 g_order_stats = {{
    g_order_stat_labels[0], g_order_stat_labels[1], g_order_stat_labels[2],
    g_order_stat_labels[3], g_order_stat_labels[4], g_order_stat_labels[5],
    g_order_stat_labels[6], g_order_stat_labels[7], g_order_stat_labels[8]
}};

static u8 sTextColor6[8] = "{C6}";
static u8 sTextColor0[8] = "{C0}";
static u8 sTextColor8[8] = "{C8}";

int func_0000735C(unsigned short flags, void *callback, short x, short y, short x2, short y2, unsigned short z);
void func_0015DF10(u32 value);
s32 stage_map_update_message_dialog(s32 id, void *a, void *b, void *c, s32 d, s32 x2);
void func_0004ef18(void);
void func_0004cb6c(s32, s32, s32, s32, s32, s32, s32);
void func_00052284(struct Panel *);

static void func_0016C838(void);
static void func_0016C8DC(void);
static void func_0016D5A0(s32 n, u8 k);

void func_0016B2B0(Arg167 settings) {
    D_80214A60 = 0;
    D_8021EEF8 = settings.b[1];
    D_8021EEF9 = settings.b[2];
    D_8021EEFA = settings.b[3];
    D_8021EEFB = settings.b[4];
    D_80220F00 = D_8021EEF9;
    D_80220F01 = D_8021EEFA;
    D_80220F02 = settings.b[5];
    func_0000735C(0xC000, func_0016B430, 10, 10, 20, 20, 200);
}

void func_0016B344(Arg167 settings) {
    D_80214A60 = 0;
    D_8021EEF8 = settings.b[1];
    D_8021EEF9 = settings.b[2];
    D_8021EEFA = settings.b[3];
    D_8021EEFB = settings.b[4];
    func_0000735C(0xC000, func_0016B720, 10, 10, 20, 20, 200);
}

void func_0016B3BC(Arg167 settings, s32 row) {
    D_80214A60 = 0;
    D_8021EEF8 = row;
    D_8021EEF9 = settings.b[2];
    D_8021EEFA = settings.b[3];
    D_8021EEFB = settings.b[4];
    func_0000735C(0xC000, func_0016BA08, 10, 10, 20, 20, 200);
}

void func_0016B430(int slot) {
    Rects167 rectangles = D_80220CF0;
    u8 *flags = D_800E7A32;
    Panel *panel;
    u8 *initial_column;
    D_800E7A44.update = func_0016BB6C;
    D_800E7A44.draw = func_0016C8B8;
    D_800E7A44.size = 0x7C;
    D_800E7A54 = 0;
    D_800E91D0 = slot;
    *flags |= 8;
    D_800E7A33 |= 1;
    *flags |= 9;
    SELECTION_STATE->field5C = 0;
    SELECTION_STATE->flags = 0;
    SELECTION_STATE->selection = 0;
    initial_column = &D_8021EEF9;
    SELECTION_STATE->cursor = 0;
    SELECTION_STATE->item = *initial_column;
    SELECTION_STATE->row = D_8021EEF8;
    SELECTION_STATE->columns[0] = *initial_column;
    SELECTION_STATE->columns[1] = D_8021EEFA;
    SELECTION_STATE->field76 = D_8021EEFB;
    SELECTION_STATE->panel_index = 2;
    SELECTION_STATE->mode = 2;
    SELECTION_STATE->field75 = 0;
    D_80214F4C = 0;
    SELECTION_STATE->pulse = 0;
    SELECTION_STATE->highlight_alpha = 0x90;
    panel = func_00051eb0(0x400, 0, func_0016C98C, rectangles.r[3].v[0], rectangles.r[3].v[1], rectangles.r[3].v[2], rectangles.r[3].v[3],
                      rectangles.r[3].v[4], rectangles.r[3].v[5], rectangles.r[3].v[6], rectangles.r[3].v[7]);
    SELECTION_STATE->panels[2] = panel;
    panel->flags |= 8;
    SELECTION_STATE->panels[2]->field23 = 2;
    if (D_800E9C0A[6] != 0) {
        func_00054e24(0x17081, 0x1100, 0x98, 0xAC, 0xA8, 0xBC, 0x18, 0xA0, 0x128, 0xC8);
        (*(u8 * *)((u8 *)(func_0005526c(0x1100)) + (0xD0)))[0x5F4] = 2;
        func_0015DF10(0x10);
    }
}

void func_0016B720(int slot) {
    Rects167b rectangles = D_80220D30;
    u8 *flags = D_800E7A32;
    Panel *panel;
    u8 *initial_column;
    D_800E7A44.update = func_0016BB6C;
    D_800E7A44.draw = func_0016C8B8;
    D_800E7A44.size = 0x7C;
    D_800E7A54 = 0;
    D_800E91D0 = slot;
    *flags |= 8;
    D_800E7A33 |= 1;
    *flags |= 9;
    SELECTION_STATE->field5C = 1;
    SELECTION_STATE->flags = 0;
    SELECTION_STATE->selection = 0;
    initial_column = &D_8021EEFA;
    SELECTION_STATE->cursor = 0;
    SELECTION_STATE->item = *initial_column;
    SELECTION_STATE->row = D_8021EEF8;
    SELECTION_STATE->columns[0] = D_8021EEF9;
    SELECTION_STATE->columns[1] = *initial_column;
    SELECTION_STATE->field76 = D_8021EEFB;
    SELECTION_STATE->panel_index = 2;
    SELECTION_STATE->mode = 3;
    SELECTION_STATE->field75 = 0;
    D_80214F4C = 0;
    SELECTION_STATE->pulse = 0;
    SELECTION_STATE->highlight_alpha = 0x90;
    panel = func_00051eb0(0x400, 0, func_0016C98C, rectangles.r[2].v[0], rectangles.r[2].v[1], rectangles.r[2].v[2], rectangles.r[2].v[3],
                      rectangles.r[2].v[4], rectangles.r[2].v[5], rectangles.r[2].v[6], rectangles.r[2].v[7]);
    SELECTION_STATE->panels[2] = panel;
    panel->field23 = 3;
    if (D_800E9C0A[6] != 0) {
        func_00054e24(0x17082, 0x1100, 0x98, 0xAC, 0xA8, 0xBC, 0x18, 0xA0, 0x128, 0xC8);
        (*(u8 * *)((u8 *)(func_0005526c(0x1100)) + (0xD0)))[0x5F4] = 2;
        func_0015DF10(0x10);
    }
}

void func_0016BA08(s32 slot)
{
    u8 *flags = D_800E7A32;
    D_800E7A44.update = func_0016BB6C;
    D_800E7A44.draw = func_0016C8B8;
    D_800E7A44.size = 0x7C;
    D_800E7A54 = 0;
    D_800E91D0 = slot;
    *flags |= 8;
    D_800E7A33 |= 1;
    *flags |= 9;
    SELECTION_STATE->field5C = 2;
    SELECTION_STATE->flags = 0;
    SELECTION_STATE->selection = 0;
    SELECTION_STATE->cursor = 0;
    SELECTION_STATE->item = 0;
    SELECTION_STATE->row = D_8021EEF8;
    SELECTION_STATE->columns[0] = D_8021EEF9;
    SELECTION_STATE->columns[1] = D_8021EEFA;
    SELECTION_STATE->field76 = D_8021EEFB;
    SELECTION_STATE->panel_index = 0;
    SELECTION_STATE->mode = 0;
    SELECTION_STATE->field75 = 0;
    D_80214F4C = 0;
    SELECTION_STATE->pulse = 0;
    SELECTION_STATE->highlight_alpha = 0x90;
    if (SELECTION_STATE->row == 0)
        SELECTION_STATE->field75 = 0x4C;
    else
        SELECTION_STATE->field75 = 0x4B;
}

void func_0016BB6C(s32 slot)
{
    Panel *selected = SELECTION_STATE->panels[SELECTION_STATE->panel_index];
    if ((SELECTION_STATE->flags & 3) &&
        selected->field18 == 0) {
        D_8021EEF8 = SELECTION_STATE->row;
        D_8021EEF9 = SELECTION_STATE->columns[0];
        D_8021EEFA = SELECTION_STATE->columns[1];
        D_80214A61 = D_8021EEF8;
        D_80214A62 = D_8021EEF9;
        D_80214A63 = D_8021EEFA;
        D_80214A60 = SELECTION_STATE->flags & 0x7F;
        D_800E7A32[0] |= 2;
        return;
    }
    switch (SELECTION_STATE->field5C) {
    case 0: func_0016BC80(); break;
    case 1: func_0016C3F0(); break;
    case 2: func_0016C838(); break;
    }
}

void func_0016BC80(void) {
    u8 previous_selection, current_selection;
    u16 buttons;
    u16 directions;
    u16 menu_buttons;
    u8 previous_item;
    u8 mode;
    Panel *list_panel, *list_panel_second;
    Panel *choice_panel, *choice_panel_second;

    mode = SELECTION_STATE->mode;
    switch (mode) {
    case 4:
        break;
    case 0:
        buttons = *D_800C4BDC;
        if (buttons & 0x8000) {
            if ((s8)SELECTION_STATE->panels[1]->field22 != 0) {
                func_0016D5A0(2, 0);
                SELECTION_STATE->mode = 2;
                func_0015DF10(1);
            } else {
                func_0016D5A0(3, 0);
                SELECTION_STATE->mode = 4;
                SELECTION_STATE->flags = 0x81;
                func_0015DF10(6);
            }
            return;
        }
        if (buttons & 0x4000) {
            func_0016D5A0(2, 0);
            SELECTION_STATE->mode = 2;
            func_0015DF10(1);
            return;
        }
        previous_selection = SELECTION_STATE->selection;
        directions = *D_800C4C4C;
        if (directions & 0x800) {
            SELECTION_STATE->selection = 0;
            SELECTION_STATE->panels[1]->field22 = 0;
        } else if (directions & 0x400) {
            SELECTION_STATE->selection = 1;
            SELECTION_STATE->panels[1]->field22 = 1;
        }
        current_selection = SELECTION_STATE->selection;
        goto selection_changed;
    case 1:
        if ((*D_800C4BDC & 0x1000) && !func_0005526c(0x300) && !func_0005526c(0x1100)) {
            func_00054e24((SELECTION_STATE->cursor + 0x2E) | 0x34000, 0x200, 0x98, 0xAC, 0xA8, 0xBC, 0x18, 0xA0, 0x128, 0xC8);
            func_0005526c(0x300)->content->field5F4 = 2;
            func_0015DF10(16);
            return;
        }
        if (!func_0005526c(0x300) && !func_0005526c(0x1100)) {
            menu_buttons = *D_800C4BDC;
            if (menu_buttons & 0x8000) {
                SELECTION_STATE->row = SELECTION_STATE->cursor;
                if (SELECTION_STATE->cursor < 3) {
                    SELECTION_STATE->columns[0] = SELECTION_STATE->cursor;
                    SELECTION_STATE->columns[1] = SELECTION_STATE->cursor;
                } else {
                    SELECTION_STATE->mode++;
                }
                SELECTION_STATE->item = SELECTION_STATE->columns[0];
                func_0015DF10(6);
            } else if (menu_buttons & 0x4000) {
                list_panel = func_00051eb0(4, 0, func_0016C98C, 0x54, 0x78, 0x5C, 0x80, 0x54, 0x78, 0xEC, 0x90);
                SELECTION_STATE->panels[0] = list_panel;
                list_panel->field23 = 0;
                choice_panel = func_00051eb0(4, 0, stage_map_draw_two_choice_panel, 0xE4, 0x88, 0xEC, 0x90, 0xB2, 0x90, 0xEC, 0xB0);
                SELECTION_STATE->panels[1] = choice_panel;
                choice_panel->field22 = 0;
                SELECTION_STATE->selection = 0;
                SELECTION_STATE->mode--;
                func_0015DF10(1);
            } else {
                u8 *cursor = &SELECTION_STATE->cursor;
                previous_selection = SELECTION_STATE->cursor;
                if (*D_800C4C4C & 0x800) {
                    SELECTION_STATE->cursor = (*cursor == 0 ? 0 : *cursor - 1);
                } else if (*D_800C4C4C & 0x400) {
                    SELECTION_STATE->cursor = (*cursor >= 3 ? 3 : *cursor + 1);
                }
                current_selection = SELECTION_STATE->cursor;
selection_changed:
                if (current_selection != previous_selection)
                    func_0015DF10(2);
            }
        }
        break;
    case 2:
    case 3:
        if ((*D_800C4BDC & 0x1000) && !func_0005526c(0x300) && !func_0005526c(0x1100)) {
            func_00054e24((SELECTION_STATE->item + 0x32) | 0x34000, 0x200, 0x98, 0xAC, 0xA8, 0xBC, 0x18, 0xA0, 0x128, 0xC8);
            func_0005526c(0x300)->content->field5F4 = 2;
            func_0015DF10(16);
            return;
        }
        if (!func_0005526c(0x300) && !func_0005526c(0x1100)) {
            menu_buttons = *D_800C4BDC;
            if (menu_buttons & 0x8000) {
                if (D_80220F00 != SELECTION_STATE->columns[0] || D_80220F01 != SELECTION_STATE->columns[1]) {
                    list_panel_second = func_00051eb0(4, 0, func_0016C98C,
                        0x54 - D_80220F02 * 8, 0x78, 0x5C, 0x80,
                        0x54 - D_80220F02 * 8, 0x78, 0xEC + D_80220F02 * 12, 0x90 + D_80220F02 * 14);
                    SELECTION_STATE->panels[0] = list_panel_second;
                    list_panel_second->field23 = 0;
                    choice_panel_second = func_00051eb0(4, 0, stage_map_draw_two_choice_panel,
                        0xE4 + D_80220F02 * 12, 0x88 + D_80220F02 * 14, 0xEC + D_80220F02 * 12, 0x90 + D_80220F02 * 14,
                        0xB2 + D_80220F02 * 12, 0x90 + D_80220F02 * 14, 0xEC + D_80220F02 * 12, 0xB0 + D_80220F02 * 14);
                    SELECTION_STATE->panels[1] = choice_panel_second;
                    choice_panel_second->field22 = 0;
                    SELECTION_STATE->selection = 0;
                    SELECTION_STATE->mode = 0;
                    func_0015DF10(6);
                } else {
                    func_0016D5A0(1, 2);
                    SELECTION_STATE->mode = 4;
                    SELECTION_STATE->flags = 0x82;
                    func_0015DF10(1);
                }
            } else if (menu_buttons & 0x4000) {
                func_0016D5A0(1, 2);
                SELECTION_STATE->mode = 4;
                SELECTION_STATE->flags = 0x82;
                func_0015DF10(1);
            } else {
                previous_item = SELECTION_STATE->item;
                if (*D_800C4C4C & 0x800) {
                    if (SELECTION_STATE->item >= 3)
                        SELECTION_STATE->item = SELECTION_STATE->columns[0];
                } else if (*D_800C4C4C & 0x400) {
                    if (SELECTION_STATE->item < 3)
                        SELECTION_STATE->item = SELECTION_STATE->columns[1] + 3;
                } else if (*D_800C4C4C & 0x100) {
                    if (SELECTION_STATE->item != 2 && SELECTION_STATE->item != 5) {
                        SELECTION_STATE->item++;
                        SELECTION_STATE->columns[(u8)(SELECTION_STATE->item / 3)] = SELECTION_STATE->item % 3;
                    }
                } else if (*D_800C4C4C & 0x200) {
                    if (SELECTION_STATE->item != 0 && SELECTION_STATE->item != 3) {
                        SELECTION_STATE->item--;
                        SELECTION_STATE->columns[(u8)(SELECTION_STATE->item / 3)] = SELECTION_STATE->item % 3;
                    }
                }
                if (SELECTION_STATE->item != previous_item)
                    func_0015DF10(2);
                D_80220F20 = SELECTION_STATE->item + 1;
            }
        }
        break;
    }
}

void func_0016C3F0(void) {
    u8 previous_selection;
    u16 buttons;
    u16 directions;
    u16 menu_buttons;
    u8 previous_item;
    u8 mode;
    Panel *list_panel;
    Panel *choice_panel;

    mode = SELECTION_STATE->mode;
    switch (mode) {
    case 4:
        break;
    case 0:
        buttons = *D_800C4BDC;
        if (buttons & 0x8000) {
            if ((s8)SELECTION_STATE->panels[1]->field22 != 0) {
                func_0016D5A0(2, 0);
                SELECTION_STATE->mode = 3;
            } else {
                func_0016D5A0(3, 0);
                SELECTION_STATE->mode = 4;
                SELECTION_STATE->flags = 0x81;
            }
            func_0015DF10(6);
            return;
        }
        if (buttons & 0x4000) {
            func_0016D5A0(2, 0);
            SELECTION_STATE->mode = 3;
            func_0015DF10(1);
            return;
        }
        previous_selection = SELECTION_STATE->selection;
        directions = *D_800C4C4C;
        if (directions & 0x800) {
            SELECTION_STATE->selection = 0;
            SELECTION_STATE->panels[1]->field22 = 0;
        } else if (directions & 0x400) {
            SELECTION_STATE->selection = 1;
            SELECTION_STATE->panels[1]->field22 = 1;
        }
        if (SELECTION_STATE->selection != previous_selection) {
            func_0015DF10(2);
            return;
        }
        return;
    case 3:
        if ((*D_800C4BDC & 0x1000) && (func_0005526c(0x300) == 0) && (func_0005526c(0x1100) == 0)) {
            func_00054e24((SELECTION_STATE->item + 0x35) | 0x34000, 0x200, 0x98, 0xAC, 0xA8, 0xBC, 0x18, 0xA0, 0x128, 0xC8);
            func_0005526c(0x300)->content->field5F4 = 2;
            func_0015DF10(0x10);
            return;
        }
        if ((func_0005526c(0x300) == 0) && (func_0005526c(0x1100) == 0)) {
            menu_buttons = *D_800C4BDC;
            if (menu_buttons & 0x8000) {
                list_panel = func_00051eb0(4, 0, func_0016C98C, 0x54, 0x76, 0x5C, 0x7E, 0x54, 0x76, 0xEC, 0x8E);
                SELECTION_STATE->panels[0] = list_panel;
                list_panel->field23 = 0;
                choice_panel = func_00051eb0(4, 0, stage_map_draw_two_choice_panel, 0xE4, 0x86, 0xEC, 0x8E, 0xB2, 0x8E, 0xEC, 0xAE);
                SELECTION_STATE->panels[1] = choice_panel;
                choice_panel->field22 = 0;
                SELECTION_STATE->selection = 0;
                SELECTION_STATE->mode = 0;
                func_0015DF10(6);
                return;
            }
            if (menu_buttons & 0x4000) {
                func_0016D5A0(1, 2);
                SELECTION_STATE->mode = 4;
                SELECTION_STATE->flags = 0x82;
                func_0015DF10(1);
                return;
            }
            previous_item = SELECTION_STATE->item;
            if (*D_800C4C4C & 0x100) {
                if ((SELECTION_STATE->item != 2) && (SELECTION_STATE->item != 5)) {
                    SELECTION_STATE->item++;
                    SELECTION_STATE->columns[1] = SELECTION_STATE->item % 3;
                }
            } else if (*D_800C4C4C & 0x200) {
                if ((SELECTION_STATE->item != 0) && (SELECTION_STATE->item != 3)) {
                    SELECTION_STATE->item--;
                    SELECTION_STATE->columns[1] = SELECTION_STATE->item % 3;
                }
            }
            if (SELECTION_STATE->item != previous_item) {
                func_0015DF10(2);
            }
            D_80220F20 = SELECTION_STATE->item + 1;
        }
        break;
    }
}

static void func_0016C838(void) {
    u8 r = stage_map_update_message_dialog(SELECTION_STATE->field75, 0, 0, 0, 2, 0x78);
    if (r == 1) {
        SELECTION_STATE->flags = 0x81;
        func_0015DF10(6);
    } else if (r == 3) {
        SELECTION_STATE->flags = 0x82;
        func_0015DF10(1);
    }
}

void func_0016C8B8(int slot) {
    func_0004ef18();
    func_0016C8DC();
}

static void func_0016C8DC(void) {
    D_80214F4C++;
    D_80214F4C %= 8;
    if ((s8)(SELECTION_STATE->pulse & 0x7F) >= 0x1F) {
        SELECTION_STATE->pulse &= 0x80;
        SELECTION_STATE->pulse ^= 0x80;
    }
    SELECTION_STATE->pulse++;
    if (SELECTION_STATE->pulse & 0x80) {
        SELECTION_STATE->highlight_alpha++;
    } else {
        SELECTION_STATE->highlight_alpha--;
    }
}

void func_0016C98C(Panel *panel, s32 slot) {
    u8 *context;
    s32 texture_s;
    u32 right_bits, bottom_bits;
    CombatDrawCommand *command;
    PanelList *list;
    void *image, *palette;
    LookupSet tables;
    void *buffer_text;
    s32 right_edge;
    s32 texture_left;
    s32 buffer_y;
    s32 bottom_edge;
    s32 texture_top;
    s32 left;
    s32 category_offset;
    s32 texture_right;
    s32 texture_bottom;
    s32 highlight_left;
    void *first_group_text;
    void *group_text;
    s32 column_base;
    s32 second_base;
    s32 column_right;
    s32 highlight_right;
    s32 highlight_top;
    s32 highlight_bottom;
    s32 entry;
    u16 tick;
    s32 cursor_phase;
    s32 option_y;
    s32 category_x;
    s32 first_group_x;
    s32 group_x;
    s32 buffer_offset;
    s32 top;
    s32 cursor_x;
    s32 cursor_y;
    s8 layout;
    s8 text_layout;
    u8 group_column;
    u8 second_column;
    s32 highlight_alpha;
    s32 row_y;

    tables.labels = g_order_prompts;
    tables.options = g_order_options;
    tables.descriptions = g_order_stats;
    tables.buffers[0] = D_8021EEB8;
    tables.buffers[1] = D_8021EED8;
    if (PANEL_ALPHA(panel, slot) != 0) {
        top = panel->field30;
        left = panel->field2C;
        context = D_8021EEF4;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        cursor_x = 0;
        if (context[0x74] == (s8)panel->field23) {
            s32 phase = D_80214F4C;
            cursor_x = phase < 4 ? phase : 7 - phase;
        }
        layout = (s8)panel->field23;
        cursor_y = 0;
        switch (layout) {
        case 0:
            break;
        case 1:
            cursor_x -= 16;
            cursor_y = SELECTION_STATE->cursor * 16 + 6;
            row_y = SELECTION_STATE->row * 16;
            row_y += 3;
            stage_map_draw_selection_highlight(left, left + 66, top + row_y, (top + row_y) + 16, SELECTION_STATE->highlight_alpha);
            break;
        case 2:
            top += 3;
            category_offset = SELECTION_STATE->columns[0] * 0x21;
            cursor_x = (cursor_x + (((SELECTION_STATE->item % 3) & 0xFF) * 0x21)) - 0x10;
            cursor_y = (((SELECTION_STATE->item / 3) & 0xFF) * 0x1E) + 6;
            column_right = (s16)(category_offset + 30);
            highlight_left = left + category_offset;
            stage_map_draw_selection_highlight(highlight_left, left + column_right, top + 3, top + 19, SELECTION_STATE->highlight_alpha);
            second_column = SELECTION_STATE->columns[1];
            second_base = second_column << 5;
            category_offset = second_base + second_column;
            if (second_column == 2) {
                column_right = category_offset + 40;
            } else {
                column_right = category_offset + 0x1E;
            }
            top += 0x1E;
            goto draw_bounds;
        case 3:
            group_column = SELECTION_STATE->columns[1];
            column_base = group_column << 5;
            category_offset = column_base + group_column;
            cursor_x = (cursor_x + (((SELECTION_STATE->item % 3) & 0xFF) * 0x21)) - 0x10;
            if (group_column == 2) {
                column_right = category_offset + 40;
            } else {
                column_right = category_offset + 0x1E;
            }
            top += 3;
            cursor_y = 6;
draw_bounds:
            highlight_left = left + category_offset;
            highlight_right = left + column_right;
            highlight_alpha = SELECTION_STATE->highlight_alpha;
            highlight_top = top + 3;
            highlight_bottom = top + 0x13;
            stage_map_draw_selection_highlight(highlight_left, highlight_right, highlight_top, highlight_bottom, (s32) highlight_alpha);
            break;
        }
        func_000523b4(PANEL_ALPHA(panel, slot));
        text_layout = (s8)panel->field23;
        switch (text_layout) {
        case 0:
            if (D_80220F02 == 0) {
                func_0004ef34(tables.labels.words[0], left + 4, top + 5);
                return;
            }
            func_0004ef34(tables.labels.words[1], left + 4, top + 5);
            func_0004ef34(tables.labels.words[2], left + 4, top + 0x13);
            return;
        case 1:
            entry = 0;
            option_y = 5;
            do {
                if (entry == SELECTION_STATE->row) {
                    func_0004fe04(sTextColor6);
                }
                func_0004ef34(tables.options.words[entry], left + 0xA, top + option_y);
                option_y += 0x10;
                if (entry == SELECTION_STATE->row) {
                    func_0004fe04(sTextColor0);
                }
                entry += 1;
            } while (entry < 4);
            goto draw_cursor;
        case 2:
            entry = 0;
            category_x = 4;
            top = panel->field30 + 3;
            do {
                if (entry == SELECTION_STATE->columns[0]) {
                    func_0004fe04(sTextColor6);
                } else if (entry == D_80220F00) {
                    func_0004fe04(sTextColor8);
                }
                func_0004ef34(tables.descriptions.words[entry], left + category_x, top + 4);
                if (entry == SELECTION_STATE->columns[0] || entry == D_80220F00) {
                    func_0004fe04(sTextColor0);
                }
                category_x += 0x21;
                entry += 1;
            } while (entry < 3);
            entry = 0;
            first_group_x = 4;
            do {
                if (entry == SELECTION_STATE->columns[1]) {
                    func_0004fe04(sTextColor6);
                } else if (entry == D_80220F01) {
                    func_0004fe04(sTextColor8);
                }
                if (SELECTION_STATE->field76 != 0) {
                    first_group_text = (&tables.descriptions.words[6])[entry];
                } else {
                    first_group_text = (&tables.descriptions.words[3])[entry];
                }
                func_0004ef34(first_group_text, left + first_group_x, top + 0x22);
                if (entry == SELECTION_STATE->columns[1] || entry == D_80220F01) {
                    func_0004fe04(sTextColor0);
                }
                first_group_x += 0x21;
                entry += 1;
            } while (entry < 3);
            goto draw_cursor;
        case 3:
            entry = 0;
            group_x = 4;
            do {
                if (entry == SELECTION_STATE->columns[1]) {
                    func_0004fe04(sTextColor6);
                }
                if (SELECTION_STATE->field76 != 0) {
                    group_text = (&tables.descriptions.words[6])[entry];
                } else {
                    group_text = (&tables.descriptions.words[3])[entry];
                }
                func_0004ef34(group_text, left + group_x, top + 4);
                group_x += 0x21;
                if (entry == SELECTION_STATE->columns[1]) {
                    func_0004fe04(sTextColor0);
                }
                entry += 1;
            } while (entry < 3);
            goto draw_cursor;
        case 4:
            entry = 0;
            buffer_offset = 5;
            do {
                buffer_text = tables.buffers[entry];
                buffer_y = top + buffer_offset;
                func_0004ef34(buffer_text, left + 6, buffer_y);
                buffer_offset += 16;
                entry += 1;
            } while (entry < 2);
            list = g_panel_list;
            tick = list->fieldD0;
            command = g_display_list_cursor;
            command->first = 0xDE000000;
            command->second = (u32)D_80213648;
            palette = *(u8 **)((u8 *)g_panel_list + 0xCC);
            image = *(u8 **)((u8 *)g_panel_list + 0xC8);
            command++;
            g_display_list_cursor = command;
            cursor_phase = (tick >> 2) & 3;
            stage_map_load_icon_texture((u8 *)palette + 0xA0, (u8 *)image + 0xB20, 64, 16, 2);
            texture_s = cursor_phase;
            texture_s = texture_s << 9;
            right_edge = left + (panel->field34 - panel->field2C);
            bottom_edge = top + (panel->field38 - panel->field30);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            texture_left = right_edge - 20;
            texture_top = bottom_edge - 20;
            texture_right = right_edge - 5;
            right_bits = QUARTER_COORD(texture_right * 4) << 12;
            texture_bottom = bottom_edge - 5;
            bottom_bits = QUARTER_COORD(texture_bottom * 4);
            bottom_bits = (u16)bottom_bits | 0xE4000000;
            COMBAT_DRAW_PAIR(right_bits | bottom_bits,
                (QUARTER_COORD(texture_left * 4) << 12) | QUARTER_COORD(texture_top * 4));
            {
                CombatDrawCommand *origin = g_display_list_cursor++;
                origin->first = 0xE1000000;
                texture_s = (u32)(texture_s - ((s16)(texture_left * 4) < 0 ? NONPOS((s16)(texture_left * 4) * 8) : 0)) << 16;
                origin->second = texture_s;
                if (texture_top * 4 < 0) {
                    origin->second = texture_s | (u16)(-NONPOS((s16)(texture_top * 4) * 8));
                }
            }
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            goto draw_cursor;
        default:
            break;
        }
draw_cursor:
        func_0016D22C(panel, (u8) (s8)panel->field23);
        if (SELECTION_STATE->field5C != 2 &&
            SELECTION_STATE->mode == (s8)panel->field23 &&
            func_0005526c(0x1100U) == 0) {
            stage_map_set_scissor(0, PANEL_RECT(panel, 1), 0x140, PANEL_RECT(panel, 3));
            panel_draw_selection_cursor(left + cursor_x, top + cursor_y);
        }
    }
}

void func_0016D22C(Panel *panel, u8 mode)
{
    s32 x = panel->field2C;
    s32 y = panel->field30;
    s32 label_x;
    s32 left, top;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    stage_map_set_scissor(panel->field2C - 3, 0, panel->field34 + 3, 240);
    label_x = x + 6;
    switch (mode) {
    case 1:
        func_000E4C54(0x02093576, 3, 1);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        stage_map_draw_icon(label_x + 6, y - 5, 0x53);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        break;
    case 2:
        y -= 5;
        func_000E4C54(0x02093576, 3, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400200, 0x01014200);
        COMBAT_DRAW_PAIR(0xF2000000, 0x0101C01C);
        left = panel->field2C;
        top = panel->field30;
        func_0004cb6c(left - 4, top + 25, left + 103, top + 30, 0, 0, 1);
        func_0004cb6c(left + 104, top + 25, left + 111, top + 30, 8, 0, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000E4C54(0x02093576, 3, 1);
        COMBAT_DRAW_PAIR(0xF2000060, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        stage_map_draw_icon(label_x, y + 1, 0x54);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000E4C54(0x02093576, 3, 1);
        COMBAT_DRAW_PAIR(0xF2000040, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        stage_map_draw_icon(label_x, y + 30, 0x55);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        break;
    case 3:
        func_000E4C54(0x02093576, 3, 1);
        COMBAT_DRAW_PAIR(0xF2000040, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        stage_map_draw_icon(label_x, y - 5, 0x55);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        break;
    }
}

static void func_0016D5A0(s32 n, u8 k) {
    s32 i;
    for (i = k; i < n + k; i++) {
        func_00052284(SELECTION_STATE->panels[i]);
    }
}
