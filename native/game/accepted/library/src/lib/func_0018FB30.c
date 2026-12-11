#include "game/scenario_loader_draw.h"
#include "game/scenario_18f100_panels.h"
#include "game/scenario_item_views.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

extern Panel *D_8021B170;
extern s32 D_801F3658, D_801F0B9C, D_801ED5B0, D_8021B2B0, D_8021B2B4;
extern u8 D_8021B290[], D_8021B330[], D_8021B178[], D_8021B180[];
extern u8 D_802113D8[], D_802110B0[], D_801EB1D0[];
extern u8 D_80193BD1[][56];
extern u8 D_80193BD2[][56];
extern u8 D_80193BD3[][56];
extern u16 D_80193BD6[][28];
extern u16 D_80193BD8[][28];
extern u8 D_80193BDA[][56];
extern u8 D_80193BF3[][56];
extern u16 D_80193BEA[][28];
extern u16 D_80193BEC[][28];
extern u16 D_80193BEE[][28];
extern u16 D_80193BF0[][28];
extern u16 g_player_soldier_hp_table[];
extern u8 class_get_item_capacity(s32, s32);
extern s32 class_get_row_attack_id(s32, s32, s32), class_get_row_attack_count(s32, s32, s32);
extern char *attack_get_name(s32 attack);
extern s32 attack_get_category(s32 attack);
extern u8 attack_resolve_effective_category(u8 *attacks, s32 primary, s32 secondary, s32 attack, u8 element,
                         u16 stat0, u16 stat1, u16 stat2, u16 stat3);
extern void func_00153A14(s32 x, s32 y, u16 value, u16 maximum);
extern void func_00153ADC(s32 x, s32 y, s32 element);
extern void func_00154F0C(s32 x, s32 y, s32 value);
extern void func_0018F100(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t);

#define DRAW_FORMATION_TEXTURE() { \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000); \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_802113D8); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000); \
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_802110B0); \
    COMBAT_DRAW_PAIR(0xF5500000, 0x07018060); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x0718F400); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5400400, 0x18060); \
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C0C4); \
}
static __inline__ void draw_attack_bar(Panel *panel, s32 page, s32 x, s32 y, s32 kind)
{
    u8 *palette_base, *palette;
    s32 alpha;
    s16 left, top;
    s32 ds, dt;
    CombatDrawCommand *sync = g_display_list_cursor;
    CombatDrawCommand *primitive, *color_command;
    s32 rgba;
    sync->first = 0xE7000000;
    g_display_list_cursor = sync + 1;
    sync->second = 0;
    primitive = g_display_list_cursor++;
    primitive->first = 0xFA000000;
    alpha = PANEL_ALPHA(panel, page);
    color_command = primitive;
    rgba = alpha < 129 ? alpha | ~255 : -128;
    palette_base = D_801F36C0;
    color_command->second = rgba;
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F0B90 + 0x5B48));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000240);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x240);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
    palette = palette_base + 0x880;
    if (kind == 3) palette = palette_base + 0x8A0;
    func_00152448((u32)palette);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL(x + 129), 12, 12)) | COMBAT_DRAW_FIELD(CLIP_PIXEL(y + 40), 0, 12), XY_WORD(CLIP_PIXEL(x + 25), CLIP_PIXEL(y + 26)));
    {
        CombatDrawCommand *origin = g_display_list_cursor++;
        u32 s_word;
        origin->first = 0xE1000000;
        left = (x + 25) * 4;
        if (left < 0) {
            ds = (left * 17) >> 4;
            s_word = (u32)(-(ds < 1 ? ds : 0)) << 16;
        } else s_word = 0;
        if ((s32)((u32)(y + 26) * 4) < 0) {
            top = (y + 26) * 4; dt = top * 8;
            origin->second = s_word | ((32 - (dt < 1 ? dt : 0)) & 65535);
        } else { origin->second = s_word | 32; }
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x00880400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

#define DRAW_EMPTY_CARD(panel, page, left, top) { \
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000); \
    COMBAT_DRAW_PAIR(0xE3001201, 0x2000); \
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000); \
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | ((PANEL_ALPHA(panel, page) > 80 ? 80 : PANEL_ALPHA(panel, page)) & 255)); \
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240); \
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF); \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801F36C0 + 0x2C0)); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F0B90 + 0x20E8)); \
    COMBAT_DRAW_PAIR(0xF5500000, 0x07040100); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x0735F156); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5400C00, 0x00040100); \
    COMBAT_DRAW_PAIR(0xF2000000, 0x0017C08C); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL((left) + 144), 12, 12)) | COMBAT_DRAW_FIELD(CLIP_PIXEL((top) + 54), 0, 12), \
                     XY_WORD(CLIP_PIXEL(left), CLIP_PIXEL(top))); \
    COMBAT_DRAW_PAIR(0xE1000000, COMBAT_DRAW_FIELD(TEXTURE_ORIGIN((s16)((left) * 4)), 16, 16) | \
                     COMBAT_DRAW_FIELD(((top) * 4 < 0 ? -(((s16)((top) * 4) * 6 < 0) ? (s16)((top) * 4) * 6 : 0) : 0), 0, 16)); \
    COMBAT_DRAW_PAIR(0xF1000000, 0x03000300); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

