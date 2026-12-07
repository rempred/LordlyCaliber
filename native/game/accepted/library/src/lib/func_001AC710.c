#include "game/scenario_1a9290.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"
#include "game/scenario_item_views.h"

extern u8 D_80214F50, D_8021E3C3;
extern u8 D_8021DF68[], D_8021DF78[];
extern void *D_80213108[], *D_8021311C[], *D_80213130[];
extern u16 D_8021E370[], D_8021E372[];
extern s32 D_8021E3B4, D_8021E3B8;
extern void func_000523b4(s32 alpha);
extern u8 func_00045400(s32 item), func_00045440(s32 item);
extern void func_0004ef34(void *text, s32 x, s32 y);
extern s32 func_0005148c(void *text);
extern void func_001551C0(s32 alpha);
extern void func_001AD0E4(u16 item, s32 x, s32 y);

#define PANEL_LEVEL(p) (*(s16 *)((u8 *)(p) + 0x1A))
#define PANEL_STEP(p) (*(s16 *)((u8 *)(p) + 0x1C))
#define SLOT_ALPHA(panel, slot) (((s16 *)&(panel)->field18)[slot])

void func_001AC710(Panel *panel, s32 slot)
{
    s32 x = panel->field2C;
    s32 y = panel->field30;
    PanelContent *content = panel->content;
    u16 item;
    u8 state;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (!(D_80214F50 & 0xF0)) func_000523b4(SLOT_ALPHA(panel, slot));
    item = (u16)content->key;
    if (item) {
        func_0004ef34(D_80213108[func_00045400(item)], x + 4, y + 4);
        func_0004ef34(D_8021311C[func_00045400(item)], x + 32, y + 17);
        func_0004ef34(D_80213130[func_00045440(item)], x + 32, y + 47);
    } else {
        s32 center = func_0005148c(D_8021DF68) / 2 - 52;
        func_0004ef34(D_8021DF68, x - center, y + 4);
        func_0004ef34(D_80213130[0], x + 32, y + 17);
    }
    func_0004ef34(D_8021DF78, x + 4, y + 34);

    state = D_80214F50;
    if (state) {
        switch (state & 15) {
        case 1:
            D_8021E372[0] = 8;
            PANEL_LEVEL(panel) = 0;
            PANEL_STEP(panel) = 32;
            D_8021E370[0] = 8;
            D_80214F50 = 0x13;
            break;
        case 2:
            D_8021E372[0] = 14;
            PANEL_LEVEL(panel) = 255;
            PANEL_STEP(panel) = 32;
            D_8021E370[0] = 8;
            D_80214F50 = 0x14;
            break;
        case 3:
            if (D_8021E370[0] < 4U) {
                if (D_8021E372[0])
                    PANEL_LEVEL(panel) = PANEL_LEVEL(panel) + PANEL_STEP(panel) < 256
                        ? (u16)PANEL_LEVEL(panel) + (u16)PANEL_STEP(panel) : 255;
                else D_80214F50 = 0xFF;
                D_8021E372[0]--;
            }
            if (D_8021E370[0]) D_8021E370[0]--;
            break;
        case 4:
            if (D_8021E370[0] < 4U) {
                if (D_8021E372[0])
                    PANEL_LEVEL(panel) = PANEL_LEVEL(panel) - PANEL_STEP(panel) >= 0
                        ? (u16)PANEL_LEVEL(panel) - (u16)PANEL_STEP(panel) : 0;
                else D_80214F50 = 0;
                D_8021E372[0]--;
            }
            if (D_8021E370[0]) D_8021E370[0]--;
            break;
        case 0: PANEL_LEVEL(panel) = 0; break;
        case 15: PANEL_LEVEL(panel) = 255; break;
        }
        func_001551C0(D_80214F50 == 15 ? SLOT_ALPHA(panel, slot) : PANEL_LEVEL(panel));
        if (D_8021E3C3 == 0 && D_8021E3B8 == D_801971F2[D_8021E3B4].positions[D_8021E3AA.field00]) {
            func_001AD0E4(item, x, y);
        }
    }
}
