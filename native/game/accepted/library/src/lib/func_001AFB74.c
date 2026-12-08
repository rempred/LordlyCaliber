#include "game/scenario_1a9290.h"
#include "game/scenario_item_views.h"
#include "game/boot_command_stream.h"

typedef struct {
    float pad00[5], eye_x, field18, eye_z, x, field24, z;
} ItemCamera;
extern ItemCamera *D_8018F58C;
extern ScenarioInventory g_equipment_inventory[];
extern u16 D_801F0FE4[], D_801F0B50, D_801F4020;
extern s8 D_801F0BC0;
extern u8 D_801F0BD1, D_801F1004[], D_801F1014[];
extern s32 D_801F0DE8[];
extern void *D_801EB2AC, *D_801EB2B0, *D_801EB2B4, *D_801EB2B8, *D_801EB2BC;
extern void *D_801EB2C0[];
extern float D_801F4014[], D_801F4018[], D_801F3628[], D_801F3688[], D_801F362C[], D_801F368C[];
extern float D_801F0DB8[], D_801F0DBC, D_801F0DC0, D_801F0DC4;
extern float D_801F3640[], D_801F36A8[], D_801F3A50[];
extern s32 inventory_find_equipment_index(s32), inventory_find_item_index(s32);
extern void func_00132CBC(void), func_001466E4(u32);
extern u32 func_00022e60(void);
extern void func_0011A850(float *, float *, float *, float *, float *, s32);

#define LOAD_FRAME(i) boot_command_stream_dispatch(0x0218E9B4, 21, -3, i)
#define RANDOM_MOD(n) ((s32)func_00022e60() % (n))

void func_001AFB74(s8 slot)
{
    u8 cells[3], sum;
    s32 i;

    if (slot >= 0) {
        D_801F0B50 = D_801F0FE4[slot];
        if (D_801F0B50 & 0x8000) {
            u16 key = D_801F0B50 & 0x7FFF;
            i = (u16)inventory_find_equipment_index(key);
            if (i == 0x1FF) {
                for (i = 0; i < 278; i++) {
                    if (g_equipment_inventory[i].field00 == 0) {
                        g_equipment_inventory[i].field00 = key;
                        g_equipment_inventory[i].field03 = 1;
                        break;
                    }
                }
            } else g_equipment_inventory[i].field03++;
            if (g_equipment_inventory[i].field03 >= 100) g_equipment_inventory[i].field03 = 99;
        } else {
            i = (u16)inventory_find_item_index(D_801F0B50);
            if (i == 0x1FF) {
                for (i = 0; i < 40; i++) {
                    if (g_item_inventory[i].field00 == 0) {
                        g_item_inventory[i].field00 = D_801F0B50;
                        g_item_inventory[i].field03 = 1;
                        break;
                    }
                }
            } else g_item_inventory[i].field03++;
            if (g_item_inventory[i].field03 >= 100) g_item_inventory[i].field03 = 99;
        }
    } else D_801F0B50 = 0;

    func_00132CBC();
    D_801F0BC0 = slot;
    D_801EB2AC = LOAD_FRAME(0);
    D_801EB2B0 = LOAD_FRAME(1);
    D_801EB2B4 = LOAD_FRAME(2);
    D_801EB2B8 = LOAD_FRAME(3);
    D_801EB2BC = LOAD_FRAME(4);
    D_801EB2C0[0] = LOAD_FRAME(5);
    D_801F0DE8[0] = -1;
    D_801F4014[0] = D_8018F58C->x - D_8018F58C->eye_x;
    D_801F4018[0] = D_8018F58C->z - D_8018F58C->eye_z;
    D_801F3628[0] = D_8018F58C->x;
    D_801F3688[0] = D_8018F58C->z;
    D_801F4020 = 1;
    D_801F0BD1 = 0;
    if (D_801F3628[0] < -5.0f) cells[0] = 0;
    else if (D_801F3628[0] < 5.0f) cells[0] = 1;
    else cells[0] = 2;
    if (D_801F3688[0] > 0.0f) cells[0] += 3;

    {
        s32 column_step = 1;
        s32 selected_cell;
        selected_cell = ((cells[0] + 3) % 6 + RANDOM_MOD(3)) % 3;
        cells[0] = selected_cell + ((u8)((u32)cells[0] / 3) == 0 ? 3 : 0);
        selected_cell = (((cells[0] + 3) % 6 + column_step) + RANDOM_MOD(2)) % 3;
        cells[1] = selected_cell + ((u8)((u32)cells[0] / 3) == 0 ? 3 : 0);
    }
    sum = (u32)cells[0] % 3 + (u32)cells[1] % 3;
    if (sum == 1) cells[2] = !(u8)((u32)cells[1] / 3) ? 5 : 2;
    else if (sum == 2) cells[2] = !(u8)((u32)cells[1] / 3) ? 4 : 1;
    else cells[2] = (u8)((u32)cells[1] / 3) ? 0 : 3;

    for (i = 0; i < 3; i++) {
        D_801F362C[i] = D_801F0DB8[0] + 1.0f + (u8)((u32)cells[i] % 3) *
            (D_801F0DB8[2] - D_801F0DB8[0] - 2.0f - 4.0f) / 2.0f + RANDOM_MOD(5);
        D_801F368C[i] = D_801F0DB8[1] + 1.0f + (u8)((u32)cells[i] / 3) *
            (D_801F0DB8[3] - D_801F0DB8[1] - 2.0f - 4.0f) + RANDOM_MOD(5);
    }
    if (D_801F0B50) {
        D_801F3628[4] = D_801F0DB8[0] + (D_801F0DC0 - D_801F0DB8[0]) * D_801F1004[slot] / 255.0f;
        D_801F368C[3] = D_801F0DBC + (D_801F0DC4 - D_801F0DBC) * D_801F1014[slot] / 255.0f;
    } else {
        D_801F3628[4] = D_801F0DB8[0] + 1.0f + RANDOM_MOD((s32)(D_801F0DC0 - D_801F0DB8[0] - 2.0f));
        D_801F368C[3] = D_801F0DBC + 1.0f + RANDOM_MOD((s32)(D_801F0DC4 - D_801F0DBC - 2.0f));
    }
    func_0011A850(D_801F3640, D_801F3628, D_801F3688, D_801F36A8, D_801F3A50, 5);
    func_001466E4(2);
}
