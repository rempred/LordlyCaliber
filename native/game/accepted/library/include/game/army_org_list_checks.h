#ifndef OB64_GAME_ARMY_ORG_LIST_CHECKS_H
#define OB64_GAME_ARMY_ORG_LIST_CHECKS_H

#include "common/types.h"

s32 army_org_check_squad_selection(u8 squad, u16 checks, u8 mode);
s32 army_org_check_member_selection(u8 member, u16 checks, u8 mode);
u16 army_org_update_selection_list_flags(u8 list, u16 checks, u8 mode);

#endif
