#include "game/army_org.h"
#include "game/army_records.h"
#include "game/character_record.h"

typedef struct {
    u8 values[6], flags[6], last;
} MenuList;

extern MenuList D_80193A51[], D_801939E9[];
extern u8 D_80196AD7[][6], D_80196AA7[][3];
u8 func_000bac44(u8 squad);
void bzero(void *dest, s32 size);

static inline void rebuild_order(void)
{
    u8 order[30], *dest, *source;
    int count, index;
    u8 empty = 0xFF;
    u8 *base = order;
    source = g_army_squad_order;
    dest = base;
    do {
        *dest++ = *source;
        *source++ = empty;
    } while ((s32)source < (s32)(g_army_squad_order + 30));
    count = 0;
    for (index = 0; index < 30; index++) {
        int squad = base[index];
        if (squad < 30U && g_army_squad_order[squad] == 0xFF) {
            g_army_squad_order[squad] = count++;
        }
    }
}

void func_000c1d68(void)
{
    u8 order[30];
    int index, slot, count, position, packed_offset;
    for (index = 0; index < 100; index++) {
        CharacterRecord56 *character = &g_player_character_records[index];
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
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        SquadRecord *saved;
        int source;
        u8 flags;
        if (squad->leader == 0xFF)
            continue;
        source = squad->source;
        if (source == 0xFF) {
            for (slot = 0; slot < 50; slot++) {
                if (!(g_squad_records[slot].flags & 1))
                    break;
            }
            source = slot;
            bzero(&g_squad_records[source], sizeof(SquadRecord));
        }
        order[func_000bac44(index)] = source;
        if (squad->legion != 0xFF) {
            for (slot = 0; slot < 5; slot++) {
                if (ARMY_ORG_WORKSPACE->legions[squad->legion].squads[slot] == index)
                    ARMY_ORG_WORKSPACE->legions[squad->legion].squads[slot] = source;
            }
        }
        saved = &g_squad_records[source];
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
                    CharacterRecord56 *character = &g_player_character_records[member];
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
        ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[index];
        LegionRecord *saved;
        int source;
        u8 flags;
        if (!legion->count)
            continue;
        source = legion->source;
        if (source == 0xFF) {
            for (slot = 0; slot < 10; slot++) {
                if (!(g_legion_records[slot].flags & 1)) {
                    count = 0;
                    {
                        int reserved;
                        for (reserved = 0; reserved < 6; reserved++) {
                            ArmyOrgLegion *other = &ARMY_ORG_WORKSPACE->legions[reserved];
                            if (other->count && other->source == slot)
                                count++;
                        }
                    }
                    if (!count)
                        break;
                }
            }
            source = slot;
            g_army_legion_order[index] = source;
            bzero(&g_legion_records[source], sizeof(LegionRecord));
        }
        saved = &g_legion_records[source];
        for (slot = 0; slot < 5; slot++) {
            saved->squads[slot] = legion->squads[slot];
            if (!slot)
                g_squad_records[legion->squads[0]].flags |= 2;
        }
        flags = saved->flags;
        saved->number = legion->number;
        saved->move_type = legion->field_0A;
        saved->field_0A = legion->field_0B;
        saved->field_07 = legion->field_0C;
        saved->formation = legion->field_07;
        saved->flags = flags | 1;
        if (legion->flags & 0x10)
            saved->flags = flags | 5;
    }
    for (index = 0; index < 30; index++)
        g_army_squad_order[index] = order[index];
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