#define RECT_COORD(v) ((u32)(s32)((float)(v) * 4.0f) & 0xFFF)

typedef struct { u8 header[0x7C]; s32 left; } ClipBounds;

static __inline__ void draw_pool_info(s32 x, s32 y, s32 member, s32 maximum)
{
    u16 value;
    s32 rank, threshold;
    value = D_80190F82.entries[member - 99];
    threshold = (u16)(maximum / 3u);
    rank = 1;
    if (value >= (u32)threshold) {
        threshold = ((s32)maximum * 2) / 3;
        rank = 2;
        if (value >= threshold) {
            threshold = maximum;
            rank = 3;
        }
    }
    func_00153A14(x + 54, y + 2, g_player_soldier_hp_table[member], threshold);
    func_00151318(x + 8, y + 2, rank, 1);
}

void func_0018FB30(Panel *panel, s32 page)
{
    s32 x, y, member, slot, formation_row;
    s32 formation_slot;
    u8 unit_bonus, action_id;
    s32 pool_x;
    MapUnit *unit;
    if (!PANEL_ALPHA(panel, page)) return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    unit = g_map_unit_ptrs[D_801F3658];
    member = func_0012DA10(unit);
    if (!member || func_0012DA9C(unit)) {
        unit_bonus = 0;
    } else {
        unit_bonus = g_player_character_records[D_801971F2[D_801F3658].members[0]].secondary_class_id == 0x21;
    }
    member = panel == D_8021B170 ? D_8021B2B0 : D_8021B2B4;
    for (slot = 0; slot < 9; ++slot) {
        if (D_8021B290[slot] == member) break;
    }
    formation_slot = slot;
    if (member != 0) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        func_001520E0(D_801F36C0 + 0x2E0, D_801F0B90 + 0x27A8, 16, 8, 2);
        func_00151F40(x + 35, y + 1, 0x47);
        func_0015394C();
        if (member >= 100) {
            func_00151318(x + 45, y + 2, 1, 1);
            pool_x = x;
            draw_pool_info(pool_x, y, member, D_80190F82.pool.maximum);
            func_00151F40(pool_x + 16, y + 2, 7);
            func_00151318(pool_x + 24, y + 2, 3, 1);
            func_0004ef34(D_8021B178, pool_x + 26, y + 10);
            DRAW_FORMATION_TEXTURE();
            if (formation_slot < 3) {
                slot = 33;
            } else {
                if (formation_slot < 6) {
                    slot = 17;
                    func_0018F100(pool_x + 2, y + 26, pool_x + 25, y + 42, 0, slot);
                    goto attack_bar;
                }
                slot = 0;
            }
            func_0018F100(pool_x + 2, y + 26, pool_x + 25, y + 42, 0, slot);
attack_bar:
            draw_attack_bar(panel, page, pool_x, y, 0);
            func_000523b4(PANEL_ALPHA(panel, page));
            func_0004ef34(D_8021B180, pool_x + 26, y + 26);
            func_0015394C();
            func_00154F0C(pool_x + 115, y + 31, unit_bonus + 1);
        } else if (member) {
            s32 action_value;
            u8 extra_attacks;
            func_00151318(x + 45, y + 2, class_get_item_capacity(D_80193BD1[member][0], D_80193BD2[member][0]), 1);
            func_0018F100(x + 5, y + 2, x + 19, y + 9, 20, 8);
            func_00151318(x + 20, y + 2, D_80193BD3[member][0], 2);
            func_00153A14(x + 54, y + 2, D_80193BD8[member][0], D_80193BD6[member][0]);
            func_00153ADC(x + 4, y + 10, D_80193BDA[member][0]);
            func_0004ef34(g_player_character_records[member].name, x + 26, y + 10);
            DRAW_FORMATION_TEXTURE();
            if (slot < 3) { slot = 33; action_value = 2; }
            else if (slot < 6) { slot = 17; action_value = 1; }
            else { slot = 0; action_value = 0; }
            formation_row = action_value;
            func_0018F100(x + 2, y + 26, x + 25, y + 42, 0, slot);
            action_value = class_get_row_attack_id(D_80193BD1[member][0], D_80193BD2[member][0], formation_row);
            action_id = action_value;
            attack_resolve_effective_category(&action_id, D_80193BD1[member][0], D_80193BD2[member][0], action_id, D_80193BDA[member][0],
                          D_80193BEA[member][0], D_80193BEC[member][0],
                          D_80193BEE[member][0], D_80193BF0[member][0]);
            slot = (u8)attack_get_category(action_id);
            draw_attack_bar(panel, page, x, y, slot);
            extra_attacks = 0;
            func_000523b4(PANEL_ALPHA(panel, page));
            func_0004ef34(attack_get_name(action_id), x + 26, y + 26);
            func_0015394C();
            if (unit_bonus) {
                extra_attacks += !(D_80193BF3[member][0] & 2);
            }
            func_00154F0C(x + 115, y + 31, extra_attacks + (u8)class_get_row_attack_count(D_80193BD1[member][0], D_80193BD2[member][0], formation_row));
        }
    } else {
        DRAW_EMPTY_CARD(panel, page, x, y);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EB1D0);
    if (D_801F0B9C != -1 && D_8021B330[D_801ED5B0] == 0) {
        s32 left, edge;
        CombatDrawCommand *scissor;
        {
            CombatDrawCommand *sync = g_display_list_cursor;
            sync->first = 0xE7000000;
            sync->second = 0;
            g_display_list_cursor = sync + 1;
            edge = ((ClipBounds *)panel)->left;
            scissor = g_display_list_cursor++;
            left = edge - 32;
        }
        scissor->first = 0xED000000 | ((left >= 0 ? RECT_COORD(left) : 0) << 12)
                       | (PANEL_RECT(panel, 1) >= 0 ? RECT_COORD(PANEL_RECT(panel, 1)) : 0);
        scissor->second = ((PANEL_RECT(panel, 2) == 320 ? 319 * 4 : RECT_COORD(PANEL_RECT(panel, 2))) << 12)
                        | (PANEL_RECT(panel, 3) == 240 ? 239 * 4 : RECT_COORD(PANEL_RECT(panel, 3)));
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        if (!D_8021B290[D_801ED5B0]) {
            func_0018F100(154, y + 16, 166, y + 32, 3, 0);
        } else {
            func_0018F100(154, y + 7, 166, y + 23, 3, 0);
            func_0018F100(154, y + 25, 166, y + 41, 17, 0);
        }
    }
}
