#include "game/character_record.h"

typedef struct {
    u8 number, flags, legion, leader;
    u8 members[9], source;
    u8 reserved_0E[15];
    u8 field_1D, field_1E, field_1F, item_count, reserved_21;
    u16 items[10];
} MenuSquad;

typedef struct {
    u8 number, flags, squads[5], field_07, count, capacity;
    u8 field_0A, field_0B, field_0C, source;
} MenuLegion;

typedef struct {
    u8 flags, kind;
} MenuMember;

typedef struct {
    u8 reserved_000[0x2C0];
    s32 independent_squads, squad_count;
    u8 reserved_2C8[0x5D4 - 0x2C8];
    s32 free_members, member_count, legion_count;
    u8 reserved_5E0[0x10D4 - 0x5E0];
    MenuLegion legions[12];
    MenuSquad squads[33];
    MenuMember members[256];
} Organization;

extern u8 *D_80196AF8;
#define MENU ((Organization *)D_80196AF8)

typedef struct {
    u8 number, flags, members[5], positions[5], field_0C;
    u8 items[10], field_17, field_18;
} SquadRec;
typedef struct {
    u8 number, flags, squads[5], field_07, field_08, field_09, field_0A;
} LegionDesc;
typedef struct {
    u8 values[6], flags[6], last;
} MenuList;

extern SquadRec D_801971F0[];
extern LegionDesc D_801969B8[];
extern u8 D_801977D8[];
extern MenuList D_80193A51[], D_801939E9[];
extern u8 D_80196AD7[][6], D_80196AA7[][3];
extern u16 D_80190EBC[];
extern u8 D_80191010[];
u8 func_00043d1c(int primary, int secondary);
#include "game/member_sprite_count.h"
u16 func_000bcdd8(u8 squad);
void func_000c43d8(u8 squad);
u8 func_000bbb34(u16 squad);

static inline void unpack_order(void)
{
    u8 order[30], *cursor, *dest;
    int index;
    u8 empty = 0xFF;
    cursor = D_801977D8;
    dest = order;
    do {
        *dest++ = *cursor;
        *cursor++ = empty;
    } while ((s32)cursor < (s32)(D_801977D8 + 30));
    for (index = 0; index < 30; index++) {
        u8 squad = order[index];
        if (squad < 30U && D_801977D8[squad] == 0xFF)
            D_801977D8[squad] = index;
    }
}

