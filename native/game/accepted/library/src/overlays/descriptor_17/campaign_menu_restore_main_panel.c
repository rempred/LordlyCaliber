/*
 * Rebuild the campaign text panel and main list when returning to the menu.
 * Choose four or five rows and restore the cursor from D_801936B3.
 */
#include "common/bcopy.h"
#include "game/ovl_17_menus.h"
extern s32 D_8019C8E4;
extern u8 D_801936B2;
extern u8 D_801936B3;
extern u8 D_801936B4;
extern u8 D_8019C240[];
extern s32 D_8019C210[];
extern u8 D_8019C220[];
extern s32 D_8019C224[];
extern u8 D_8019C238[];
u8 *func_001C1158(s32 a, u8 *b, s32 c, s16 d, s16 e, s16 f, s16 g, s16 h, s16 i, s16 j, s16 k);
void func_001C0FC8(u8 *w, s32 a, s32 b, s32 c);
void func_001C1024(u32, s32 b);
void func_0006af64(void) {
    u8 mode = D_801936B2;
    u8 *w;
    if (mode == 3) {
        D_8019C8E4 = 1;
    }
    if (D_801936B4 != 0) {
        if (mode == 2) {
            D_8019C8E4 = 1;
        }
    }
    w = func_001C1158(0, D_8019C240, 0xA2, 0x1B, 0xAA, 0x125, 0xDE, 0x1B, 0xAA, 0x125, 0xDE);
    func_001C0FC8(w, 0xA3, 0, 1);
    w[0x23] = 3;
    (*(s16 *)((u8 *)(w) + (0x14))) = 4;
    (*(s16 *)((u8 *)(w) + (0x46))) = 4;
    (*(s16 *)((u8 *)(w) + (0x20))) = 0x30;
    func_001C1024(0, 5);
    bzero(&D_8019C900, sizeof(MainMenu));
    if (D_8019C8E4) {
        D_8019C900.list.count = 5;
        D_8019C900.list.items = D_8019C224;
        D_8019C900.choices = D_8019C238;
    } else {
        D_8019C900.list.items = D_8019C210;
        D_8019C900.list.count = 4;
        D_8019C900.choices = D_8019C220;
    }
    D_8019C900.list.panel =
        panel_create(0x400, 8, func_0006a628, 0x20, 0x14, 0xA8, D_8019C900.list.count * 20 + 0x18);
    D_8019C900.list.selected = D_801936B3;
}
