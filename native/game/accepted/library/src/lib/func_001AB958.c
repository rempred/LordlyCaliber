#include "game/ovl09_draw.h"
#include "game/scenario_1a9290.h"
#include "game/scenario_loader_draw.h"
#include "game/scenario_item_views.h"
#include "game/indexed_record_lookup.h"
#include "game/rect_0015f964.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

extern s16 D_8021E3A6;
extern u32 D_8021E194;
extern s32 D_80214F4C;
extern u8 D_8021E3BC, D_8021E3BD, D_8021E3C3, D_8018F481;
extern u8 D_8021E3C0[], D_801969BA[][11];
extern u8 D_80213648[], D_80210AA8[], D_80210A20[], D_80210258[], D_80211530[];
extern u8 D_80211558[], D_80211578[], D_802115A0[], D_80211BC8[], D_80212318[], D_80211DD0[];
extern u8 *D_8021E3CC, *D_8021E3D0;
extern void func_001551C0(s32), func_00050604(void), func_00050614(void);
extern void func_0015239C(u32), func_001ADB8C(void *, s32, s32), func_000577a0(s32, s32);
extern s32 inventory_find_item_index(s32);
#define PAIR COMBAT_DRAW_PAIR
#define STAGE_PAIR(id, a, b) ((((id) & 255) == (a)) | (((id) & 255) == (b)))
#define SYNC() PAIR(0xE7000000, 0)
#define PANEL_LIST() PAIR(0xDE000000, (u32)D_80213648)
#define PIXEL(v) (((u32)(v) * 4) & (u32)(~(s32)(s16)((u32)(v) * 4) >> 31) & 0xFFC)