void func_000c15f0(void)
{
    u8 order[30];
    int index, slot;
    MenuSquad *squad;
    MenuLegion *legion;
    MenuMember *member;
    int selected;
    unpack_order();
    {
        int empty = 0xFF;
        index = 29;
        do {
            order[index] = empty;
        } while (--index >= 0);
    }
    MENU->squad_count = 0;
    MENU->independent_squads = 0;
    for (index = 0; index < 30; index++) {
        squad = &MENU->squads[index];
        squad->leader = 0xFF;
        squad->source = 0xFF;
        squad->flags = 0;
    }
    MENU->legion_count = 0;
    for (index = 0; index < 12; index++) {
        legion = &MENU->legions[index];
        legion->flags = 0;
        legion->count = 0;
        legion->source = 0xFF;
    }
    MENU->free_members = 0;
    MENU->member_count = 0;
    for (index = 0; index < 220; index++) {
        member = &MENU->members[index];
        member->flags = 0;
    }
    for (index = 0; index < 100; index++) {
        if (D_80193BC0[index].record.primary_class_id) {
            CharacterRecord *record;
            member = &MENU->members[index];
            record = &D_80193BC0[index].record;
            {
                u8 primary = record->primary_class_id, secondary = record->secondary_class_id;
                if (primary) {
                    MENU->member_count++;
                    if (func_00043d1c(primary, secondary) == 2) {
                        member->kind = 3;
                    } else {
                        member->kind = 1;
                    }
                }
            }
        }
    }
    MENU->free_members = MENU->member_count;
    for (index = 0; index < 30; index++) {
        SquadRec *saved = &D_801971F0[index];
        selected = index;
        if ((saved->flags & 0x81) != 1)
            continue;
        squad = &MENU->squads[index];
        squad->flags = 0;
        slot = 8;
        if (saved->flags & 4)
            squad->flags = 0x10;
        {
            u8 *position = (u8 *)squad + 8;
            for (; slot >= 0; slot--, position--)
                position[4] = 0xFF;
        }
        for (slot = 9; slot >= 0; slot--)
            squad->items[slot] = 0;
        for (slot = 0; slot < 5; slot++) {
            if (saved->members[slot]) {
                if (slot == 0)
                    squad->leader = saved->positions[0];
                squad->members[saved->positions[slot]] = saved->members[slot];
                member = &MENU->members[saved->members[slot]];
                if (saved->members[slot] >= 100) {
                    member->flags = 0x48;
                } else {
                    member->flags = 8;
                    MENU->free_members--;
                }
                if (squad->flags & 0x10)
                    member->flags |= 0x10;
            }
        }
        slot = 0;
        squad->item_count = 0;
        for (; slot < 10; slot++) {
            squad->items[slot] = saved->items[slot];
            if (squad->items[slot])
                squad->item_count++;
        }
        squad->item_count = func_000bcdd8((u8)selected);
        squad->number = saved->number;
        squad->field_1D = saved->field_18;
        squad->field_1E = saved->field_17;
        squad->field_1F = saved->field_0C;
        squad->source = index;
        saved->flags &= 0x7E;
        MENU->independent_squads++;
        MENU->squad_count++;
    }
    for (index = 0; index < 10; index++) {
        LegionDesc *saved = &D_801969B8[index];
        selected = index;
        if ((saved->flags & 0x81) != 1)
            continue;
        legion = &MENU->legions[index];
        legion->count = 0;
        legion->flags = 0;
        if (saved->flags & 4)
            legion->flags = 0x10;
        for (slot = 0; slot < 5; slot++) {
            u8 squad = saved->squads[slot];
            if (squad != 0xFF) {
                legion->squads[slot] = squad;
                MENU->squads[squad].legion = selected;
                MENU->squads[legion->squads[slot]].flags = 8;
                if (saved->flags & 4)
                    MENU->squads[legion->squads[slot]].flags |= 0x10;
                MENU->independent_squads--;
                func_000c43d8(legion->squads[slot]);
                legion->count++;
            }
        }
        legion->number = saved->number;
        legion->capacity = 1 + func_000bbb34(legion->squads[0]);
        legion->field_0A = saved->field_09;
        legion->field_0B = saved->field_0A;
        legion->field_0C = saved->field_07;
        legion->field_07 = saved->field_08;
        legion->source = index;
        saved->flags &= 0x7E;
        MENU->legion_count++;
    }
    for (index = 0; index < 3; index++) {
        for (slot = 0; slot < 6; slot++) {
            u8 packed = ((u8 *)D_80196AD7)[index * 6 + slot];
            if ((packed & 15) == 15) {
                D_80193A51[index].values[slot] = 15;
                break;
            }
            D_80193A51[index].flags[slot] = packed >> 7;
            D_80193A51[index].values[slot] = packed & 15;
        }
        D_80193A51[index].last = slot - 1;
    }
    for (index = 0; index < 8; index++) {
        for (slot = 0; slot < 6; slot++) {
            u8 packed = ((u8 *)D_80196AA7)[index * 3 + slot / 2];
            if (slot & 1)
                packed = (s8)packed >> 4;
            if ((packed & 15) == 15) {
                D_801939E9[index].values[slot] = 15;
                break;
            }
            {
                int flag = (packed >> 3) & 1;
                packed &= 7;
                D_801939E9[index].flags[slot] = flag;
                D_801939E9[index].values[slot] = packed;
            }
        }
        D_801939E9[index].last = slot - 1;
    }
    for (index = 100; index < 121; index++) {
        member = &MENU->members[index];
        if ((u8)func_00040FF4(0, index) && !(member->flags & 0x40)) {
            D_80190EBC[index] = 0;
            D_80191010[index] = 0;
        }
    }
}
