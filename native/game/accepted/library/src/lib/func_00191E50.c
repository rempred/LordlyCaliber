#include "game/scenario_18f100_panels.h"
#include "game/scenario_18f100_slots.h"
#include "game/panel_constructor.h"
#include "game/cold_boot_loader_panels.h"

extern s32 D_8021B2E4, D_8021B2E8, D_8021B300[2], D_8021B304, *D_8021B324;
extern u8 *D_8021B314;
extern s16 D_8021B318, D_8021B31A, D_8021B31C, D_8021B31E;
extern float D_8021B2F0, D_8021B2F4;
extern u8 D_801F365B, D_8021B2E0, D_8021B309, D_8021B1FC, D_8021B2D0, D_8021B2D1, D_8021B308, D_80210219;
extern u16 *D_800C4BDC, *D_800C4C4C, *D_801F0CA0;
#include "game/scenario_source_record.h"
extern Panel *D_8021B2D4, *D_8021B2D8, *D_8021B2DC;
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *allocation);
extern void func_00194F1C(void), func_00194F6C(void);
extern void func_00052284(Panel *panel);
extern void func_0015DF10(u32 sound);
extern u32 func_0014F300(s32 source);
struct ShopCategoryRow;
extern void func_0015EF40(struct ShopCategoryRow *row);

static __inline__ s32 bottom_slot(s32 slot, s32 count)
{
    s32 last = count - 1;
    s32 next;
    if (count >= 7) next = slot + ((last - 1) / 3) * 3;
    else next = slot + (last / 3) * 3;
    return next + (count >= 8);
}

