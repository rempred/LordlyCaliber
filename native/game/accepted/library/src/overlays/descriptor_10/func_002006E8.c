#include "game/battle_clash.h"
#include "game/battle_panel_draw.h"
#include "game/battle_scene.h"
#include "game/combat_draw_commands.h"
#include "game/image_1f_view.h"

extern void *D_801D0748[];
extern CombatDrawCommand D_801CEC98[];
extern s16 D_801D0760;
extern const double D_801D02C0;

void *func_001F0A9C(s32);
s32 func_00201E08(s32, s32, s32);
u32 func_00201E9C(s32, u32);
void func_001F913C(Size1F *, s32, s32);
s32 func_0020BF6C(void);
void func_00209F74(s32, s32, s32, s32, s32);

#define PAIR COMBAT_DRAW_PAIR
#define COUNTDOWN ((u32 *)g_battle_scene_context->field_01B4)
#define PAL(image) ((u8 *)(image) + (func_00201E08((image)->unk0[3], (image)->w, (image)->h) + 8))
#define LOAD_PAL(address, count) { \
    PAIR(0xFD100000, (u32)(address)); \
    PAIR(0xE8000000, 0); PAIR(0xF5000100, 0x07000000); \
    PAIR(0xE6000000, 0); PAIR(0xF0000000, count); PAIR(0xE7000000, 0); \
}

void func_002006E8(s32 left, s32 top, s32 panel_x, s32 panel_y)
{
    Size1F *image;
    s32 length;
    u32 ticks, alpha;

    PAIR(0xDE000000, (u32)D_801CEC98);
    PAIR(0xE3001001, 0x8000);
    image = D_801D0748[0];
    LOAD_PAL(PAL(image), 0x073FC000);
    func_001F913C(D_801D0748[0], panel_x, panel_y);
    image = D_801D0748[1];
    LOAD_PAL(PAL(image), 0x073FC000);
    func_001F913C(D_801D0748[1], left, top);
    image = D_801D0748[2];
    LOAD_PAL(PAL(image), 0x073FC000);

    PAIR(0xFD480000 | ((func_00201E9C(image->unk0[3], image->w) - 1) & 0xFFF), (u32)(image + 1));
    PAIR(0xF5480800, 0x07000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF4000000, 0x0706400C);
    PAIR(0xE7000000, 0);
    PAIR(0xF5480800, 0);
    PAIR(0xF2000000, 0x0006400C);

    length = (u32)g_battle_scene_context->field_01B0 < 3 ? (s32)(g_battle_scene_context->field_01AC * D_801D02C0) : 52;
    PAIR(0xE7000000, 0);
    PAIR(0xE4000000 | COMBAT_DRAW_FIELD((panel_x + 8) * 4 + length * 2, 12, 12) |
                       COMBAT_DRAW_FIELD((panel_y + 25) * 4, 0, 12),
         COMBAT_DRAW_FIELD((panel_x + 8) * 4, 12, 12) | COMBAT_DRAW_FIELD((panel_y + 21) * 4, 0, 12));
    PAIR(0xE1000000, 0);
    PAIR(0xF1000000, 0x04000400);
    PAIR(0xE7000000, 0);

    if (func_0020BF6C()) {
        if ((u32)g_battle_scene_context->field_01B0 != 0) {
            if (COUNTDOWN[0] & 2)
                func_001F8DDC(image, 39, 5, 13, 13, panel_x + 1, panel_y + 8);
            else
                func_001F8DDC(image, 39, 20, 13, 13, panel_x + 1, panel_y + 8);
        } else {
            func_001F8DDC(image, 39, 35, 13, 13, panel_x + 1, panel_y + 8);
        }
    } else if ((u32)g_battle_scene_context->field_01B0 != 0) {
        if (COUNTDOWN[0] & 2)
            func_001F8DDC(image, 0, 5, 13, 13, panel_x + 1, panel_y + 8);
        else
            func_001F8DDC(image, 0, 20, 13, 13, panel_x + 1, panel_y + 8);
    }
    if ((u32)g_battle_scene_context->field_01B0 >= 2) {
        if (COUNTDOWN[1] & 2)
            func_001F8DDC(image, 13, 5, 13, 13, panel_x + 14, panel_y + 8);
        else
            func_001F8DDC(image, 13, 20, 13, 13, panel_x + 14, panel_y + 8);
    }
    if ((u32)g_battle_scene_context->field_01B0 >= 3) {
        if (COUNTDOWN[2] & 2)
            func_001F8DDC(image, 26, 5, 13, 13, panel_x + 27, panel_y + 8);
        else
            func_001F8DDC(image, 26, 20, 13, 13, panel_x + 27, panel_y + 8);
    }

    image = D_801D0748[3];
    LOAD_PAL(PAL(image), 0x073FC000);
    func_001F8DDC(image, 0, 0, 15, 15, panel_x + 108, panel_y + 5);
    func_00209F74(panel_x + 38, panel_y + 20, left, top + 16, D_801D0760);
    image = func_001F0A9C(0x3A3936);
    ticks = (u32)g_battle_scene_context->field_6080;
    if (ticks % 24 < 8) alpha = (ticks % 8) * 255 / 8;
    else if (ticks % 24 < 16) alpha = 255;
    else alpha = (8 - ticks % 8) * 255 / 8;

    PAIR(0xE7000000, 0);
    PAIR(0xFC119623, 0xFF2FFFFF);
    PAIR(0xE200001C, 0x00504240);
    LOAD_PAL(PAL(image), 0x0703C000);
    if (g_battle_scene_context->field_608C) {
        PAIR(0xFA000000, 0xFFFFFFFF);
        if (g_battle_scene_context->field_608B == 0)
            func_001F8DDC(image, 0, 8, image->w, 8, (320 - image->w) / 2, 220 - left);
        else if (g_battle_scene_context->field_608B == 1)
            func_001F8DDC(image, 0, 16, image->w, 8, (320 - image->w) / 2, 220 - left);
    }
    if (g_battle_clash_descriptor.flags & 0x20) {
        PAIR(0xFA000000, 0xFFFFFF00 | alpha);
        func_001F8DDC(image, 0, 0, image->w, 8, (320 - image->w) / 2, 230 - left);
    }
}
