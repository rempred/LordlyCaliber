#ifndef OB64_GAME_SCENARIO_19C760_H
#define OB64_GAME_SCENARIO_19C760_H

#include "game/cutscene_panels.h"

u8 scenario_update_site_member_exchange(void *entries);
void scenario_member_exchange_draw_squad_comparison(Panel *panel, s32 page);
void scenario_member_exchange_draw_member_card(Panel *panel, s32 page);
void scenario_member_exchange_draw_partner_list(Panel *panel, s32 page);
void scenario_member_exchange_draw_digits(s32 x, s32 y, s32 value, s32 digits);
void func_001A0264(Panel *panel, s32 page);
s32 scenario_member_exchange_check_legion_soldiers(s32 unit_index, s32 other_index);
s32 scenario_member_exchange_has_neighbor_conflict(u8 slot, u8 mode);
void scenario_member_exchange_build_target_messages(void);
void scenario_member_exchange_apply_move(void);
s32 scenario_member_exchange_sum_directional_attack_power(u8 group_index, u8 direction);
void scenario_member_exchange_reduce_field_0c_for_new_members(void);
void scenario_member_exchange_build_partner_list(s32 site);

/* The resident loader calls this slab entry through its VRAM symbol. */
void func_8021B1B0(s32 site);

#endif
