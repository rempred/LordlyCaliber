#include "game/scenario_19c760.h"
#include "game/scenario_loader_draw.h"
#include "game/character_record.h"

#include "game/character_display_records.h"
extern u16 D_80190F82[];

extern Panel *D_8021B448[], *D_8021B44C;
extern u8 D_8021B4D6, D_8021B4D7, D_8021B45C, D_8021B4A8[], D_8021B4F0[];
extern s32 D_8021B508, D_801F3658;
extern u8 D_8021B390[], D_8021B398[], D_802113D8[], D_802110B0[], D_801EB1D0[];
extern u16 g_player_soldier_hp_table[];
extern u8 class_get_item_capacity(int, int);
extern int class_get_row_attack_id(int, int, int), class_get_row_attack_count(int, int, int), attack_get_category(int);
extern char *attack_get_name(int);
extern u8 attack_resolve_effective_category(u8 *, s32, s32, s32, u8, u16, u16, u16, u16);
extern void func_00153A14(s32, s32, u16, u16), func_00153ADC(s32, s32, s32);
extern void func_00154F0C(s32, s32, s32), func_0019DFE8(s32, s32, s32, s32, s32, s32);

#define LOAD_POSITION_IMAGE()                                                                                \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);                                                                \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_802113D8);                                                       \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);                                                            \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)D_802110B0);                                                       \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07018060);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x0718F400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400400, 0x18060);                                                               \
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C0C4);                                                               \
    }

#define LOAD_ACTION_STRIP()                                                                                  \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);                                                            \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F0B90 + 0x5B48));                                            \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000240);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400200, 0x240);                                                                 \
        COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);                                                               \
    }

#define LOAD_EMPTY_IMAGE()                                                                                   \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);                                                            \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801F36C0 + 0x2C0));                                             \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F0B90 + 0x20E8));                                            \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07040100);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x0735F156);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400C00, 0x40100);                                                               \
        COMBAT_DRAW_PAIR(0xF2000000, 0x17C08C);                                                              \
    }

#define MIN_ZERO(v) ((v) < 0 ? (v) : 0)
#define CLIP_X(left, step) ((s16)((left) * 4) < 0 ? MIN_ZERO(((s16)((left) * 4) * (step)) >> 7) : 0)
#define CLIP_Y(top, step) ((top) * 4 < 0 ? MIN_ZERO(((s16)((top) * 4) * (step)) >> 7) : 0)
#define DRAW_IMAGE(left, top, right, bottom, t, dx, dy)                                                      \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL(right), 12, 12)) |                       \
                             COMBAT_DRAW_FIELD(CLIP_PIXEL(bottom), 0, 12),                                   \
                         XY_WORD(CLIP_PIXEL(left), CLIP_PIXEL(top)));                                        \
        COMBAT_DRAW_PAIR(0xE1000000, COMBAT_DRAW_FIELD(-CLIP_X(left, dx), 16, 16) |                          \
                                         COMBAT_DRAW_FIELD((t) - CLIP_Y(top, dy), 0, 16));                   \
        COMBAT_DRAW_PAIR(0xF1000000, ((u32)(dx) << 16) | (dy));                                              \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
    }
#define DRAW_ACTION_STRIP(adjust)                                                                            \
    {                                                                                                        \
        u8 *palette_base, *palette_address;                                                                  \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(                                                                                    \
            0xFA000000,                                                                                      \
            (PANEL_ALPHA(panel, page) <= 128 ? (0xFFFFFF00u | PANEL_ALPHA(panel, page)) : 0xFFFFFF80u));     \
        palette_base = D_801F36C0;                                                                           \
        LOAD_ACTION_STRIP();                                                                                 \
        palette_address = palette_base + 0x880;                                                              \
        if (adjust)                                                                                          \
            palette_address = palette_base + 0x8A0;                                                          \
        func_00152448((u32)palette_address);                                                                 \
        DRAW_IMAGE(x + 25, y + 26, x + 129, y + 40, 32, 0x88, 0x400);                                        \
        func_000523b4(PANEL_ALPHA(panel, page));                                                             \
    }
#define SELECT_ROW(pos, tex, action_row)                                                                     \
    {                                                                                                        \
        if ((pos) < 3) {                                                                                     \
            (tex) = 33;                                                                                      \
            (action_row) = 2;                                                                                \
        } else if ((pos) < 6) {                                                                              \
            (tex) = 17;                                                                                      \
            (action_row) = 1;                                                                                \
        } else {                                                                                             \
            (tex) = 0;                                                                                       \
            (action_row) = 0;                                                                                \
        }                                                                                                    \
    }

