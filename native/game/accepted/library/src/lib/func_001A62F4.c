#include "game/ovl09_draw.h"
#include "game/scenario_loader_1a4c10.h"
#include "game/scenario_loader_draw.h"
extern Panel *D_80219678[2];
extern s32 D_80219644, D_80219660, D_8021964C, D_80219664;
extern u8 D_8021965D, D_80219670[5];
extern u8 D_80193BC0_copy[][56];
extern CombatDrawCommand D_801EB1D0[];
void *D_8016B070(u8 strategy);

void func_001A62F4(Panel *panel, s32 page)
{
    s32 x, y, squad, slot;
    u8 slots[5];
    s32 pos, col, row;
    if (PANEL_ALPHA(panel, page) == 0)
        return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    squad = panel == D_80219678[0] ? D_80219644 : D_80219660;
    func_0015394C();
    if (squad != 0xFF) {
        func_00151F40(x + 4, y + 4, 4);
        func_00151F40(x + 23, y + 4, 0);
        func_00151318(x + 40, y + 4, g_squad_records[squad].number, 2);
        func_001518FC(g_legion_records[D_8021964C].move_type - 1, x + 88, y + 4);
        func_00151BA8(x + 6, y + 32);
        if (g_legion_records[D_8021964C].squads[0] == squad) {
            D_8018F480 = 1;
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F0BCC);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070D7156);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100C00, 0x80200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x5C020);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD((x + 19) * 4, 12, 12)) |
                                 COMBAT_DRAW_FIELD((y + 28) * 4, 0, 12),
                             XY_WORD((x + 9) * 4, (y + 19) * 4));
            COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            D_8018F480 = 2;
        }
        func_001520E0(D_801F36C0 + 0x360, D_801F0B90 + ((g_legion_records[D_8021964C].formation << 7) + 0x11C8), 16, 16,
                      2);
        func_00151F40(x + 68, y + 2, 0x21);
        func_001520E0(D_801F36C0 + 0x1A0, D_801F0B90 + 0x1648, 16, 4, 2);
        func_0012AE10(slots, (u8 *)&g_legion_records[D_8021964C], g_legion_records[D_8021964C].formation);
        for (slot = 0; slot < 5; slot++)
            if (slots[slot] == squad)
                break;
        pos = D_80210217[g_legion_records[D_8021964C].formation][slot];
        col = (pos >> 4) * 3 + 68;
        row = (pos & 15) + 2;
        func_00151F40(x + col, y + row, 0x36);
        func_0004ef34(D_8016B070(g_squad_records[squad].field_17), x + 28, y + 32);
        func_0004ef34(D_80193BC0_copy[g_squad_records[squad].members[0]], x + 28, y + 16);
    } else {
        DRAW_EMPTY_PANEL(panel, page, x, y);
    }
    g_display_list_cursor->first = 0xDE000000;
    g_display_list_cursor->second = (u32)D_801EB1D0;
    g_display_list_cursor++;
    if (panel == D_80219678[1] && D_80219664 != -1 && D_8021965D != 0) {
        if (D_80219670[D_8021965D] != 0xFF) {
            if (D_80219644 != 0xFF) {
                if (D_80219644 != D_80219670[D_8021965D]) {
                    func_001524F4(PANEL_RECT(panel, 0) - 32, PANEL_RECT(panel, 1), PANEL_RECT(panel, 2),
                                  PANEL_RECT(panel, 3));
                    func_00151F40(x - 21, y + 25, 0x24);
                    func_00151F40(x - 21, y + 7, 0x25);
                }
            } else {
                if (D_80219664 % 2 != D_8021965D % 2 &&
                    (D_8021965D >= 3 || D_80219670[D_8021965D + 2] == 0xFF)) {
                    func_001524F4(PANEL_RECT(panel, 0) - 32, PANEL_RECT(panel, 1), PANEL_RECT(panel, 2),
                                  PANEL_RECT(panel, 3));
                    func_00151F40(x - 21, y + 16, 0x24);
                }
            }
        } else if (D_80219644 != 0xFF && D_80219664 % 2 != D_8021965D % 2 &&
                   (D_8021965D < 3 || D_80219670[D_8021965D - 2] != 0xFF) &&
                   (D_80219664 >= 3 || D_80219670[D_80219664 + 2] == 0xFF)) {
            func_001524F4(PANEL_RECT(panel, 0) - 32, PANEL_RECT(panel, 1), PANEL_RECT(panel, 2),
                          PANEL_RECT(panel, 3));
            func_00151F40(x - 21, y + 16, 0x25);
        }
    }
}
