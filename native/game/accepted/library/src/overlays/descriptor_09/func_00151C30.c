#include "game/scenario_loader_draw.h"

extern u8 D_80213648[], D_80210AA8[], D_80210A20[];
extern u8 *D_801F3614;
void func_0015239C(u32 palette);

void func_00151C30(u16 squad_index, s32 item_count, s32 x, s32 y)
{
    s32 item_slot, left, top, column_x;
    s32 offset;
    s32 slots_to_draw;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    func_001520E0(D_80210AA8, D_80210A20, 16, 16, 2);
    slots_to_draw = item_count;
    for (item_slot = 0; item_slot < slots_to_draw; item_slot++) {
        column_x = (item_slot % 5) * 17;
        if (item_slot < 5) {
            offset = column_x + 8;
            left = x + offset;
        } else {
            offset = column_x - 11;
            left = x + offset;
        }

        if (item_slot < 5) {
            func_00151F40(left, y, 19);
        } else {
            func_00151F40(left, y + 17, 19);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    func_0015239C((u32)D_801F3614);

    for (item_slot = 0; item_slot < slots_to_draw; item_slot++) {
        if (g_squad_records[squad_index].items[item_slot]) {
            s32 column_index = item_slot - (item_slot / 5) * 5;
            column_x = column_index * 16;
            column_x += column_index;
            if (item_slot < 5) {
                offset = column_x + 8;
                left = x + offset;
            } else {
                offset = column_x - 11;
                left = x + offset;
            }
            top = y;
            if (item_slot >= 5) {
                top = y + 17;
            }

            COMBAT_DRAW_PAIR(0xFD500000,
                (u32)(D_801F3614 + (g_squad_records[squad_index].items[item_slot] * 256 + 256)));
            COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480400, 0);
            COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            func_00151F40(left, top, 27);
        }
    }
}
