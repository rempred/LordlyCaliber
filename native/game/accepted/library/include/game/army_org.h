#ifndef OB64_GAME_ARMY_ORG_H
#define OB64_GAME_ARMY_ORG_H

#include "common/types.h"

/* Unpacked army-organization workspace structures (allocated at g_army_org_workspace). */

typedef struct ArmyOrgSquad {
    u8 number;
    u8 flags;
    u8 legion;
    u8 leader;
    u8 members[9];
    u8 source;
    u8 reserved_0E[15];
    u8 field_1D;
    u8 field_1E;
    u8 field_1F;
    u8 item_count;
    u8 reserved_21;
    u16 items[10];
} ArmyOrgSquad;

typedef struct ArmyOrgLegion {
    u8 number;
    u8 flags;
    u8 squads[5];
    u8 field_07;
    u8 count;
    u8 capacity;
    u8 field_0A;
    u8 field_0B;
    u8 field_0C;
    u8 source;
} ArmyOrgLegion;

typedef struct ArmyOrgMember {
    u8 flags;
    u8 kind;
} ArmyOrgMember;

typedef struct ArmyOrgListEntry {
    u8 field_00;
    u8 value;
} ArmyOrgListEntry;

typedef struct ArmyOrgWorkspace {
    u8 reserved_000[0x2C0];
    s32 independent_squads;
    s32 squad_count;
    u8 reserved_2C8[0x5D4 - 0x2C8];
    s32 free_members;
    s32 member_count;
    s32 legion_count;
    u8 reserved_5E0[0x10D4 - 0x5E0];
    ArmyOrgLegion legions[12];
    ArmyOrgSquad squads[33];
    ArmyOrgMember members[256];
    u8 reserved_1A72[0x1BEE - 0x1A72];
    ArmyOrgListEntry list_entries[255];
    u8 list_count_1DEC;
    u8 field_1DED;
    u8 reserved_1DEE[2];
} ArmyOrgWorkspace;

#define ARMY_ORG_OFFSETOF(type, member) ((u32)&(((type *)0)->member))

typedef char ArmyOrgSquad_size[(sizeof(ArmyOrgSquad) == 0x36) ? 1 : -1];
typedef char ArmyOrgLegion_size[(sizeof(ArmyOrgLegion) == 0x0E) ? 1 : -1];
typedef char ArmyOrgMember_size[(sizeof(ArmyOrgMember) == 0x02) ? 1 : -1];
typedef char ArmyOrgListEntry_size[(sizeof(ArmyOrgListEntry) == 0x02) ? 1 : -1];
typedef char ArmyOrgWorkspace_size[(sizeof(ArmyOrgWorkspace) == 0x1DF0) ? 1 : -1];

typedef char ArmyOrgWorkspace_independent_squads_off[(ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, independent_squads) == 0x2C0) ? 1 : -1];
typedef char ArmyOrgWorkspace_free_members_off[(ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, free_members) == 0x5D4) ? 1 : -1];
typedef char ArmyOrgWorkspace_legions_off[(ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, legions) == 0x10D4) ? 1 : -1];
typedef char ArmyOrgWorkspace_squads_off[(ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads) == 0x117C) ? 1 : -1];
typedef char ArmyOrgWorkspace_members_off[(ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members) == 0x1872) ? 1 : -1];
typedef char ArmyOrgWorkspace_list_entries_off[(ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, list_entries) == 0x1BEE) ? 1 : -1];
typedef char ArmyOrgWorkspace_list_count_1DEC_off[(ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, list_count_1DEC) == 0x1DEC) ? 1 : -1];

enum {
    ARMY_ORG_PLAYER_SQUAD_LIMIT = 30,
    ARMY_ORG_SQUAD_CAPACITY = 33,
    ARMY_ORG_ACTIVE_LEGION_LIMIT = 10,
    ARMY_ORG_LEGION_CAPACITY = 12,
    ARMY_ORG_MEMBER_CAPACITY = 256,
    ARMY_ORG_MEMBER_INIT_COUNT = 220,
    ARMY_ORG_SOLDIER_MEMBER_START = 100,
    ARMY_ORG_SOLDIER_MEMBER_END = 121,
    ARMY_ORG_SQUAD_FORMATION_SLOTS = 9,
    ARMY_ORG_SQUAD_MEMBER_SLOTS = 5,
    ARMY_ORG_SQUAD_ITEM_SLOTS = 10,
    ARMY_ORG_LEGION_SQUAD_SLOTS = 5,
    ARMY_ORG_EMPTY_SLOT = 0xFF,
    ARMY_ORG_FLAG_ASSIGNED = 0x08,
    ARMY_ORG_FLAG_LOCKED = 0x10,
    ARMY_ORG_FLAG_SOLDIER = 0x40
};

extern u8 *g_army_org_workspace;

#define ARMY_ORG_WORKSPACE ((ArmyOrgWorkspace *)g_army_org_workspace)

static inline ArmyOrgWorkspace *army_org_get_workspace(void)
{
    return (ArmyOrgWorkspace *)g_army_org_workspace;
}

void army_org_unpack_workspace(void);
u8 army_org_count_squad_soldier_slots(u16 squad);
u8 army_org_get_squad_slot_cost(u16 squad);
u16 army_org_replenish_soldiers_from_reserve(u8 *state);
s32 army_org_is_legion_commander_squad(u8 squad);
s32 army_org_is_squad_leader(u8 character);

#endif
