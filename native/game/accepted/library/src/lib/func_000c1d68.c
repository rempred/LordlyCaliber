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
extern u8 D_80193AB0[];
u8 func_000bac44(u8 squad);
void bzero(void *dest, s32 size);

static inline void rebuild_order(void)
{
    u8 order[30], *dest, *source;
    int count, index;
    u8 empty = 0xFF;
    u8 *base = order;
    source = D_801977D8;
    dest = base;
    do {
        *dest++ = *source;
        *source++ = empty;
    } while ((s32)source < (s32)(D_801977D8 + 30));
    count = 0;
    for (index = 0; index < 30; index++) {
        int squad = base[index];
        if (squad < 30U && D_801977D8[squad] == 0xFF) {
            D_801977D8[squad] = count++;
        }
    }
}

void func_000c1d68(void)
{
    u8 order[30];
    int index, slot, count, position, packed_offset;
    for (index = 0; index < 100; index++) {
        CharacterRecord56 *character = &D_80193BC0[index];
        character->record.status_flags &= ~2;
    }
    {
        int empty = 0xFF;
        index = 29;
        do {
            order[index] = empty;
        } while (--index >= 0);
    }
    for (index = 0; index < 30; index++) {
        MenuSquad *squad = &MENU->squads[index];
        SquadRec *saved;
        int source;
        u8 flags;
        if (squad->leader == 0xFF)
            continue;
        source = squad->source;
        if (source == 0xFF) {
            for (slot = 0; slot < 50; slot++) {
                if (!(D_801971F0[slot].flags & 1))
                    break;
            }
            source = slot;
            bzero(&D_801971F0[source], sizeof(SquadRec));
        }
        order[func_000bac44(index)] = source;
        if (squad->legion != 0xFF) {
            for (slot = 0; slot < 5; slot++) {
                u8 *member = (D_80196AF8 + (squad->legion * 14)) + slot;
                if (member[0x10D6] == index)
                    member[0x10D6] = source;
            }
        }
        saved = &D_801971F0[source];
        for (slot = 0; slot < 5; slot++) {
            saved->members[slot] = 0;
            saved->positions[slot] = 0;
        }
        count = 1;
        for (slot = 0; slot < 9; slot++) {
            u8 member = squad->members[slot];
            position = count;
            if (member != 0xFF) {
                if (slot == squad->leader) {
                    CharacterRecord56 *character = &D_80193BC0[member];
                    position = 0;
                    character->record.status_flags |= 2;
                }
                member = squad->members[slot];
                count += position != 0;
                saved->positions[position] = slot;
                saved->members[position] = member;
            }
        }
        bzero(saved->items, 10);
        packed_offset = 0;
        for (slot = 0; slot < 10; slot++) {
            u16 item = squad->items[slot];
            if (item)
                saved->items[packed_offset++] = item;
        }
        flags = saved->flags;
        saved->number = squad->number;
        saved->field_18 = squad->field_1D;
        saved->field_17 = squad->field_1E;
        saved->field_0C = squad->field_1F;
        saved->flags = flags | 1;
        if (squad->flags & 0x10)
            saved->flags = flags | 5;
    }
    for (index = 0; index < 10; index++) {
        MenuLegion *legion = &MENU->legions[index];
        LegionDesc *saved;
        int source;
        u8 flags;
        if (!legion->count)
            continue;
        source = legion->source;
        if (source == 0xFF) {
            for (slot = 0; slot < 10; slot++) {
                if (!(D_801969B8[slot].flags & 1)) {
                    count = 0;
                    {
                        int reserved;
                        for (reserved = 0; reserved < 6; reserved++) {
                            MenuLegion *other = &MENU->legions[reserved];
                            if (other->count && other->source == slot)
                                count++;
                        }
                    }
                    if (!count)
                        break;
                }
            }
            source = slot;
            D_80193AB0[index] = source;
            bzero(&D_801969B8[source], sizeof(LegionDesc));
        }
        saved = &D_801969B8[source];
        for (slot = 0; slot < 5; slot++) {
            saved->squads[slot] = legion->squads[slot];
            if (!slot)
                D_801971F0[legion->squads[0]].flags |= 2;
        }
        flags = saved->flags;
        saved->number = legion->number;
        saved->field_09 = legion->field_0A;
        saved->field_0A = legion->field_0B;
        saved->field_07 = legion->field_0C;
        saved->field_08 = legion->field_07;
        saved->flags = flags | 1;
        if (legion->flags & 0x10)
            saved->flags = flags | 5;
    }
    for (index = 0; index < 30; index++)
        D_801977D8[index] = order[index];
    rebuild_order();

    /* Pack the three byte lists, followed by the eight nibble lists. */
    {
        u8 *bytes = (u8 *)D_80196AD7;
        int group_offset;
        MenuList *list;
        for (group_offset = 0, list = D_80193A51; group_offset < 18; group_offset += 6, list++) {
            int start;
            slot = 0;
            start = group_offset;
            for (; slot < 6; slot++) {
                MenuList *pair = (MenuList *)((u8 *)list + slot);
                u8 *dest = (u8 *)((start + slot) + (u32)bytes);
                u32 value = pair->values[0] & 15;
                u8 packed;
                if (pair->flags[0])
                    packed = value | 0x80;
                else
                    packed = value;
                *dest = packed;
            }
        }
    }
    {
        u8 *bytes;
        u8 *row;
        packed_offset = 0;
        index = 0;
        bytes = (u8 *)D_80196AA7;
        row = (u8 *)D_801939E9;
        for (; index < 8; index++) {
            s32 end;
            u8 *dest;
            slot = (s32)row;
            end = (s32)row + 6;
            dest = (u8 *)(packed_offset + (u32)bytes);
        pack_pair: {
            MenuList *entry = (MenuList *)slot;
            u32 low_value;
            int packed_pair, value;
            /* The single-pass block keeps the output-index advance before the pair loads in KMC. */
            do {
                packed_offset++;
            } while (0);
            value = entry->values[1] << 4;
            packed_pair = entry->flags[0];
            low_value = entry->values[0];
            if (packed_pair)
                value |= 8;
            packed_pair = low_value | value;
            value = entry->flags[1];
            if (!value)
                value = packed_pair;
            else
                value = packed_pair | 128;
            *dest = value;
            slot += 2;
        }
            if (slot < end) {
                dest = (u8 *)(packed_offset + (u32)bytes);
                goto pack_pair;
            }
            row += sizeof(MenuList);
        }
    }
}
