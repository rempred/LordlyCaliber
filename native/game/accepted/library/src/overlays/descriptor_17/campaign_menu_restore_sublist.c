/*
 * Restore the campaign submenu and its help text from the saved selection.
 * Fit panel 0x401 to the widest label and show up to six rows. Restore
 * only the main help text if the submenu was closed.
 */
#include "game/ovl_17_menus.h"
typedef struct { s32 used; u8 b[0x58]; } ScriptRes;

extern u16 D_8019C904;
extern s8 D_8019C90C;
extern u8 *D_8019C910;
extern s16 D_8019C924;
extern volatile s8 D_8019C8FC;
extern s8 D_8019C8FD;
extern volatile u8 D_801936B2;
extern u8 D_801936B4;
extern volatile u8 D_801936B5, D_801936B6;
extern MenuItems D_8019C2C4[];
extern s32 *D_8019C374[];
extern s32 D_8019C2E4[];
extern u8 *D_8019C8E0;

void bzero(void *destination, unsigned int bytes);
u16 func_0004f3c8(s8 *text);
ScriptRes *func_001BF274(u32 id);
void func_001BF540(u8 *record, s32 text);

static inline void set_item_text(s32 item)
{
    u8 *text = D_8019C8E0 + ((s32 *)D_8019C8E0)[item];
    func_001BF540((u8 *)func_001BF274(0), (s32)text);
}

static inline s32 widest_item(void)
{
    s32 i;
    s32 max_width = 0;
    for (i = 0; i < D_8019C8F0.count; i++) {
        u16 width = func_0004f3c8((s8 *)D_8019C8E0 + ((s32 *)D_8019C8E0)[D_8019C8F0.items[i]]);
        if (max_width < width) {
            max_width = width;
        }
    }
    return max_width;
}

void func_0006b11c(void)
{
    s32 item_index;
    s8 selected, first;
    u8 mode;
    s8 choice;
    D_8019C924 = -1;
    if (D_801936B4 != 0) {
        u8 menu_index = D_801936B2;
        s32 count = D_8019C2C4[menu_index].count;
        s32 visible = count > 6 ? 6 : count;
        s32 *items = D_8019C2C4[menu_index].items;
        s16 x = D_8019C900.list.panel->field2C;
        s32 origin = D_8019C900.list.panel->field30;
        s32 offset = D_8019C90C * 20 + 8;
        s16 y = origin + offset;
        s16 left = x + 20;
        s16 top = y - 4;
        s16 right = x + 30;
        s16 bottom = y;
        s16 list_top = y + 8;
        s16 list_bottom;
        s32 list_right;
        s32 max_width;
        bzero(&D_8019C8F0, sizeof(MenuList));
        D_8019C8F0.items = items;
        D_8019C8F0.count = count;
        D_8019C8F0.visible = visible;
        max_width = widest_item();
        list_right = (s16)(max_width + 106);
        list_bottom = list_top + visible * 20 + 4;
        if (list_bottom > 164) {
            list_top += 164 - list_bottom;
            list_bottom = list_top + visible * 20 + 4;
        }
        (D_8019C8F0.panel = panel_create(0x401, 8, func_00069900, 76, list_top, list_right, list_bottom))->field4C = left;
        ((volatile Panel *)D_8019C8F0.panel)->field50 = top;
        ((volatile Panel *)D_8019C8F0.panel)->field54 = right;
        ((volatile Panel *)D_8019C8F0.panel)->field58 = bottom;
        selected = D_801936B5;
        first = D_801936B6;
        mode = D_801936B2;
        D_8019C8FC = selected;
        D_8019C8FD = first;
        choice = D_8019C8FC;
        if (D_8019C924 != choice) {
            set_item_text(D_8019C374[mode][choice]);
            D_8019C924 = D_8019C8FC;
        }
        D_8019C904 = (D_8019C904 | 1) & ~2;
    } else {
        item_index = D_8019C910[D_8019C90C];
        if (item_index != -1) {
            set_item_text(D_8019C2E4[item_index]);
            D_8019C924 = item_index;
        }
    }
}
