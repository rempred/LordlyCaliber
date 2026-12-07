#ifndef OB64_GAME_OVL09_MENU_H
#define OB64_GAME_OVL09_MENU_H

#include "game/panel_constructor.h"

typedef struct {
    s32 end, field04, group, next, previous, flag;
    u8 pad18[10];
    u16 key;
} MenuEntry;
typedef struct {
    u8 prefix[0x5C];
    Panel *panel;
    MenuEntry *entries;
    u8 current, last, group, count, position, previous, saved[5], parent, step, pad71;
    s16 transition, opacity;
    u8 reverse, phase, returning;
} MenuState;
extern MenuState *D_80213670;

void func_00155380(s32 slot);
void func_0015550C(s32 slot);
void func_00155CA4(s32 slot);
void func_00155DAC(Panel *panel, s32 slot);
u8 func_00155D14(MenuEntry *rows, u8 group);
u8 func_00155D58(MenuEntry *rows, u8 group);

#endif
