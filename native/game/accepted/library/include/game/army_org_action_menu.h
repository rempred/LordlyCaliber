#ifndef OB64_GAME_ARMY_ORG_ACTION_MENU_H
#define OB64_GAME_ARMY_ORG_ACTION_MENU_H

#include "game/army_org.h"
#include "game/army_org_list_cursor.h"

/* Menu view of the shared organization workspace. The strategy list uses
 * the same cursor as the stock list. Squads 30 and 31 are the edit copies. */
typedef struct ArmyOrgActionMenu {
    u8 pad_000[0x78 - 0x0];
    s32 roster_page;
    u8 pad_07C[0x97 - 0x7C];
    u8 field_097;
    u8 pad_098[0x99 - 0x98];
    u8 field_099;
    u8 field_09A;
    u8 field_09B;
    u8 field_09C;
    u8 pad_09D[0x9E - 0x9D];
    u8 field_09E;
    u8 pad_09F[0xA0 - 0x9F];
    u8 field_0A0;
    u8 pad_0A1[0xA2 - 0xA1];
    u8 field_0A2;
    u8 pad_0A3[0xA4 - 0xA3];
    u16 menu_flags;
    u8 pad_0A6[0x120 - 0xA6];
    u16 field_120;
    s16 menu_phase;
    u8 pad_124[0x128 - 0x124];
    void (*on_select)(void);
    u8 pad_12C[0x130 - 0x12C];
    u16 selection_flags;
    u8 pad_132[0x136 - 0x132];
    u16 field_136;
    u8 pad_138[0x13A - 0x138];
    u16 field_13A;
    u8 pad_13C[0x14D - 0x13C];
    u8 field_14D;
    u8 pad_14E[0x182 - 0x14E];
    u16 field_182;
    u16 field_184;
    s16 list_position;
    u8 pad_188[0x18A - 0x188];
    u16 selected_member;
    u16 selected_squad;
    u16 selected_legion;
    u16 saved_squad;
    u16 first_squad;
    u16 second_squad;
    u16 saved_member;
    u16 legion_slot;
    u16 formation_slot;
    u16 saved_slot;
    u8 pad_19E[0x1B0 - 0x19E];
    u8 first_matrix[64];
    u8 second_matrix[64];
    u8 pad_230[0x5F0 - 0x230];
    float field_5F0;
    float field_5F4;
    u8 pad_5F8[0x609 - 0x5F8];
    u8 field_609;
    u8 pad_60A[0x60B - 0x60A];
    u8 field_60B;
    u8 pad_60C[0x610 - 0x60C];
    u8 preview[0x10A9 - 0x610];
    u8 field_10A9;
    u8 pad_10AA[0x10AC - 0x10AA];
    s32 field_10AC;
    u8 pad_10B0[0x10B8 - 0x10B0];
    u8 field_10B8;
    u8 field_10B9;
    u8 pad_10BA[0x10BC - 0x10BA];
    s32 field_10BC;
    u8 pad_10C0[0x10C4 - 0x10C0];
    u16 field_10C4;
    u16 field_10C6;
    u8 pad_10C8[0x117C - 0x10C8];
    ArmyOrgSquad squads[ARMY_ORG_SQUAD_CAPACITY];
    u8 pad_1872[0x1A2A - 0x1872];
    u8 member_slots[4];
    u8 pad_1A2E[0x1BD0 - 0x1A2E];
    s32 stack_index;
    u8 pad_1BD4[0x1BDA - 0x1BD4];
    ArmyOrgListCursor stock;
    u8 pad_1BE2[0x1BE4 - 0x1BE2];
    ArmyOrgListCursor pack;
    u8 pad_1BEC[0x1E22 - 0x1BEC];
    u8 field_1E22;
} ArmyOrgActionMenu;

typedef char ArmyOrgActionMenu_phase_offset[(ARMY_ORG_OFFSETOF(ArmyOrgActionMenu, menu_phase) == 0x122) ? 1 : -1];
typedef char ArmyOrgActionMenu_squads_offset[(ARMY_ORG_OFFSETOF(ArmyOrgActionMenu, squads) == 0x117C) ? 1 : -1];
typedef char ArmyOrgActionMenu_stock_offset[(ARMY_ORG_OFFSETOF(ArmyOrgActionMenu, stock) == 0x1BDA) ? 1 : -1];
typedef char ArmyOrgActionMenu_pack_offset[(ARMY_ORG_OFFSETOF(ArmyOrgActionMenu, pack) == 0x1BE4) ? 1 : -1];

#define ARMY_ORG_ACTION_MENU ((ArmyOrgActionMenu *)g_army_org_workspace)

#endif
