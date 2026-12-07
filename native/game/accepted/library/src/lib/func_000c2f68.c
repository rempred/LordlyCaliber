#include "game/character_record.h"
extern u8 *D_80196AF8, D_801EF474[];
extern s8 D_801EF480[];
extern u8 func_00043d1c(int, int), func_000c1578(u16, u16);
extern s32 func_000be964(u8), func_000be898(u8);
extern int func_000bea34(u8), func_000ba918(int);
extern u8 func_000bbb34(u16), func_000bb8e8(u16);
#define MENU_BYTE(offset) D_80196AF8[offset]
#define MENU_HALF(offset) (*(u16 *)(D_80196AF8 + (offset)))

static inline int member_size(u8 id)
{
    u8 primary_class, secondary_class;
    if (id >= 100) {
        secondary_class = 1;
        primary_class = 1;
    } else {
        primary_class = D_80193BC0[id].record.primary_class_id;
        secondary_class = D_80193BC0[id].record.secondary_class_id;
    }
    return func_00043d1c(primary_class, secondary_class);
}

static inline u8 nonzero_size(u8 value)
{
    if (!value) value = 1;
    return value;
}

static inline u8 neighbor_occupied(u8 moving, u16 squad, u8 slot)
{
    int direction;
    u8 found = 0;
    if (slot < 9) {
        u8 *row = D_80196AF8 + (0x117C + squad * 54);
        for (direction = 0; direction < 8; direction++) {
            if ((D_801EF474[slot] >> direction) & 1) {
                u8 id = (row + (slot + D_801EF480[direction]))[4];
                if ((id != 255) & (id != moving)) {
                    found++;
                    break;
                }
            }
        }
    }
    return found;
}

static inline u8 has_large_neighbor(u8 moving_id)
{
    u8 found = 0;
    int direction;
    u8 *row;
    u32 slot, moving;
    u32 squad;
    /* The scopes retain KMC's original allocation for the neighbor scan. */
    do { slot = (u8)MENU_HALF(0x19A); } while (0);
    squad = MENU_HALF(0x18C);
    direction = 0;
    moving = moving_id;
    do { row = D_80196AF8 + (0x117C + squad * 54); } while (0);
    for (; direction < 8; direction++) {
        if ((D_801EF474[slot] >> direction) & 1) {
            u8 id = (row + (slot + D_801EF480[direction]))[4];
            if ((id != 255) & (id != moving)) {
                CharacterRecord *character = &D_80193BC0[id < 100 ? id : 0].record;
                if (func_00043d1c(character->primary_class_id, character->secondary_class_id) == 2) {
                    found++;
                    break;
                }
            }
        }
    }
    do { do { return found; } while (0); } while (0);
}

u8 func_000c2f68(void)
{
    int result = 0;
    u8 source_squad, destination_squad, moving, displaced, moving_size, displaced_size;
    u8 *legion_row;
    u32 first_count, second_count;
    if ((u32)(MENU_HALF(0x19A) - 9) < 4 && (u32)(MENU_HALF(0x19C) - 9) < 4) return 0;
    {
        u8 *menu = D_80196AF8;
        menu[0xA2] = 0;
        moving = MENU_BYTE(0x197);
        displaced = func_000c1578(MENU_HALF(0x18C), *(u16 *)(menu + 0x19A));
    }
    moving_size = member_size(moving);
    moving_size = nonzero_size(moving_size);
    source_squad = MENU_HALF(0x190) == 30 ? MENU_BYTE(0x193) : MENU_BYTE(0x195);
    displaced_size = member_size(displaced);
    displaced_size = nonzero_size(displaced_size);
    destination_squad = MENU_HALF(0x18C) == 30 ? MENU_BYTE(0x193) : MENU_BYTE(0x195);
    if (moving_size == 2 && neighbor_occupied(MENU_BYTE(0x18B), MENU_HALF(0x18C), MENU_BYTE(0x19B))) result = 1;
    else if (displaced_size == 2 && neighbor_occupied(moving, MENU_HALF(0x190), MENU_BYTE(0x19D))) result = 2;
    else if (MENU_HALF(0x19A) < 9 && has_large_neighbor(moving)) result = 3;
    else if (MENU_HALF(0x19C) < 9 && (u8)func_000bea34(moving) &&
             (MENU_HALF(0x19A) >= 9 || MENU_HALF(0x18C) != MENU_HALF(0x190))) result = 4;
    else if (MENU_HALF(0x19C) < 9 && (u8)func_000be964(MENU_BYTE(0x18B)) &&
             (MENU_HALF(0x19A) >= 9 || MENU_HALF(0x18C) != MENU_HALF(0x190))) result = 5;
    else if (((MENU_HALF(0x19A) < 9) & (displaced != 255)) && (u8)func_000be964(displaced) &&
             (MENU_HALF(0x19C) >= 9 || MENU_HALF(0x18C) != MENU_HALF(0x190))) result = 6;
    if (result) return result;
    if (MENU_HALF(0x19C) < 9 && (u8)func_000be898(source_squad) && moving >= 100 &&
        (displaced < 100 || displaced == 255) && (MENU_HALF(0x19A) >= 9 || MENU_HALF(0x18C) != MENU_HALF(0x190))) {
        u8 legion = func_000ba918(source_squad);
        legion_row = D_80196AF8 + (0x10D4 + legion * 14);
        if (func_000bbb34(MENU_HALF(0x190)) + 1 == legion_row[8]) result = 7;
    }
    if (result) return result;
    if (MENU_HALF(0x19A) < 9 && (u8)func_000be898(destination_squad) && (displaced >= 100 && displaced != 255) &&
        moving < 100 && (MENU_HALF(0x19C) >= 9 || MENU_HALF(0x18C) != MENU_HALF(0x190))) {
        u8 legion = func_000ba918(destination_squad);
        legion_row = D_80196AF8 + (0x10D4 + legion * 14);
        if (func_000bbb34(MENU_HALF(0x18C)) + 1 == legion_row[8]) result = 8;
    }
    if (result) return result;
    first_count = second_count = 0;
    if (MENU_HALF(0x19A) >= 9) {
        first_count = func_000bb8e8(MENU_HALF(0x190));
        if (moving != 255) first_count -= moving_size == 2 ? 2 : 1;
        if (displaced != 255) first_count += displaced_size == 2 ? 2 : 1;
    } else if (MENU_HALF(0x19C) >= 9) {
        int prior = func_000bb8e8(MENU_HALF(0x18C));
        if (moving_size == 2) first_count = prior + 2;
        else first_count = prior + 1;
        if (displaced != 255) first_count -= displaced_size == 2 ? 2 : 1;
    } else if (MENU_HALF(0x18C) != MENU_HALF(0x190)) {
        first_count = func_000bb8e8(MENU_HALF(0x190));
        if (displaced != 255) first_count += displaced_size == 2 ? 2 : 1;
        if (moving != 255) first_count -= moving_size == 2 ? 2 : 1;
        second_count = func_000bb8e8(MENU_HALF(0x18C));
        second_count += moving_size == 2 ? 2 : 1;
        if (displaced != 255) second_count -= displaced_size == 2 ? 2 : 1;
    }
    if (first_count >= 6 || second_count >= 6) result = 9;
    return result;
}
