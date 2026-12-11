#include "game/army_org.h"

extern void *resource_alloc(u32 bytes);
extern void memset_00023780(void *destination, s32 count);
extern void func_0006e810(void);
extern void func_000b3438(void);
extern void func_000b34a0(s8 first, s8 second, s8 third, s8 fourth, u8 fifth);
extern void func_000b3210(s32 squad);
extern void func_000bae38(void);
extern void army_org_compact_squad_order(void);
extern void army_org_compact_legion_order(void);
extern u16 func_000baad4(void);
extern u16 func_000bacec(void);
extern void func_000badd4(void);
extern void func_000c132c(void);
extern void func_000B8DE0(void);
extern void func_000ad6a0(void);
extern void func_001BAE48(void);
extern void func_001C9074(void);
extern u8 D_801939D0, D_801939D3, D_801939D8, D_801936E0;
extern u8 cold_087200_rom_end[], __ob64_overlay_02_rom_start[];

#define BYTE_AT(offset) (g_army_org_workspace[(offset)])
#define HALF_AT(offset) (*(u16 *)(g_army_org_workspace + (offset)))
#define WORD_AT(offset) (*(s32 *)(g_army_org_workspace + (offset)))

void func_000ae3f0(void)
{
    s32 index;
    s32 slot;
    void *archive;

    g_army_org_workspace = resource_alloc(0x2528);
    memset_00023780(g_army_org_workspace, 0x2528);
    archive = resource_alloc((u32)__ob64_overlay_02_rom_start - (u32)cold_087200_rom_end);
    {
        u8 *workspace = g_army_org_workspace;
        u8 *next_workspace;
        workspace[0x60B] = 0;
        next_workspace = g_army_org_workspace;
        *(void **)workspace = archive;
        *(u16 *)(workspace + 0x12E) = 0;
        next_workspace[0x88] = 1;
    }
    BYTE_AT(0x1BD8) = 0;
    WORD_AT(0x34) = WORD_AT(0x38) = 0;
    HALF_AT(0x24EC) = 0;
    WORD_AT(0x24F0) = WORD_AT(0x24F4) = 0;
    WORD_AT(0x68) = WORD_AT(0x6C) = 0;
    func_0006e810();
    {
        u8 *motion, *selection, *flags, *cursor;
        motion = g_army_org_workspace;
        motion[0x609] = 3;
        selection = g_army_org_workspace;
        *(u16 *)(motion + 0xA6) = 0;
        *(u16 *)(motion + 0x120) = 0;
        *(u16 *)(motion + 0x122) = 0;
        *(u16 *)(motion + 0x124) = 0;
        *(float *)(motion + 0x5F0) = *(float *)(motion + 0x5F4) = 0.0f;
        *(float *)(motion + 0x5F8) = *(float *)(motion + 0x5FC) = *(float *)(motion + 0x600) = *(float *)(motion + 0x604) = 0.0f;
        selection[0x9E] = 1;
        flags = g_army_org_workspace;
        *(s32 *)(selection + 0x5E0) = 0;
        *(s32 *)(selection + 0x2B0) = *(s32 *)(selection + 0x2B4) = 0;
        flags[0x9C] = 0;
        cursor = g_army_org_workspace;
        *(u16 *)(flags + 0xA4) = 0;
        cursor[0x60D] = 0;
    }
    D_801939D3 = 0;
    D_801939D8 = 0;
    BYTE_AT(0x99) = 0;
    {
        u8 *lists, *slots, *indices;
        s32 offset;

        for (index = 0; index < 2; index++) {
            memset_00023780(g_army_org_workspace + 0x134 + index * 0x20, 0x20);
            offset = index * 0x20;
            lists = g_army_org_workspace;
            *(s32 *)(lists + offset + 0x144) = ARMY_ORG_EMPTY_SLOT;
        }
        lists[0x14D] = 0;
        slots = g_army_org_workspace;
        *(u16 *)(lists + 0x182) = 2;
        *(u16 *)(lists + 0x136) = 14;
        *(u16 *)(lists + 0x134) = 2;
        *(u16 *)(lists + 0x138) = 2;
        slots[0x97] = 0;
        indices = g_army_org_workspace;
        *(u16 *)(slots + 0x198) = 0;
        *(u16 *)(indices + 0x13A) = 0;
        *(u16 *)(indices + 0x184) = 0;
        *(u16 *)(indices + 0x186) = 0;
        *(u16 *)(indices + 0x18A) = indices[0x1A2E];
        *(u16 *)(indices + 0x18C) = (indices + (*(u16 *)(indices + 0x13A)))[0x1A92];
        *(u16 *)(indices + 0x18E) = (indices + (*(u16 *)(indices + 0x13A)))[0x1AB0];
        *(u16 *)(indices + 0x1A4) = (*(u16 *)(indices + 0x18A));
        indices[0x98] = 0;
    }
    func_000b3438();
    BYTE_AT(0x9A) = 0;
    HALF_AT(0x190) = 30;
    HALF_AT(0x1A8) = 0;
    func_000b34a0(1, 2, 3, 0, 4);
    WORD_AT(0x2B8) = 0;
    WORD_AT(0x2BC) = 0;
    ARMY_ORG_WORKSPACE->independent_squads = 0;
    ARMY_ORG_WORKSPACE->legion_count = 0;
    for (index = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        u8 *member = g_army_org_workspace + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads) +
                     index * sizeof(ArmyOrgSquad) + ARMY_ORG_SQUAD_FORMATION_SLOTS - 1;
        squad->flags = 0;
        squad->legion = ARMY_ORG_EMPTY_SLOT;
        squad->leader = ARMY_ORG_EMPTY_SLOT;
        squad->source = ARMY_ORG_EMPTY_SLOT;
        for (slot = ARMY_ORG_SQUAD_FORMATION_SLOTS - 1; slot >= 0; slot--) {
            member[ARMY_ORG_OFFSETOF(ArmyOrgSquad, members)] = ARMY_ORG_EMPTY_SLOT;
            member--;
        }
        for (slot = 9; slot >= 0; slot--) {
            squad->items[slot] = 0;
        }
    }
    ARMY_ORG_WORKSPACE->independent_squads = 0;
    for (index = 0; index < ARMY_ORG_LEGION_CAPACITY; index++) {
        ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[index];
        u8 *squad_slot = g_army_org_workspace + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, legions) +
                         index * sizeof(ArmyOrgLegion) + ARMY_ORG_LEGION_SQUAD_SLOTS - 1;
        legion->count = legion->capacity = 0;
        legion->source = ARMY_ORG_EMPTY_SLOT;
        for (slot = ARMY_ORG_LEGION_SQUAD_SLOTS - 1; slot >= 0; slot--) {
            squad_slot[ARMY_ORG_OFFSETOF(ArmyOrgLegion, squads)] = ARMY_ORG_EMPTY_SLOT;
            squad_slot--;
        }
    }
    ARMY_ORG_WORKSPACE->legion_count = 0;
    army_org_unpack_workspace();
    for (index = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        func_000b3210(index);
    }
    func_000bae38();
    army_org_compact_squad_order();
    army_org_compact_legion_order();
    for (index = 0; index < 65; index++) {
        (g_army_org_workspace + index)[0x2C8] = ARMY_ORG_EMPTY_SLOT;
    }
    func_000baad4();
    func_000bacec();
    func_000badd4();
    HALF_AT(0x13A) = 0;
    HALF_AT(0x18A) = BYTE_AT(0x1A2E);
    HALF_AT(0x18C) = (g_army_org_workspace + HALF_AT(0x13A))[0x1A92];
    HALF_AT(0x18E) = (g_army_org_workspace + HALF_AT(0x13A))[0x1AB0];
    HALF_AT(0x1A4) = HALF_AT(0x18A);
    if (D_801939D0 == 1) {
        func_000c132c();
    } else {
        if (ARMY_ORG_WORKSPACE->independent_squads) {
            HALF_AT(0x182) = 3;
            HALF_AT(0x134) = 3;
            HALF_AT(0x138) = 3;
        }
        HALF_AT(0x19A) = ARMY_ORG_WORKSPACE->squads[HALF_AT(0x18C)].leader;
    }
    BYTE_AT(0x9F) = 0;
    {
        u8 *first, *second;

        first = g_army_org_workspace;
        first[0x10A8] = first[0x10B8] = 0;
        second = g_army_org_workspace;
        *(s32 *)(first + 0x10A4) = *(s32 *)(first + 0x10B4) = 0;
        second[0x10A9] = second[0x10B9] = 0;
    }
    BYTE_AT(0x1E2C) = 0;
    HALF_AT(0x130) = 1;
    func_000B8DE0();
    BYTE_AT(0x1E2D) = 0;
    for (index = 0; index < 10; index++) {
        u8 *entry = g_army_org_workspace + index * 16;
        entry[0x1E3F] = 0;
    }
    BYTE_AT(0x608) = BYTE_AT(0x60A) = 0;
    BYTE_AT(0xA2) = 0;
    HALF_AT(0x10C4) = 0;
    HALF_AT(0x10C6) = 0;
    func_000ad6a0();
    {
        u8 mode = D_801936E0;

        WORD_AT(0x128) = 0;
        if (mode) {
            func_001BAE48();
            func_001C9074();
        }
    }
}