void func_001AB958(Panel *panel, s32 page)
{
    u8 visible;
    s32 y, x;
    s32 i;
    s32 arrow_y;
    s32 row;
    s32 pulse;
    PanelContent *content;
    u32 sync_opcode;
    s32 negative_origin_y;
    s32 row_height;
    if (!PANEL_ALPHA(panel, page)) return;
    if (D_8021E194 & 0x2109) {
        D_80214F4C++;
        D_80214F4C %= 8;
        pulse = D_8021E3BC;
        if ((pulse & 0x7F) >= 31) D_8021E3BC = (D_8021E3BC & 0x80) ^ 0x80;
        D_8021E3BC++;
        if (D_8021E3BC & 0x80) D_8021E3BD += 2;
        else D_8021E3BD -= 2;
    } else D_80214F4C = 0;
    y = panel->field30;
    content = panel->content;
    SYNC();
    if ((u16)panel->field28 != 3) func_000523b4(PANEL_ALPHA(panel, page));
    else func_001524F4(PANEL_RECT(panel, 0), PANEL_RECT(panel, 1), PANEL_RECT(panel, 2), PANEL_RECT(panel, 3));
    {
        s16 limit = D_8021E3A6;
        if (limit + 1 >= 9) visible = 8;
        else visible = limit + 1;
    }

    {
        Panel *alpha_panel;
        row_height = 16;
        i = 0;
        if (i < visible) {
            sync_opcode = 0xE7000000;
            for (; i < visible; i++) {
                s32 row_y = y + i * 16;
                arrow_y = i * row_height;
                alpha_panel = (Panel *)((u32)(page * 2) + (u32)panel);
                row = i + D_8021E3A0.field02;

                x = panel->field2C;
                if ((s16)D_8021E3A0.field08 == row) x += 4;
                if (row <= D_8021E3A0.field06) {
                    MapUnit *unit;
                    s32 record;
                    u16 item;
                    u8 entry;
                    u8 stage;
                    s32 stage_id;
                    PANEL_LIST();
                    func_001520E0(D_80210AA8, D_80210A20, 16, 16, 2);
                    func_00151F40(x + 4, row_y + 21, 19);
                    PAIR(sync_opcode, 0);
                    unit = g_map_unit_ptrs[content->key];
                    record = func_0012E968(unit);
                    if (!D_8021E3C3) entry = D_801971F2[content->key].items[row];
                    else entry = D_8021E3C0[row];
                    if (((u8)entry == 8 && (!content->key || ((unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) && !D_801969BA[record][0]))) ||
                        (u8)entry >= 24 ||
                        ((u8)entry == 22 && ((stage = D_8018F481, stage_id = (u8)stage),
                            (STAGE_PAIR(stage_id, 39, 47) || STAGE_PAIR(stage_id, 48, 51) ||
                             (u32)(stage - 60) < 2U)))) {
                        s32 alpha;
                        u32 shade;
                        CombatDrawCommand *color;
                        PAIR(sync_opcode, 0);
                        PAIR(0xE200001C, 0x00504240);
                        PAIR(0xE3001001, 0x8000);
                        color = g_display_list_cursor++;
                        color->first = 0xFA000000;
                        alpha = alpha_panel->field18;
                        if (alpha <= 128) shade = alpha | ~255; else shade = -128;
                        color->second = shade;
                        PAIR(0xFD500000, (u32)(D_801F0B90 + 0x5B48));
                        PAIR(0xF5500000, 0x07000240);
                        PAIR(0xE6000000, 0);
                        PAIR(0xF3000000, 0x0703F800);
                        PAIR(sync_opcode, 0);
                        PAIR(0xF5400200, 0x240);
                        PAIR(0xF2000000, 0x3C03C);
                        func_00152448((u32)(D_801F36C0 + 0x8E0));
                        {
                            CombatDrawCommand *commands = g_display_list_cursor;
                            CombatDrawCommand *texture;
                            s32 wrapped_x, scaled;
                            u32 origin;
                            s32 top;
                            g_display_list_cursor = commands + 1;
                            commands[0].first = sync_opcode;
                            commands[0].second = 0;
                            g_display_list_cursor = commands + 2;
                            commands[1].first = (PIXEL(x + 148) << 12) | ((PIXEL(row_y + 32) | 0xE4000000) & 0xFF000FFFU);
                            wrapped_x = (s16)((u32)(x + 20) << 2);
                            commands[1].second = (PIXEL(x + 20) << 12) | PIXEL(row_y + 24);
                            texture = commands + 2;
                            g_display_list_cursor = commands + 3;
                            texture->first = 0xE1000000;
                            if (wrapped_x < 0) {
                                scaled = wrapped_x;
                                if (scaled > 0) scaled = 0;
                                scaled = -scaled;
                                origin = (u32)scaled << 16;
                            } else {
                                origin = 0;
                            }
                            top = row_y + 24;
                            if ((s32)((u32)top << 2) < 0) {
                                s32 clipped, nonpositive;
                                top = (u32)top << 18;
                                scaled = (s32)top >> 13;
                                nonpositive = (s32)scaled <= 0;
                                nonpositive = -nonpositive;
                                scaled &= nonpositive;
                                clipped = 32 - scaled;
                                texture->second = origin | (u16)clipped;
                            } else {
                                texture->second = origin | 32;
                            }
                            PAIR(0xF1000000, 0x00800400);
                            PAIR(sync_opcode, 0);
                        }
                        PAIR(sync_opcode, 0);
                        PAIR(0xE200001C, 0x0F0A7008);
                        func_000523b4(alpha_panel->field18);
                        PAIR(sync_opcode, 0);
                    }
                    PANEL_LIST();
                    func_00152448((u32)D_80210258);
                    PAIR(sync_opcode, 0);
                    if (D_8021E3A0.field00 == row) {
                        func_0015F964(panel->field2C, panel->field34, row_y + 20, row_y + 36, D_8021E3BD);
                        if ((u16)panel->field28 != 3) func_001551C0(alpha_panel->field18);
                        func_00050604();
                        func_00152448((u32)D_80211530);
                    }
                    item = D_8021E3C3 ? D_8021E3C0[row] : D_801971F2[content->key].items[row];
                    func_0004ef34(item_get_name(item), x + 20, row_y + 21);
                    func_00050614();
                    if (item) {
                        PAIR(0xE3001001, 0x8000);
                        func_0015239C((u32)D_8021E3CC);
                        func_001ADB8C((void *)(x + 4), row_y + 20, item);
                    }
                    if (D_8021E3A0.field00 == row && D_8021E3AA.field06 == -1) {
                        s32 offset = D_8021E194 == 1 ? (D_80214F4C >= 4 ? 7 - D_80214F4C : D_80214F4C) : 0;
                        func_001524F4(panel->field2C - 16, PANEL_RECT(panel, 1), panel->field34 - 1, PANEL_RECT(panel, 3));
                        negative_origin_y = -(u32)y;
                        func_000577a0(x + offset - 12, (arrow_y - negative_origin_y) + 23);
                    }
                }
            }
        }
    }
    if (D_8021E3C3) {
        PANEL_LIST();
        func_001520E0(D_80211558, D_8021E3D0, 80, 17, 2);
        for (i = 0; i < visible; i++) {
            row = i + D_8021E3A0.field02;
            x = panel->field2C;
            if ((s16)D_8021E3A0.field08 == row) x += 4;
            if (row <= D_8021E3A0.field06) {
                func_00152448((u32)(D_8021E3A0.field00 == row || (s16)D_8021E3A0.field08 == row ? D_80211578 : D_80211558));
                func_0015F260(x + 128, y + i * 16 + 23, g_item_inventory[(u16)inventory_find_item_index(D_8021E3C0[row])].field03, 2);
            }
        }
    }
    x = panel->field2C;
    PANEL_LIST();
    func_0015239C((u32)D_80211BC8);
    PAIR(0xFD500000, (u32)D_802115A0);
    PAIR(0xF5500000, 0x07000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF3000000, 0x0730F093);
    SYNC();
    PAIR(0xF5481C00, 0);
    PAIR(0xF2000000, 0x1BC034);
    {
        CombatDrawCommand *commands = g_display_list_cursor;
        CombatDrawCommand *texture;
        s32 wrapped_x, scaled;
        u32 origin, vertical;
        g_display_list_cursor = commands + 1;
        commands[0].first = 0xE7000000;
        commands[0].second = 0;
        g_display_list_cursor = commands + 2;
        commands[1].first = (PIXEL(x + 18) << 12) | ((PIXEL(y + 19) | 0xE4000000) & 0xFF000FFFU);
        wrapped_x = (s16)((u32)(x + 4) << 2);
        commands[1].second = (PIXEL(x + 4) << 12) | PIXEL(y + 5);
        texture = commands + 2;
        g_display_list_cursor = commands + 3;
        texture->first = 0xE1000000;
        if (wrapped_x < 0) {
            scaled = wrapped_x * 8;
            if (scaled > 0) scaled = 0;
            scaled = 0xC00 - scaled;
            origin = (u32)scaled << 16;
        } else {
            origin = 0x0C000000;
        }
        texture->second = origin;
        if ((s32)((u32)(y + 5) << 2) < 0) {
            s32 clipped, nonpositive;
            clipped = (s32)((u32)(y + 5) << 18) >> 13;
            nonpositive = (s32)clipped <= 0;
            nonpositive = -nonpositive;
            clipped &= nonpositive;
            clipped = 0 - clipped;
            vertical = (u16)clipped;
            texture->second = origin | vertical;
        }
        PAIR(0xF1000000, 0x04000400);
        SYNC();
    }
    func_001524F4(panel->field2C, panel->field30 - 8, panel->field34 + 8, panel->field38);
    PANEL_LIST();
    PAIR(0xE3001201, 0);
    func_001520E0(D_80212318, D_80211DD0, 48, 56, 2);
    func_00151F40(x + 32, y - 3, 42);
    if (D_8021E3C3) func_00151F40(x + 128, y - 3, 88);
    if ((D_8021E194 & 1) && D_8021E3A0.field04 <= D_8021E3A0.field06) {
        func_000535d0(panel, (u8)D_8021E3A0.field02, (u8)D_8021E3A0.field04, (u8)D_8021E3A0.field06,
            panel->field34 - 4, panel->field30 + 24, panel->field38 - 12);
    }
}
