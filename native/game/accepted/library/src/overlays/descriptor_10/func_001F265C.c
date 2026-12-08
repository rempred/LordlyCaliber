#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"
#include "game/image_1f_view.h"

typedef struct {
    signed char *name;
    u8 kind, element, effect1[4], effect2[4];
} AttackData;
extern AttackData g_attack_table[];
extern CombatDrawCommand D_80186BD0[];
extern u8 *D_801D0830;
int func_0002C9E0(const char *, const char *);
u8 attack_get_effective_element(int, int, int, int, u16);
int func_00201B18(u32);
u8 *func_001F0C24(u32);
void *func_001F0A9C(int);
u32 func_00201E9C(int, u32);
void func_001F913C(Size1F *, int, int);

#define FIELD_X(x) COMBAT_DRAW_FIELD((x) * 4, 12, 12)
#define FIELD_Y(y) COMBAT_DRAW_FIELD((y) * 4, 0, 12)

void func_001F265C(Panel *panel, int slot)
{
    int x = panel->field2C, y = panel->field30;
    int attack;
    u8 palette;
    Size1F *frame;
    for (attack = 1; attack < 159; attack++) {
        if (func_0002C9E0((const char *)g_attack_table[attack].name,
                          (const char *)panel->content->rows[0]) == 0) break;
    }
    palette = attack < 159 ? attack_get_effective_element((u8)attack, 0, 0, 0, 0) : 8;
    do {
        /* This switch scope preserves KMC's allocation of the palette and attack index. */
        switch (palette) {
        case 0: case 1: case 2: case 3:
        case 4: case 5: case 6: case 7:
            break;
        case 11: palette = 3; break;
        case 12: palette = 4; break;
        case 9: case 13: palette = 1; break;
        case 10: case 14: palette = 2; break;
        default: palette = 8; break;
        }
    } while (0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80186BD0);
    frame = func_001F0A9C(0x3950C4);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xE2001E01, 0);
    func_001F8DDC(frame, 0, 0, 7, frame->h, x - 7, y - 4);
    func_001F8DDC(frame, 17, 0, 8, frame->h, x + 90, y - 4);
    COMBAT_DRAW_PAIR(0xFD180000 | ((func_00201E9C(frame->unk0[3], frame->w) - 1) & 0xFFF),
                     (u32)(frame + 1));
    COMBAT_DRAW_PAIR(0xF5180400, 0x07000030);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF4020000, 0x0703C000 | FIELD_Y(frame->h - 1));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5180400, 0x30);
    COMBAT_DRAW_PAIR(0xF2020000, 0x3C000 | FIELD_Y(frame->h - 1));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | FIELD_X(x + 90) | FIELD_Y((y - 4) + frame->h),
                     FIELD_X(x) | FIELD_Y(y - 4));
    COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
    COMBAT_DRAW_PAIR(0xE2001E01, 1);
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801D0830 + palette * 8));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001F913C((Size1F *)func_001F0C24(func_00201B18(attack)), x, y + 1);
}