void func_0019E2E0(Panel *panel, s32 page)
{
    s32 x, y, display_index;
    s32 position;
    s32 member;
    u8 bonus, action;
    s32 row;
    if (!PANEL_ALPHA(panel, page))
        return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    if (panel == D_8021B448[0])
        display_index = D_8021B508 != -1 ? D_8021B508 : D_8021B4D6;
    else
        display_index = D_8021B508 == -1 ? D_8021B4D7 : D_8021B4D6;
    member = D_8021B4A8[display_index];
    bonus = 0;
    if (display_index < 9)
        bonus = g_player_character_records[D_801971F2[D_8021B45C].members[0]].record.secondary_class_id == 0x21;
    else if (display_index < 18 &&
             g_player_character_records[D_801971F2[D_801F3658].members[0]].record.secondary_class_id == 0x21)
        bonus = 1;
    position = display_index < 18 ? (display_index < 9 ? display_index : display_index - 9) : 9;
    if (member) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        func_001520E0(D_801F36C0 + 0x2E0, D_801F0B90 + 0x27A8, 16, 8, 2);
        func_00151F40(x + 35, y + 1, 0x47);
        func_0015394C();
        if (member >= 100) {
            s32 limit;
            s32 count;
            func_00151318(x + 45, y + 2, 1, 1);
            limit = D_80190F82[0] / 3;
            count = 1;
            if (D_80190F82[member - 99] >= (u32)(u16)limit) {
                limit = D_80190F82[0] * 2 / 3;
                count = 2;
                if (D_80190F82[member - 99] >= limit) {
                    limit = D_80190F82[0];
                    count = 3;
                }
            }
            func_00153A14(x + 54, y + 2, g_player_soldier_hp_table[member], limit);
            func_00151318(x + 8, y + 2, count, 1);
            func_00151F40(x + 16, y + 2, 7);
            func_00151318(x + 24, y + 2, 3, 1);
            func_0004ef34(D_8021B390, x + 26, y + 10);
            if (position != 9) {
                LOAD_POSITION_IMAGE();
                {
                    SELECT_ROW(position, display_index, row);
                    func_0019DFE8(x + 2, y + 26, x + 25, y + 42, 0, display_index);
                }
                DRAW_ACTION_STRIP(0);
                func_0004ef34(D_8021B398, x + 26, y + 26);
                func_0015394C();
                func_00154F0C(x + 113, y + 31, bonus + 1);
            }
        } else if (member) {
            func_00151318(x + 45, y + 2,
                          class_get_item_capacity(g_player_character_records[member].record.primary_class_id,
                                        g_player_character_records[member].record.secondary_class_id),
                          1);
            func_0019DFE8(x + 5, y + 2, x + 19, y + 9, 20, 8);
            func_00151318(x + 20, y + 2, g_player_character_records[member].record.level, 2);
            func_00153A14(x + 54, y + 2, g_player_character_records[member].record.hp, g_player_character_records[member].record.max_hp);
            func_00153ADC(x + 4, y + 10, g_player_character_records[member].record.element);
            func_0004ef34(g_player_character_records[member].record.name, x + 26, y + 10);
            if (position != 9) {
                LOAD_POSITION_IMAGE();
                {
                    s32 kind;
                    SELECT_ROW(position, display_index, kind);
                    row = kind;
                }
                func_0019DFE8(x + 2, y + 26, x + 25, y + 42, 0, display_index);
                action = class_get_row_attack_id(g_player_character_records[member].record.primary_class_id,
                                       g_player_character_records[member].record.secondary_class_id, row);
                attack_resolve_effective_category(
                    &action, g_player_character_records[member].record.primary_class_id,
                    g_player_character_records[member].record.secondary_class_id, action, g_player_character_records[member].record.element,
                    g_player_character_records[member].record.equipment_slot_0, g_player_character_records[member].record.equipment_slot_1,
                    g_player_character_records[member].record.equipment_slot_2, g_player_character_records[member].record.equipment_slot_3);
                display_index = (u8)attack_get_category(action);
                DRAW_ACTION_STRIP(display_index == 3);
                func_0004ef34(attack_get_name(action), x + 26, y + 26);
                func_0015394C();
                {
                    u8 extra = 0;
                    if (bonus) {
                        if (g_player_character_records[member].record.status_flags & 2)
                            extra = 0;
                        else
                            extra = 1;
                    }
                    func_00154F0C(x + 113, y + 31,
                                  extra + (u8)class_get_row_attack_count(g_player_character_records[member].record.primary_class_id,
                                                            g_player_character_records[member].record.secondary_class_id,
                                                            row));
                }
            }
        }
    } else {
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        COMBAT_DRAW_PAIR(0xFA000000, (PANEL_ALPHA(panel, page) < 81 ? (0xFFFFFF00u | PANEL_ALPHA(panel, page))
                                                                    : 0xFFFFFF50u));
        LOAD_EMPTY_IMAGE();
        DRAW_IMAGE(x, y, x + 144, y + 54, 0, 0x300, 0x300);
    }
    if (panel == D_8021B44C && D_8021B508 != -1 && !D_8021B4F0[D_8021B4D6]) {
        func_001524F4(0, 0, 320, 240);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EB1D0);
        if (D_8021B4A8[D_8021B4D6]) {
            func_00151F40(154, 25, 0x24);
            func_00151F40(154, 44, 0x25);
        } else
            func_00151F40(154, 34, 0x25);
    }
}
