#include "game/army_org.h"
#include "game/army_org_draw_calls.h"
#include "game/combat_draw_commands.h"

extern CombatDrawCommand D_06005CD8[];
u8 *func_000b8e70(s32 id);
u8 func_000c1578(u16 squad, u16 slot);

#define MENU_HALF(offset) (*(u16 *)(g_army_org_workspace + (offset)))
#define MENU_BYTE(offset) (g_army_org_workspace[(offset)])

#define SHOW_SINGLE() { draw_x[0] = 155; draw_y[0] = 36; }
#define SHOW_BOTH() { draw_x[0] = 155; draw_y[0] = 26; draw_x[1] = 155; draw_y[1] = 45; }

void func_000ab330(void)
{
    s32 draw_x[2], draw_y[2];
    u8 *window;
    CombatDrawCommand *command;
    u16 page, flags;

    draw_x[0] = draw_x[1] = -1;
    window = func_000b8e70(2);
    if (!window || *(u16 *)(window + 0xEA) || MENU_BYTE(0xA2)) {
        return;
    }
    command = g_display_list_cursor;
    command->first = 0xDE000000;
    command->second = (u32)D_06005CD8;
    page = MENU_HALF(0x134);
    flags = MENU_HALF(0xA4);
    g_display_list_cursor = command + 1;
    if (flags & 0x200) {
        page = 0;
    }
    if (flags & 0x1000) {
        page = 1;
    }
    switch (page) {
    case 1:
        if (MENU_BYTE(0x9A) && (MENU_HALF(0x10C6) != 1 || !MENU_BYTE(0x10B8))) {
            if (func_000c1578(MENU_HALF(0x18C), MENU_HALF(0x19A)) == ARMY_ORG_EMPTY_SLOT) {
                SHOW_SINGLE();
            } else {
                SHOW_BOTH();
            }
        }
        break;
    case 0:
        if (MENU_HALF(0x10C6) != 1 || !MENU_BYTE(0x10B8)) {
            SHOW_SINGLE();
        }
        break;
    case 2:
        if (MENU_HALF(0x10C6) != 1 || !MENU_BYTE(0x10B8)) {
            SHOW_SINGLE();
            if (MENU_HALF(0x19A) < ARMY_ORG_SQUAD_FORMATION_SLOTS &&
                ARMY_ORG_WORKSPACE->squads[MENU_HALF(0x18C)].members[MENU_HALF(0x19A)] != ARMY_ORG_EMPTY_SLOT) {
                draw_y[0] = 26;
                draw_x[1] = 155;
                draw_y[1] = 45;
            }
        }
        break;
    case 3:
        draw_x[0] = draw_x[1] = 155;
        draw_y[0] = 26;
        draw_y[1] = 45;
        break;
    case 4:
        if (*(s32 *)(g_army_org_workspace + 0x1BD4) == 18) {
            if (MENU_BYTE(0x9A) == 1 && MENU_HALF(0x19E) != MENU_HALF(0x198)) {
                if (ARMY_ORG_WORKSPACE->legions[MENU_HALF(0x18E)].squads[MENU_HALF(0x198)] == ARMY_ORG_EMPTY_SLOT) {
                    SHOW_SINGLE();
                } else {
                    SHOW_BOTH();
                }
            }
        } else if (ARMY_ORG_WORKSPACE->legions[MENU_HALF(0x18E)].squads[MENU_HALF(0x198)] == ARMY_ORG_EMPTY_SLOT) {
            SHOW_SINGLE();
        } else {
            SHOW_BOTH();
        }
        break;
    }
    if (draw_x[0] >= 0) {
        func_00087200(draw_x[0], draw_y[0], 0x26);
    }
    if (draw_x[1] >= 0) {
        func_00087200(draw_x[1], draw_y[1], 0x25);
    }
}
