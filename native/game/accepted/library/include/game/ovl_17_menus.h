#ifndef OB64_GAME_OVL_17_MENUS_H
#define OB64_GAME_OVL_17_MENUS_H

#include "game/panel_constructor.h"

typedef struct {
    Panel *panel;
    u16 flags, count;
    s32 *items;
    s8 selected, first, visible;
    u8 pad;
} MenuList;

typedef struct {
    MenuList list;
    u8 *choices;
    s16 fade;
    u8 pad16[2];
} MainMenu;

typedef struct {
    s32 *items;
    s32 count;
} MenuItems;

extern MenuList D_8019C8F0;
extern MainMenu D_8019C900;

void func_00069900(Panel *panel, s32 index);
s32 func_0006a258(void);
void func_0006a628(Panel *panel, s32 index);
s32 func_0006ae20(s32 no_cancel);
void func_0006af64(void);
void func_0006b11c(void);
void func_0006b488(void);

#endif