u8 func_00191E50(void)
{
    s32 slot, previous, count, other_count;
    u8 side, previous_side;
    u8 transfer[2];
    /* The transfer results occupy the first two bytes of the retail local area. */
    u8 frame_space[12];
    if ((*D_800C4BDC & D_801F0CA0[3]) && !func_0005526c(0x300) && D_8021B1FC == 4) {
        u8 record, item;
        s32 selected;
        if (D_8021B2E4 < D_8021B309) {
            record = D_8021B2E0;
            selected = D_8021B2E4;
        } else {
            record = D_801F365B;
            selected = D_8021B2E4 - D_8021B309;
        }
        item = g_func_001957D0_source_records[record].field_0D[selected];
        if (item) {
            func_00054e24(item | 0x33000, 0x200, 0x98, 0x70, 0xA8, 0x80, 0x18, 0x64, 0x128, 0x8C);
            func_0015DF10(0x10);
            return D_8021B1FC;
        }
    } else if (func_0005526c(0x300)) {
        return D_8021B1FC;
    }
    switch (D_8021B1FC) {
    case 0: {
        s32 *start, *cursor;
        s32 n = 0;
        func_00194F1C();
        start = D_8021B324;
        for (cursor = start; *cursor >= 0; ++cursor) ++n;
        D_8021B314 = resource_alloc(n + 1);
        for (n = 0; *D_8021B324 >= 0; ++n) {
            D_8021B314[n] = ((u8 *)D_8021B324)[3];
            ++D_8021B324;
        }
        resource_free(start);
        D_8021B314[n] = 0xFF;
        D_8021B31E = n - 1;
        D_8021B318 = D_8021B31A = 0;
        if (D_8021B31E >= 3) D_8021B31C = 3;
        else D_8021B31C = n;
        *(Panel **)(u32)&D_8021B2D8 = func_00051eb0(0, 0, func_00192B50, 0x120, 0x16, 0x128, 0x1E, 0x52, 0x16, 0x128, 0x52);
        D_8021B2D8->field22 = 1;
        D_8021B2D8->flags |= 8;
        D_8021B2DC = 0;
        D_8021B2E0 = D_8021B314[0];
        D_8021B2D0 = 0;
        D_8021B1FC = 1;
        break;
    }
    case 1:
        if (D_8021B2D0 == 0) {
            D_8021B2D4 = func_00051eb0(0x400, 0, func_001942F0, 0x9C, 0xAB, 0xA4, 0xB3, 0x64, 0x5B, 0xDC, 0xB3);
            D_80210219 = 0x21;
            D_8021B2E8 = -1;
            D_8021B309 = 0xFF;
            D_8021B2D1 = 0;
            D_8021B2E4 = 0;
            D_8021B1FC = 2;
        } else if (D_8021B2D0 >= 9) {
            D_8021B1FC = 2;
        }
        ++D_8021B2D0;
        break;
    case 2:
        if (*D_800C4BDC & D_801F0CA0[0]) {
            func_00052284(D_8021B2D4);
            D_8021B2D0 = 0;
            D_8021B1FC = 3;
            D_80210219 = (D_80210219 & 0xF0) | 2;
            func_0015DF10(6);
        } else if (*D_800C4BDC & D_801F0CA0[1]) {
            D_8021B2D0 = 0;
            D_8021B1FC = 7;
            func_0015DF10(1);
        } else {
            func_0015EF40((struct ShopCategoryRow *)&D_8021B318);
        }
        D_8021B2E0 = D_8021B314[D_8021B318];
        break;
    case 3:
        *(Panel **)(u32)&D_8021B2D4 = func_00051eb0(0, 0, func_00192B50, 0x18, 0xD6, 0x20, 0xDE, 0x18, 0xA2, 0xEE, 0xDE);
        D_8021B2D4->field22 = 0;
        D_8021B2D4->flags |= 8;
        D_8021B2DC = func_00051f74(0, 0, func_001936F4, 0x14, 0xA, 0x12C, 0xE6);
        D_8021B2DC->flags |= 3;
        D_8021B309 = func_0014F300(D_8021B2E0);
        func_00194C50(0, 0);
        D_8021B308 = 0xFF;
        D_8021B300[0] = 0;
        D_8021B1FC = 6;
        D_8021B2F0 = 90.0f;
        D_8021B2F4 = (D_8021B318 - D_8021B31A) * 15 + 125;
        break;
    case 4:
        if (D_8021B2E4 < D_8021B309) {
            previous = slot = D_8021B2E4;
            side = 0;
            count = (u16)func_0014F300(D_8021B2E0);
            other_count = (u16)func_0014F300(D_801F365B);
            previous_side = 0;
        } else {
            previous = slot = D_8021B2E4 - D_8021B309;
            side = 1;
            count = (u16)func_0014F300(D_801F365B);
            other_count = (u16)func_0014F300(D_8021B2E0);
            previous_side = 1;
        }
        if (*D_800C4C4C & 0x800) {
            if (slot >= 6) slot -= 4;
            else if (slot >= 3) slot -= 3;
            else {
                if (side) {
                    side = 0;
                    slot = bottom_slot(slot, other_count);
                    goto limit_selected;
                } else {
                    side = 1;
                    slot = bottom_slot(slot, other_count);
                    goto limit_other;
                }
            }
        } else if (*D_800C4C4C & 0x400) {
            if (slot < 3) {
                if (count >= 4) { slot = slot + 3 < count ? slot + 3 : count - 1; }
                else { side ^= 1; goto limit_other; }
            } else if (slot < 7) {
                if (count >= 8) { slot = slot + 4 < count ? slot + 4 : count - 1; }
                else {
                    side ^= 1;
                    slot = slot == 6 ? 2 : slot % 3;
                    goto limit_other;
                }
            } else {
                side ^= 1;
                slot = (slot - 1) % 3;
                limit_selected:
                if (other_count - 1 < slot) slot = other_count - 1;
                goto compare_slots;
                limit_other:
                if (other_count - 1 < slot) slot = other_count - 1;
            }
        } else if (*D_800C4C4C & 0x200) {
            if (slot < 3) slot -= slot > 0;
            else if (slot < 7) slot -= slot >= 4;
            else slot -= slot >= 8;
        } else if ((*D_800C4C4C & 0x100) && slot < count - 1) {
            if (slot < 3) slot += slot < 2;
            else if (slot < 7) slot += slot < 6;
            else slot += slot < 9;
        }
        compare_slots:
        if ((slot != previous) | (side != previous_side)) {
            if (side != previous_side) {
                func_00194C50(D_8021B2E4, slot + side * D_8021B309);
                D_8021B300[0] = 0;
                D_8021B1FC = 6;
                D_8021B2D1 = slot + side * D_8021B309;
                func_0015DF10(2);
            } else {
                func_00194C50(D_8021B2E4, slot + side * D_8021B309);
                D_8021B308 = 0;
                D_8021B2E4 = slot + side * D_8021B309;
                func_0015DF10(2);
            }
        } else {
            D_8021B308 = D_8021B308 < 3 ? D_8021B308 + 1 : 3;
            if (*D_800C4BDC & D_801F0CA0[0]) {
                if (D_8021B2E8 >= 0) {
                    func_00194624(&transfer[0], &transfer[1]);
                    if (!transfer[0] && !transfer[1]) {
                        func_00194C50(D_8021B2E4, D_8021B2E4);
                        func_0015DF10(9);
                        break;
                    }
                    if (D_8021B2E8 < D_8021B309 ? D_8021B2E4 < D_8021B309 : D_8021B2E4 >= D_8021B309) {
                        func_00194BA8();
                    } else {
                        if (transfer[0]) {
                            if (transfer[1]) D_8021B300[0] = D_8021B304 = 0;
                            else { D_8021B300[0] = 0; D_8021B304 = -1; }
                        } else { D_8021B300[0] = -1; D_8021B304 = 0; }
                        D_8021B1FC = 5;
                    }
                } else {
                    D_8021B2E8 = D_8021B2E4;
                    func_00194C50(D_8021B2E4, D_8021B2E4);
                    D_8021B308 = 0;
                }
                func_0015DF10(6);
            } else if (*D_800C4BDC & D_801F0CA0[1]) {
                if (D_8021B2E8 >= 0) {
                    D_8021B2E4 = D_8021B2E8;
                    D_8021B2E8 = -1;
                    func_00194C50(D_8021B2E4, D_8021B2E4);
                } else {
                    func_00052284(D_8021B2D4);
                    func_00052284(D_8021B2DC);
                    D_8021B2DC = 0;
                    D_8021B1FC = 1;
                    D_8021B2D0 = 0;
                    D_80210219 = (D_80210219 & 15) | 16;
                }
                func_0015DF10(1);
            }
        }
        break;
    case 5:
        if (D_8021B300[0] >= 0 && D_8021B304 >= 0) {
            if (D_8021B300[0] < 32) {
                ++D_8021B300[0];
                ++D_8021B304;
                break;
            }
        } else if (D_8021B300[0] >= 0) {
            if (D_8021B300[0] < 32) { ++D_8021B300[0]; break; }
        } else if (D_8021B304 < 32) { ++D_8021B304; break; }
        func_00194AC0();
        D_8021B1FC = 4;
        break;
    case 6:
        if (D_8021B300[0] < 8) ++D_8021B300[0];
        else {
            D_8021B308 = 3;
            D_8021B1FC = 4;
            D_8021B2E4 = D_8021B2D1;
        }
        break;
    case 7:
        if (!D_8021B2D0) {
            func_00052284(D_8021B2D4);
            func_00052284(D_8021B2D8);
            if (D_8021B2DC) func_000521fc(D_8021B2DC);
        } else if (D_8021B2D0 >= 9) {
            func_00194F6C();
            resource_free(D_8021B314);
            D_8021B1FC = 0;
        }
        ++D_8021B2D0;
        break;
    }
    return D_8021B1FC;
}
