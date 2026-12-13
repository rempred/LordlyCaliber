#ifndef OB64_GAME_SCENARIO_18F100_SLOTS_H
#define OB64_GAME_SCENARIO_18F100_SLOTS_H
#include "common/types.h"

u8 scenario_update_site_item_exchange(void);
void scenario_item_exchange_read_pair(u8 *first, u8 *second);
void scenario_item_exchange_swap_between_squads(void);
void scenario_item_exchange_swap_within_squad(void);
void scenario_item_exchange_set_slot_endpoints(s32 first, s32 second);

#endif
