#include "game/army_org.h"
#include "game/character_record.h"

enum {
    SELECTED_CLASS = 0x5E8,
    CLASS_IDS = 0x1BEE,
    CLASS_ID_LOW_BYTE = CLASS_IDS + 1,
    CURRENT_COUNTS = 0x1C2E,
    ELIGIBLE_COUNTS = 0x1C6E,
    ROSTER_LIMIT = 100,
    COUNT_ARRAY_BYTES = 64
};

extern u16 g_class_change_table[];
extern u8 g_unlocked_class_flags[], D_801EF370[];
extern const u8 D_801EF3B8[];
void bzero(void *dest, s32 bytes);
s32 func_000bedb8(s32 member, s32 new_class);

static inline u16 class_category_bits(const u16 *table, u8 id)
{
    if (id >= 0x51)
        return 0;
    return ((const u8 *)&table[id])[1];
}

u16 func_000bbdac(u16 category)
{
    s32 increment;
    s32 index, class_slot, count;
    u8 effective_class;
    u8 *state;
    CharacterRecord56 *record;
    u16 mask;
    u16 class_count;
    u16 *table, *entry;
    u16 *roster_table;
    /* The category list supplies one-based IDs from 1 through 9. */
    mask = 1u << (category - 1);
    bzero(g_army_org_workspace + CURRENT_COUNTS, COUNT_ARRAY_BYTES);
    index = 1;
    bzero(g_army_org_workspace + ELIGIBLE_COUNTS, COUNT_ARRAY_BYTES);
    count = 0;
    table = g_class_change_table;
    entry = table + index;
    if (*entry != 0xFFFF) {
        u16 *rows = table;
        int end_marker = 0xFFFF;
        u8 *output = g_army_org_workspace;
        do {
            if ((g_unlocked_class_flags[index / 8] & D_801EF370[index % 8]) &&
                (mask & class_category_bits(rows, index))) {
                *(u16 *)(output + CLASS_IDS) = index;
                output += 2;
                count++;
            }
            entry++;
            index++;
        } while (*entry != end_marker);
    }
    index = 1;
    roster_table = g_class_change_table;

    state = g_army_org_workspace;
    record = &g_player_character_records[1];
    {
        CharacterRecord *character;
        u8 primary;
    next_member:
        character = &record->record;
        primary = character->primary_class_id;

        if (primary) {
            u8 mapped = D_801EF3B8[primary];
            effective_class = character->secondary_class_id;
            if (mapped && g_class_records[primary].related_class_id == effective_class)
                effective_class = mapped;
            if (mask & class_category_bits(roster_table, effective_class)) {
                increment = 1;

                for (class_slot = 0; class_slot < count; class_slot++) {
                    if (*(u16 *)(class_slot * 2 + state + CLASS_IDS) == (u8)effective_class) {
                        increment = 0;
                        break;
                    }
                }
                if ((u16)mask || *(u16 *)(state + SELECTED_CLASS) == effective_class) {
                    u8 *dest = state + class_slot * 2;
                    *(u16 *)(dest + CLASS_IDS) = effective_class;
                    (*(u16 *)(dest + CURRENT_COUNTS))++;
                    (*(u16 *)(dest + ELIGIBLE_COUNTS))++;
                    increment += count;
                    count = increment;
                }
            }
        }
        record++;
        if (++index < ROSTER_LIMIT)
            goto next_member;
    }
    class_count = (u16)count;
    ((u16 *)ARMY_ORG_WORKSPACE->list_entries)[count] = 0;
    for (index = 1; index < ROSTER_LIMIT; index++) {
        CharacterRecord *character = &g_player_character_records[index].record;
        u8 primary = character->primary_class_id;
        effective_class = character->secondary_class_id;
        if (primary) {
            s32 member_class;
            u8 mapped = D_801EF3B8[primary];
            if (mapped && g_class_records[primary].related_class_id == effective_class)
                effective_class = mapped;

            class_slot = 0;
            if (class_slot < count) {
                u8 candidate;
                member_class = (u8)effective_class;
            next_class:
                candidate = g_army_org_workspace[class_slot * 2 + CLASS_ID_LOW_BYTE];
                increment = member_class != candidate;
                if (increment && (u8)func_000bedb8((u8)index, candidate)) {
                    u8 *workspace = g_army_org_workspace;
                    s32 offset = class_slot * 2;
                    (*(u16 *)(offset + workspace + ELIGIBLE_COUNTS))++;
                }
                if (++class_slot < count)
                    goto next_class;
            }
        }
    }
    return class_count;
}
