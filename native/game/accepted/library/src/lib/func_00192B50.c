#include "game/scenario_loader_draw.h"
#include "game/scenario_18f100_panels.h"
#include "game/scenario_item_views.h"
#include "game/scenario_source_record.h"
#include "game/indexed_record_lookup.h"

extern u8 D_801F365B, D_8021B2E0, D_8021B1FC, D_8021B309;
extern s32 D_8021B2E4, D_8021B2E8;
extern u8 *D_80214F5C, *D_8021B310, *D_8021B30C, *D_801F3614;
extern u8 D_80213648[], D_80210AA8[], D_80210A20[], D_8021B230[];
extern u8 D_80187C59[][72], D_8018ECE4[][6];
extern u32 func_0014F300(s32 source);
extern void func_0015239C(u32 palette);
extern s32 func_00043e18(s32 primary, s32 secondary);

#define PORTRAIT_X(panel, base) ((base) + (1 - (s8)(panel)->field22) * 106)

#define NEGATIVE_PART(value) ((value) < 0 ? (value) : 0)
#define TEXTURE_TOP(y) ((s16)(((y) + 28) * 4) * 16)

#define SLOT_COORDS(i, left, top, x, y) { \
    if ((i) < 3) { x = (left) + (i) * 18 + 12; y = (top) + 4; } \
    else if ((i) < 7) { x = (left) + ((i) - 3) * 18 + 4; y = (top) + 22; } \
    else { x = (left) + ((i) - 7) * 18 + 12; y = (top) + 40; } \
}

static __inline__ s32 label_offset(s32 side) { return side * 21 + 10; }

static __inline__ s32 row_byte(s8 record) { return record; }

void func_00192B50(Panel *panel, s32 page)
{
    s32 grid_x, info_x, panel_y, x, y, slot, hidden, sprite;
    u8 primary, secondary;
    u8 record, count;
    s32 active;
    u8 *image_bank;
    u8 lookup_class, other_class;
    if (!PANEL_ALPHA(panel, page)) return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    if ((s8)panel->field22 == 0) {
        grid_x = panel->field2C;
        info_x = grid_x + 74;
        panel_y = panel->field30;
        record = D_801F365B;
        if (D_8021B2E4 >= D_8021B309) active = D_8021B2E4 - D_8021B309;
        else if (D_8021B2E8 >= 0 && D_8021B2E8 >= D_8021B309) active = D_8021B2E8 - D_8021B309;
        else active = -1;
        hidden = -1;
        if (D_8021B1FC == 5) hidden = D_8021B2E4 < D_8021B309 ? D_8021B2E8 - D_8021B309 : D_8021B2E4 - D_8021B309;
    } else {
        grid_x = panel->field2C + 132;
        info_x = panel->field2C;
        panel_y = panel->field30;
        record = row_byte(D_8021B2E0);
        if (D_8021B2E4 < D_8021B309) active = D_8021B2E4;
        else if (D_8021B2E8 >= 0 && D_8021B2E8 < D_8021B309) active = D_8021B2E8;
        else active = -1;
        hidden = -1;
        if (D_8021B1FC == 5) hidden = D_8021B2E4 >= D_8021B309 ? D_8021B2E8 : D_8021B2E4;
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    func_001520E0(D_80210AA8, D_80210A20, 16, 16, 2);
    count = func_0014F300(record);
    for (slot = 0; slot < count; ++slot) {
        s32 slot_y;
        SLOT_COORDS(slot, grid_x, panel_y, x, slot_y);
        func_00151F40(x, slot_y, 0x13);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    func_0015239C((u32)D_801F3614);
    for (slot = 0; slot < count; ++slot) {
        if ((g_func_001957D0_source_records[record].field_0D[slot] != 0) & (slot != hidden)) {
            s32 slot_y;
            SLOT_COORDS(slot, grid_x, panel_y, x, slot_y);
            COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F3614 + 
                             (g_func_001957D0_source_records[record].field_0D[slot] * 256 + 256)));
            COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480400, 0);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            func_00151F40(x, slot_y, 0x1B);
        }
    }
    y = panel_y + 6;
    func_0015394C();
    func_00151F40(info_x + 6, y, 4);
    func_00151F40(info_x + 25, y, 0);
    func_00151F40(info_x + 6, panel_y + 19, 5);
    func_00151318(info_x + 42, y, g_func_001957D0_source_records[record].field_00, 2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFC0);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD180000, (u32)D_80214F5C);
    COMBAT_DRAW_PAIR(0xF5180000, 0x07054150);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0x54150);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = D_800E9BA0++;
        CombatDrawCommand *origin;
        s16 left;
        rect->first = (0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL(PORTRAIT_X(panel, info_x) + 25), 12, 12))
                    | COMBAT_DRAW_FIELD(CLIP_PIXEL(panel_y + 60), 0, 12);
        rect->second = XY_WORD(CLIP_PIXEL(PORTRAIT_X(panel, info_x) + 5), CLIP_PIXEL(panel_y + 28));
        origin = D_800E9BA0++;
        origin->first = 0xE1000000;
        left = (PORTRAIT_X(panel, info_x) + 5) * 4;
        origin->second = ((u32)(left < 0 ? -NEGATIVE_PART(left * 24) : 0) << 16)
                       | ((s32)((u32)(panel_y + 28) * 4) < 0
                          ? (-NEGATIVE_PART(TEXTURE_TOP(panel_y)) & 0xFFFF) : 0);
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x0C000800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    func_000523b4(PANEL_ALPHA(panel, page));
    primary = D_80193BC0[D_801971F2[record].members[0]].primary_class_id;
    secondary = D_80193BC0[D_801971F2[record].members[0]].secondary_class_id;
    lookup_class = (u8)primary;
    other_class = (u8)secondary;
    sprite = func_00043e18(lookup_class, other_class);
    lookup_class = D_80187C59[lookup_class][0] == other_class ? primary : secondary;
    image_bank = (D_8018ECE4[lookup_class][0] & 0x80) ? D_8021B310 : D_8021B30C;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0015239C((u32)(image_bank + 0x200));
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(image_bank + ((u8)sprite * 0x180 + 0x400)));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0x80200);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);
    func_00151F40(PORTRAIT_X(panel, info_x) + 8, panel_y + 32, 0x5E);
    if (active >= 0) {
        func_0004ef34(func_000453e0(g_func_001957D0_source_records[record].field_0D[active]),
                      info_x + label_offset((s8)panel->field22), panel_y + 36);
    } else {
        func_0004ef34(D_8021B230, info_x + label_offset((s8)panel->field22), panel_y + 38);
    }
    func_0004ef34(D_80193BC0[D_801971F2[record].members[0]].name, info_x + 44, panel_y + 15);
}
