#include "game/army_org_squad_panel.h"

static inline void draw_squad_number(s32 digits, s32 bound, s32 value, s32 top, s32 left)
{
    if (value < 10000)
        bound = value;
    func_000885a8(left, top, bound, digits);
}

void func_00099f84(s32 unused, s32 window_address, u8 page)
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

    if (*(s16 *)((u8 *)window + page * 2 + 0xE0) == 0)
        return;

    x = window->current[0];
    y = window->current[1] - 1;
    load_squad_numbers();
    workspace = g_army_org_workspace;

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
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x3A0, ARMY_ORG_PANEL_ASSETS->image + 0x2F48, 32,
                  48, 2);
    column = 0;
    func_00087200(x + 46, y + 42, 0x27);
    func_00087200(x + 88, y + 42, 0x27);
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

        func_000C0EDC(before, column, &numbers.movement, &numbers.attack, &numbers.stats,
                      base_attack_out, base_stats_out, &numbers.capacity);
        func_000C0EDC(after, column, &numbers.movement, &numbers.preview_attack,
                      &numbers.preview_stats, base_attack_out, base_stats_out,
                      &numbers.preview_capacity);

        func_000881dc(numbers.preview_attack - numbers.attack);
        draw_squad_number(-4, 9999, numbers.preview_attack, attack_y, left);
        func_000881dc(numbers.preview_stats - numbers.stats);
        {
            s32 value = numbers.preview_stats;
            func_000885a8(left, stats_y, value >= 10000 ? 9999 : value, -4);
        }
        column_x += 34;
    }
    func_000881dc(numbers.preview_capacity - numbers.capacity);
    func_000885a8(x + 52, y + 44, numbers.preview_capacity, -2);
    if (before->field_1D != after->field_1D)
        func_00087200(x + 120, y + 43, 0x44);
    draw_squad_column_labels(x, y);
    func_000ab0fc(before->field_1D, x + 88, y + 41);
    if (before->field_1D != after->field_1D)
        func_000ab0fc(after->field_1D, x + 122, y + 41);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x2E0, ARMY_ORG_PANEL_ASSETS->image + 0x27A8, 16,
                  8, 2);
    func_00087200(x + 34, y + 43, 0x4D);
    if (before->legion != ARMY_ORG_EMPTY_SLOT) {
        ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[before->legion];
        for (column = 0; column < 5; column++) {
            if (legion->squads[column] == selected)
                break;
        }
        func_0008d8ec(x + 4, y + 39, legion->field_07, (u16)column);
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
