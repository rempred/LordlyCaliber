#include "game/army_records.h"
#include "game/dialog134.h"
#include "game/cold_boot_loader_panels.h"
#include "game/scenario_item_views.h"
#include "game/scenario_19c760.h"

extern void *resource_alloc(u32 requested);
extern void *resource_free(void *pointer);

struct ShopCategoryRow;
extern void func_0015EF40(struct ShopCategoryRow *);
extern void func_0015DF10(u32);
extern void func_00052284(Panel *);
extern void stage_squad_compact_items(void *);
extern u8 class_get_unit_size(int, int);
extern void memset_00023780(void *, int);
extern u32 func_0014F300(s32);
extern int func_001A1424(void), func_001A2500(u8);
extern void func_001A1F84(u8);
extern void func_001A26AC(void), func_001A2830(u8), func_001A276C(u8);
extern u8 D_8021B39F, D_8021B440, D_8021B441, D_8021B45C;
extern u8 D_8021B45D[][5], D_8021B4A8[], D_8021B4C0[], D_8021B4D6, D_8021B4D7, D_8021B4D8, D_8021B4F0[];
extern s32 D_8021B468[][8], D_8021B508, D_8021B50C, D_801F3658, D_801F3660, D_801F3618;
extern s32 D_801ED5B0, D_801ED5B4, D_801F0D7C, D_801F0B9C, D_801F0B94, D_801F0B98[], D_801F0B78, D_801F0B7C[];
extern u8 D_80210219, *D_8021B4DC;
extern void *D_8021B444;
extern Panel *D_8021B448[], *D_8021B44C, *D_8021B454;
extern s16 D_8021B4E0[], D_8021B4E2, D_8021B4E4, D_8021B4E6;
extern u16 *D_801F0CA0, *D_800C4BDC, *D_800C4C4C;

extern Panel *volatile D_8021B450;

static __inline__ void open_formation(void)
{
    D_8021B450 = func_00051eb0(0, 0, func_001A0264, 40, 100, 280, 220, 20, 100, 300, 220);
    D_8021B450->flags |= 3;
}

static __inline__ void finish_formation(void)
{
    func_00052284(D_8021B448[0]);
    func_001A2830(2);
    func_001A26AC();
    func_001A2580();
    D_801ED5B0 = -1;
    D_801ED5B4 = -1;
    D_801F0D7C = -1;
    D_801F0B9C = -1;
    D_8021B440 = 12;
    D_8021B39F = 4;
}

static __inline__ void show_position(u8 position)
{
    if (position < 9) {
        D_801ED5B0 = position;
        D_801ED5B4 = -2;
    } else if (position < 18) {
        D_801ED5B0 = -2;
        D_801ED5B4 = position - 9;
    } else {
        D_801ED5B0 = -2;
        D_801ED5B4 = -2;
    }
}

static __inline__ void move_position(void)
{
    u8 position = D_8021B4D6, old_position = position;
    if (position < 18) {
        s32 grid_position = position;
        if (*D_800C4C4C & 0x800) {
            if (position >= 9 ? grid_position >= 12 : grid_position >= 3)
                position -= 3;
        } else if (*D_800C4C4C & 0x400) {
            if (position >= 9 ? grid_position < 15 : grid_position < 6)
                position += 3;
            else {
                s32 projected;
                if (position >= 9)
                    projected = ((s32)position - 12) * 4 / 6 + 18;
                else
                    projected = ((s32)position - 6) * 4 / 6 + 18;
                position = projected;
            }
        }
        if (*D_800C4C4C & 0x200) {
            if ((u8)(position % 3) < 2)
                position++;
            else if (position < 9)
                position += 7;
        } else if (*D_800C4C4C & 0x100) {
            if ((u8)(position % 3))
                position--;
            else if (position >= 9)
                position -= 7;
        }
    } else {
        if (*D_800C4C4C & 0x800) {
            s32 row = ((s32)position - 17) * 6 / 4;
            s32 left = row + 5;
            position = position < 20 ? left : row + 11;
        }
        if (*D_800C4C4C & 0x200) {
            if (position < 21)
                position++;
        } else if (*D_800C4C4C & 0x100) {
            if (position > 18)
                position--;
        }
    }
    if (position != old_position)
        func_0015DF10(2);
    D_8021B4D6 = position;
    show_position(position);
}

