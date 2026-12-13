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

void stage_map_init_command_menu(s32 slot);
void stage_map_update_command_menu(s32 slot);
void stage_map_finish_command_menu_draw(s32 slot);
void stage_map_draw_command_menu(Panel *panel, s32 slot);
u8 stage_map_count_command_group_entries(MenuEntry *rows, u8 group);
u8 stage_map_get_command_group_selection(MenuEntry *rows, u8 group);

#endif
