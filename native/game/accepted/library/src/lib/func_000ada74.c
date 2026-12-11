#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/army_org_class_panel_draw.h"
#include "game/army_org_draw_calls.h"
#include "game/combat_draw.h"
#include "game/scenario_panel_rect.h"

typedef struct {
    u8 pad00[6];
    s16 marker;
    u8 icon;
    u8 pad09;
} MenuItem;

typedef struct {
    MenuItem items[8];
    s32 selected;
    s32 count;
    s32 field_58;
} MenuItems;

#define MENU_FIELD(menu, type, offset) (*(type *)((menu) + (offset)))
#define IMAGE(menu, offset) MENU_FIELD(menu, u8 *, offset)

extern u8 D_800E9C0E;
extern u8 D_06006420[], D_06005B38[], D_06005B78[], D_801EE868[];
extern CombatDrawVertex D_801EF118[];

#define PAGE_COMMAND(base, index, opcode, argument) \
    { \
        g_display_list_cursor = (base) + (index) + 1; \
        (base)[index].first = (opcode); \
        (base)[index].second = (argument); \
    }

static inline void draw_page_row(MenuItem *item, s32 x, s32 y, s32 active)
{
    if (active) {
        COMBAT_DRAW_PAIR(0xFA000000, -1);
    } else {
        COMBAT_DRAW_PAIR(0xFA000000, 0x606060FF);
    }
    func_00087200(x, y, 0x59);
    if (item->marker >= 0) {
        func_00087200(x, y - 2, 0x7A);
    }
}

typedef struct {
    ArmyOrgPanelAssets atlas;
    u8 reserved[0x60 - 0xC];
    u8 *backdrop;
} PageImages;

static inline void place_page_vertices(CombatDrawVertex *quad, s32 delta)
{
    quad[0].x = delta + 23;
    quad[1].x = delta + 23;
    quad[0].y = 0;
    quad[1].y = -32;
    quad[2].x = delta - 41;
    quad[2].y = -32;
    quad[3].x = delta - 41;
    quad[3].y = 0;
}

void func_000ada74(u8 *vertex_buffer, u16 mode)
{
    u8 *menu;
    u8 *initial_menu;
    MenuItems *list;
    s32 y = 120, selected_x, start_x;
    s32 row, x;
    MenuItem *item;

    initial_menu = g_army_org_workspace;
    list = (MenuItems *)(initial_menu +
                         (MENU_FIELD(initial_menu, s32, 0x1BD0) * (s32)sizeof(MenuItems) + 0x1AB8));
    if (mode == 1) {
        s32 delta;
        CombatDrawVertex *quad;
        u8 *vertices;

        quad = D_801EF118;
        vertices = vertex_buffer + 0x480;
        start_x = 160 - list->count * 9;
        {
            s32 top = 120;
            y = (s16)(top - D_800E9C0E * 16);
        }
        delta = 160 - start_x - list->selected * 18;
        COMBAT_DRAW_PAIR(0xE7000000, 0);

        place_page_vertices(quad, delta);
        memcpy(quad, vertices, 4 * sizeof(CombatDrawVertex));
        {
            CombatDrawCommand *base = g_display_list_cursor;
            u8 *text_menu = g_army_org_workspace;
            base[0].first = 0xDE000000;
            base[0].second = (u32)D_06006420;
            g_display_list_cursor = base + 1;
            base[1].first = 0xFD180000;
            g_display_list_cursor = base + 2;
            base[1].second = (u32)((PageImages *)text_menu)->backdrop;
            COMBAT_DRAW_PAIR(0xF5180000, 0x07054150);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5181000, 0x54150);
            COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
            COMBAT_DRAW_PAIR(0x01004008, (u32)vertices);
            COMBAT_DRAW_PAIR(0x06000204, 0x406);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    } else {
        start_x = 100 - list->count * 9;
    }
    selected_x = start_x + list->selected * 18;
    {
        CombatDrawCommand *cursor = g_display_list_cursor;
        ArmyOrgPanelAssets *atlas = ARMY_ORG_PANEL_ASSETS;
        PAGE_COMMAND(cursor, 0, 0xDE000000, (u32)D_06005B38);
        PAGE_COMMAND(cursor, 1, 0xFD100000, (u32)(atlas->palette + 0x500));
        PAGE_COMMAND(cursor, 2, 0xE8000000, 0);
        PAGE_COMMAND(cursor, 3, 0xF5000100, 0x07000000);
        PAGE_COMMAND(cursor, 4, 0xE6000000, 0);
        PAGE_COMMAND(cursor, 5, 0xF0000000, 0x0703C000);
        PAGE_COMMAND(cursor, 6, 0xE7000000, 0);
        PAGE_COMMAND(cursor, 7, 0xFD500000, (u32)(atlas->image + 0x3CC8));
        PAGE_COMMAND(cursor, 8, 0xF5500000, 0x07000000);
        PAGE_COMMAND(cursor, 9, 0xE6000000, 0);
        PAGE_COMMAND(cursor, 10, 0xF3000000, 0x070AF400);
        PAGE_COMMAND(cursor, 11, 0xE7000000, 0);
        PAGE_COMMAND(cursor, 12, 0xF5400400, 0);
        PAGE_COMMAND(cursor, 13, 0xF2000000, 0x7C054);
        PAGE_COMMAND(cursor, 14, 0xE3000C00, 0);
    }
    for (row = 0; row < list->count; ++row) {
        x = start_x + row * 18;
        item = &list->items[row];
        draw_page_row(item, x, y, row == list->selected);
    }

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE868);
    menu = g_army_org_workspace;
    func_00087dec(IMAGE(menu, 0x30), IMAGE(menu + menu[0x1BD8] * 4, 0x34), 16, 128);
    for (row = 0; row < list->count; row++) {
        s32 icon = list->items[row].icon;
        s32 digit_x = start_x + row * 18 + 1;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        if (list->selected == row) {
            COMBAT_DRAW_PAIR(0xFA000000, -1);
        } else {
            COMBAT_DRAW_PAIR(0xFA000000, 0x606060FF);
        }
        PANEL_RECT(digit_x, y + 2, digit_x + 16, y + 18, 0, icon * 16);
    }

    if (D_800E9C0E) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06005B78);
        menu = g_army_org_workspace;
        func_00087b30(IMAGE(menu, 0x3C),
                      IMAGE(menu + menu[0x1BD8] * 4, 0x40) + list->items[list->selected].icon * 0x1A0, 64, 13,
                      2);
        func_00087200(selected_x - 24, y + 24, 0x58);
    }
}
