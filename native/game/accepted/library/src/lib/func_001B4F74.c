#include "game/ovl09_draw.h"
#include "game/scenario_1b_scene.h"
#include "game/scenario_1b_resources.h"
#include "game/scenario_loader_draw.h"
#include "game/indexed_record_lookup.h"

extern u8 D_8021C9B0, D_8021C9DD, D_8021C9DE;
extern s32 D_8021C9D8;

extern u8 *D_801F3614;

extern u8 D_80213648[], D_80211558[], D_8021C6E0[];
extern u16 D_8021C740;
extern s8 *equipment_get_name(s32);
void func_0015239C(u32);

#define PAIR COMBAT_DRAW_PAIR
#define SYNC() PAIR(0xE7000000, 0)
#define TEX(image, fmt, flags, block, tile, wrap, extent) \
    { \
        PAIR(fmt, (u32)(image)); \
        PAIR((fmt) == 0xFD100000 ? 0xF5100000 : 0xF5500000, flags); \
        PAIR(0xE6000000, 0); \
        PAIR(0xF3000000, block); \
        SYNC(); \
        PAIR(tile, wrap); \
        PAIR(0xF2000000, extent); \
    }
void func_001B4F74(Panel *panel, s32 page)
{
    s32 x, y, i;
    s16 alpha;
    u16 *selection = &D_8021C740;
    if (!PANEL_ALPHA(panel, page))
        return;
    x = panel->field2C;
    y = panel->field30;
    SYNC();
    func_000523b4(PANEL_ALPHA(panel, page));
    PAIR(0xE3001001, 0);
    for (i = 0; i < 3; i++) {
        TEX(D_8021C990_resources.address[1] + i * 0xC98, 0xFD100000, 0x07014070, 0x0764B043, 0xF5103E00,
            0x14070, 0x1EC030);
        func_00151F40(x + 11, y + i * 13, 0x6D);
        SYNC();
    }
    TEX(D_8021C990_resources.address[2], 0xFD100000, 0x07000000, 0x0731F067, 0xF5102800, 0, 0x13C024);
    func_00151F40(x + 92, y + 20, 0x6E);
    SYNC();
    TEX(D_8021C990_resources.address[0], 0xFD100000, 0x07000000, 0x072A7079, 0xF5102200, 0, 0x10C024);
    func_00151F40(x + 11, y + 48, 0x6F);
    SYNC();
    PAIR(0xE3001001, 0x8000);
    func_001520E0(D_801F36C0 + 0x320, D_801F0B90 + 0x2828, 48, 32, 2);
    func_00151F40(x + 152, y + 49, 0x1A);
    SYNC();
    PAIR(0xE3001001, 0);
    TEX(D_8021C990_resources.address[4], 0xFD100000, 0x07000000, 0x0702F200, 0xF5100800, 0, 0x3C008);
    func_00151F40(x + 45, y + 33, 0x64);
    SYNC();
    for (i = 0; i < 16; i++) {
        func_00151F40((x + 53) + i * 8, y + 33, 0x65);
        SYNC();
    }
    func_00151F40((x + 53) + i * 8, y + 33, 0x66);
    SYNC();
    func_00151F40(x + 5, y + 61, 0x64);
    SYNC();
    for (i = 0; i < 21; i++) {
        func_00151F40((x + 13) + i * 8, y + 61, 0x65);
        SYNC();
    }
    func_00151F40((x + 13) + i * 8, y + 61, 0x66);
    SYNC();
    PAIR(0xDE000000, (u32)D_80213648);
    func_001520E0(D_80211558, D_8021C990_resources.buffer[0], 80, 17, 2);
    func_0015F260(x + 107, y + 21, D_8021C9DD, -2);
    func_0015F260(x + 104, y + 48, D_8021C9D8, -6);
    PAIR(0xE3001001, 0);
    TEX(D_8021C990_resources.address[3], 0xFD100000, 0x07000000, 0x0720709E, 0xF5101A00, 0, 0xCC024);
    func_00151F40(x + 11, y + 75, 0x70);
    SYNC();
    TEX(D_8021C990_resources.address[4], 0xFD100000, 0x07000000, 0x0702F200, 0xF5100800, 0, 0x3C008);
    func_00151F40(x + 5, y + 89, 0x64);
    SYNC();
    for (i = 0; i < 21; i++) {
        func_00151F40((x + 13) + i * 8, y + 89, 0x65);
        SYNC();
    }
    func_00151F40((x + 13) + i * 8, y + 89, 0x66);
    SYNC();
    PAIR(0xE3001001, 0x8000);
    {
        struct ItemSelection {
            u16 value;
        };
        struct ItemSelection *sel = (void *)&D_8021C740;
        if (sel->value & 0x8000) {
            TEX(D_8021C990_resources.buffer[1] + 0x200, 0xFD500000, 0x07000000, 0x0707F400, 0xF5480400,
                0, 0x3C03C);
            func_0015239C((u32)D_8021C990_resources.buffer[1]);
        } else {
            TEX(D_801F3614 + (sel->value * 256 + 0x100), 0xFD500000, 0x07000000, 0x0707F400, 0xF5480400,
                0, 0x3C03C);
            func_0015239C((u32)D_801F3614);
        }
    }
    func_00151F40(x + 74, y + 69, 0x1B);
    SYNC();
    func_0004ef34(*selection & 0x8000 ? equipment_get_name(*selection & 0x7FFF) : item_get_name(*selection),
                  x + 97, y + 70);
    func_001524F4(0, 0, 320, 240);
    PAIR(0xDE000000, (u32)D_8021C6E0);
    for (i = 4; i >= 0; i--) {
        if (i < D_8021C9DD) {
            if (!i) {
                alpha = 255;
            } else {
                s32 step = D_8021C9DE & 0x7F;
                if (step) {
                    alpha = 256 - (i - 1) * 64 - step * 8 + (4U - i) * 16;
                    if (alpha < 256)
                        goto alpha_ready;
                    alpha = 255;
                } else
                    alpha = (4U - i) * 16 + 256 - i * 64;
            }
        alpha_ready:
            if (D_8021C9B0 == 3 && PANEL_ALPHA(panel, page) < alpha)
                alpha = PANEL_ALPHA(panel, page);
            PAIR(0xFA000000, 0xFFFFFF00 | (u8)alpha);
            func_001B924C(D_8021CA08, D_8021CA10[i].list, D_8021CA10[i].slot, D_8021CA10[i].primary,
                          D_8021CA10[i].mirror, D_8021CA10[i].x, D_8021CA10[i].y);
        }
    }
    PAIR(0xFA000000, 0xFFFFFFFF);
    for (i = 0; i < 3; i++)
        if (D_8021CAB0[i].active)
            func_001B924C(D_8021CA08, D_8021CAB0[i].list, D_8021CAB0[i].slot, D_8021CAB0[i].primary,
                          D_8021CAB0[i].mirror, (s32)D_8021CAB0[i].x, (s32)D_8021CAB0[i].y);
}
