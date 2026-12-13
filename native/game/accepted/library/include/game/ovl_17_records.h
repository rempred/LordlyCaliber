#ifndef OB64_GAME_OVL_17_RECORDS_H
#define OB64_GAME_OVL_17_RECORDS_H

#include "common/types.h"

typedef struct {
    u8 b[0x40];
} Rec699;

typedef struct {
    u8 member;
    u8 position;
} MemberPlacement;

void campaign_menu_load_resources(void);
void campaign_menu_reset_army_and_campaign_data(void);
void campaign_menu_init_equipment_inventory(u8 *source, s32 count);
void campaign_menu_init_squads(MemberPlacement (*placements)[5], s32 count);
Rec699 *campaign_menu_draw_textured_quad(Rec699 *matrix);
void campaign_menu_build_nine_squad_army(void);
void campaign_menu_build_five_squad_army(void);
void func_0006df34(void);

#endif