u8 func_0019C760(void *entries)
{
    /* The saved registers begin at 0x40, above four unused frame words. */
    s32 frame_space[4];
    s32 *list = entries;
    s32 side, slot, count, answer;
    u8 group, position;
    s32 member;
    switch (D_8021B39F) {
    case 0: {
        s32 *end = list;
        for (count = 0; *end >= 0; count++)
            end++;
        D_8021B4DC = resource_alloc(count + 1);
        for (count = 0; *list >= 0; count++)
            D_8021B4DC[count] = *list++;
        D_8021B4DC[count] = 255;
        D_8021B4E6 = count - 1;
        D_8021B4E0[0] = D_8021B4E2 = 0;
        if (D_8021B4E6 >= 5)
            D_8021B4E4 = 5;
        else
            D_8021B4E4 = count;
        count = D_8021B4DC[0];
        D_801F0B94 = 158;
        D_801F0B98[0] = 96;
        D_801F0B78 = 82;
        D_801F0B7C[0] = 120;
        answer = -1;
        D_801ED5B0 = answer;
        D_801F3660 = answer;
        D_801ED5B4 = answer;
        D_8021B440 = 0;
        D_8021B39F = 1;
        D_801F3618 = count;
        break;
    }
    case 1:
        if (D_8021B440 == 0) {
            D_8021B448[2] = func_00051eb0(0x400, 0, func_0019F830, 84, 124, 92, 132, 32, 84, 144, 172);
            func_00134830(0x3C, 0, 0, 0, 2, 30);
        } else if (D_8021B440 >= 9) {
            D_80210219 = 0x22;
            D_8021B448[0] = 0;
            D_8021B448[1] = 0;
            D_8021B448[3] = 0;
            D_8021B39F = 2;
        }
        D_8021B440++;
        break;
    case 2:
        answer = func_00134830(0x3C, 0, 0, 0, 2, 30);
        if (answer == 1) {
            Panel **window_slot = &D_8021B448[2];
            func_00052284(*window_slot);
            D_801F3660 = D_801F3658;
            *window_slot = func_00051eb0(0, 0, func_001A0264, 40, 100, 280, 220, 20, 100, 300, 220);
            D_8021B448[2]->flags |= 3;
            D_8021B39F = 6;
            func_0015DF10(6);
        } else if (answer == 3) {
            D_8021B440 = 0;
            D_8021B39F = 15;
            func_0015DF10(1);
        } else
            func_0015EF40((struct ShopCategoryRow *)D_8021B4E0);
        D_8021B45C = D_8021B4DC[D_8021B4E0[0]];
        D_801F3618 = D_8021B45C;
        break;
    case 3:
    case 4:
        if (*D_800C4BDC & (D_801F0CA0[0] | D_801F0CA0[1])) {
            func_00052284(D_8021B448[0]);
            func_00052284(D_8021B44C);
            D_801F3660 = -1;
            D_8021B440 = 0;
            D_8021B39F = 1;
            func_0015DF10(6);
        }
        break;
    case 5:
        if (D_8021B440 < 12) {
            D_801F0B98[0]++;
            D_801F0B7C[0]++;
            if (D_8021B440 >= 11) {
                open_formation();
                D_8021B39F = 6;
            }
        } else {
            D_801F0B98[0]--;
            D_801F0B7C[0]--;
            if (D_8021B440 >= 23)
                D_8021B39F = 4;
        }
        D_8021B440++;
        break;
    case 6: {
        u8 *members = D_8021B4A8;
        u8 *sizes = D_8021B4C0;
        memset_00023780(members, 22);
        memset_00023780(sizes, 22);
        for (side = 0; side < 2; side++) {
            if (side)
                group = D_801F3658;
            else
                group = D_8021B45C;
            for (slot = 0; slot < 5; slot++) {
                member = D_801971F2[group].members[slot];
                if (member) {
                    s32 cell = D_801971F2[group].positions[slot];
                    D_8021B4A8[side * 9 + cell] = member;
                    if (member >= 100)
                        D_8021B4C0[side * 9 + cell] = 1;
                    else
                        D_8021B4C0[side * 9 + cell] = class_get_unit_size(g_player_character_records[member].primary_class_id,
                                                                      g_player_character_records[member].secondary_class_id);
                }
            }
        }
        for (side = 0; side < 2; side++) {
            if (side)
                group = D_801F3658;
            else
                group = D_8021B45C;
            for (slot = 0; slot < 4; slot++) {
                D_8021B468[side][slot] = func_001A215C(group, slot);
                D_8021B468[side][4 + slot] = func_001A2500(group);
            }
            for (slot = 0; slot < 5; slot++)
                D_8021B45D[side][slot] = D_801971F2[group].members[slot];
        }
    }
        D_8021B4D8 = func_0014F300((u8)D_801F3658);
        position = D_801971F2[D_8021B45C].positions[0];
        D_8021B508 = -1;
        D_8021B50C = -1;
        D_8021B4D6 = position;
        func_001A276C(0);
        D_8021B39F = 10;
        break;
    case 10:
        if ((*D_800C4BDC & D_801F0CA0[3]) && !func_0005526c(0x300)) {
            func_00054e24(0x31057, 0x200, 152, 112, 168, 128, 24, 100, 296, 140);
            func_0015DF10(16);
        } else if (!func_0005526c(0x300)) {
            move_position();

            if (*D_800C4BDC & D_801F0CA0[0]) {
                if (D_8021B508 != -1) {
                    D_8021B441 = D_8021B4F0[D_8021B4D6];
                    if (!D_8021B441) {
                        func_001A1B38();
                        func_001A2830(1);
                        D_8021B4D7 = D_8021B508;
                        D_8021B508 = -1;
                        D_801F0D7C = -1;
                        D_801F0B9C = -1;
                        func_0015DF10(0);
                    } else {
                        goto formation_error;
                    }
                } else {
                    D_8021B441 = func_001A1424();
                    if (!D_8021B441) {
                        func_001A1440();
                        D_8021B508 = D_8021B4D6;
                        if (D_8021B508 < 9)
                            D_801F0B9C = D_8021B508;
                        else if (D_8021B508 < 18)
                            D_801F0D7C = D_8021B508 - 9;
                        func_001A276C(1);
                        func_0015DF10(6);
                    } else {
                        if (D_8021B441 >= 2) {
                        formation_error:
                            D_8021B39F = 12;
                        }
                        func_0015DF10(9);
                    }
                }
            } else if (*D_800C4BDC & D_801F0CA0[1]) {
                if (D_8021B508 != -1) {
                    func_001A2830(1);
                    D_8021B4D7 = D_8021B4D6;
                    D_8021B4D6 = D_8021B508;
                    D_8021B508 = -1;
                    D_801F0D7C = -1;
                    D_801F0B9C = -1;
                    show_position(D_8021B4D6);
                } else {
                    s32 reserve_slot;
                    for (reserve_slot = 18; reserve_slot < 22; reserve_slot++) {
                        if (D_8021B4A8[reserve_slot]) {
                            D_8021B441 = 0x3E;
                            D_8021B39F = 12;
                            func_0015DF10(9);
                            return D_8021B39F;
                        }
                    }
                    if ((u16)D_8021B4D8 != (u16)func_0014F300((u8)D_801F3658)) {
                        D_8021B39F = 11;
                    } else {
                        finish_formation();
                        D_8021B4D7 = D_8021B4D6;
                    }
                }
                func_0015DF10(1);
            }
        }
        break;
    case 12:
        if (func_00134830(D_8021B441, 0, 0, 0, 1, 112) != 2) {
            D_8021B39F = 10;
            func_0015DF10(6);
        }
        break;
    case 11:
        if (func_00134830(0x3D, 0, 0, 0, 2, 112) != 2) {
            func_001A1F84(D_8021B4D8);
            finish_formation();
            func_0015DF10(6);
        }
        break;
    case 15:
        if (D_8021B440 == 0) {
            func_00052284(D_8021B448[2]);
            if (D_8021B448[0])
                func_00052284(D_8021B448[0]);
            if (D_8021B44C)
                func_00052284(D_8021B44C);
            if (D_8021B454)
                func_00052284(D_8021B454);
            D_801F3618 = -1;
        } else if (D_8021B440 >= 9) {
            resource_free(D_8021B4DC);
            D_8021B39F = 0;
            resource_free(D_8021B444);
            stage_squad_compact_items(&g_squad_records[D_801F3658]);
            stage_squad_compact_items(&g_squad_records[D_8021B45C]);
        }
        D_8021B440++;
        break;
    }
    return D_8021B39F;
}
