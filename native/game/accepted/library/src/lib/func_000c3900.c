#include "game/army_org.h"
#include "game/character_equipment_preview.h"

typedef struct {
    u8 reserved[0x80];
    const u8 *requirements;
} ClassChangeMenu;

extern u8 D_801EF3B8[];
s32 func_000bbd50(s32 class_id);
s32 func_000bbd80(s32 class_id);
s32 event_flag_test(s16 flag);

static inline s32 class_masks_compatible(s32 first_class, s32 second_class)
{
    s32 result;
    s32 class_a;
    u32 class_b;
    s32 saved_second_class;
    s32 mask_a;
    s32 mask_b;
    s32 kind;
    s32 intersection;
    s32 class_group;

    saved_second_class = second_class;
    result = 0;
    class_a = first_class;
    mask_a = func_000bbd80(class_a);
    class_b = saved_second_class;
    mask_b = func_000bbd80(class_b);
    kind = mask_a & 0xFFFF;

    if (kind < 5) {
        goto small_kind;
    }
    if (kind == 0x20) {
        goto done;
    }
    if (kind >= 0x21) {
        goto done;
    }
    if (kind == 8) {
        goto kind_eight;
    }
    goto done;

small_kind:
    if (kind >= 3) {
        goto done;
    }
    if (kind == 0) {
        goto done;
    }
    if (kind < 0) {
        goto done;
    }
    if (class_a == class_b) {
        intersection = mask_a & mask_b;
    } else if ((func_000bbd50(class_a) & 0xFFFF) != 0) {
        intersection = mask_a & mask_b;
    } else {
        goto done;
    }
    if (((mask_a & intersection) & 0xFFFF) != 0) {
        result++;
        goto done;
    }
    return result & 0xFF;

kind_eight:
    class_group = func_000bbd50(class_a) & 0xFFFF;
    if (class_group != 5) {
        goto done;
    }
    if ((func_000bbd50(class_b) & 0xFFFF) == class_group) {
        result = 1;
    }

done:
    return result & 0xFF;
}

#define CHECK_STAT_MINIMUM(index, field)                                                           \
    {                                                                                              \
        limit = requirements[index];                                                               \
        if ((u8)limit != 255 && (u32)entry->record.field < (u32)limit)                             \
            valid = 0;                                                                             \
    }
#define CHECK_ALIGNMENT_LIMIT(index, outside)                                                      \
    do {                                                                                           \
        limit = requirements[index];                                                               \
        if (limit != 255 && (u32)entry->record.alignment outside(u32) limit) {                     \
            valid = 0;                                                                             \
        }                                                                                          \
    } while (0)

u8 func_000c3900(u8 member, u8 new_class)
{
    CharacterRecord56 *entry;
    u32 primary;
    u16 current;
    u8 valid;
    u8 mapped, related;
    u16 limit;
    s32 slot;
    const u8 *requirements;
    u32 offset;
    const ClassChangeMenu *menu;
    const u8 *table;
    menu = (const ClassChangeMenu *)g_army_org_workspace;
    table = menu->requirements;
    entry = &g_player_character_records[member];
    current = entry->record.secondary_class_id;
    offset = new_class * 8;
    primary = entry->record.primary_class_id;
    mapped = D_801EF3B8[primary];
    requirements = &table[offset];
    valid = primary != 0;
    if (!mapped) {
        related = g_class_records[primary].related_class_id;
    } else {
        related = mapped;
        if (g_class_records[primary].related_class_id == current) {
            current = (u16)related;
        }
    }
    if (valid) {
        valid = (u8)class_masks_compatible((u8)current, new_class) ? valid : 0;
        if (valid && (u8)current >= 0x2A && (!related || ((related != 0) & (related >= 0x2A)))) {
            valid = 0;
        }
    }
    if (((valid != 0) & (new_class != 0x26)) &&
        g_class_records[new_class].body_code != entry->record.gender) {
        valid = 0;
    }
    if (!valid)
        goto equipment_checks;
    CHECK_STAT_MINIMUM(0, strength);
    if (!valid)
        goto equipment_checks;
    CHECK_STAT_MINIMUM(1, vitality);
    if (!valid)
        goto equipment_checks;
    CHECK_STAT_MINIMUM(2, intelligence);
    if (!valid)
        goto equipment_checks;
    CHECK_STAT_MINIMUM(3, mentality);
    if (!valid)
        goto equipment_checks;
    CHECK_STAT_MINIMUM(4, agility);
    if (!valid)
        goto equipment_checks;
    CHECK_STAT_MINIMUM(5, dexterity);
    if (!valid)
        goto equipment_checks;
    CHECK_ALIGNMENT_LIMIT(6, <);
    if (!valid)
        goto equipment_checks;
    CHECK_ALIGNMENT_LIMIT(7, >);
    if (!(u8)valid)
        goto equipment_checks;
    if ((u8)(new_class - 0x22) <= 1) {
        if (!event_flag_test(3))
            valid = 0;
        if (entry->field_36 != 99)
            valid = 0;
    }
equipment_checks:
    if ((((u8)valid != 0) & (new_class >= 2)) && new_class < 0x51) {
        for (slot = 0; slot < 4; slot++) {
            u16 id = g_army_org_default_equipment_getters[slot](new_class, new_class);
            if (id) {
                u16 stock = inventory_find_equipment_index(id);
                if (stock == EQUIPMENT_INVENTORY_NOT_FOUND ||
                    !g_equipment_inventory[stock].total_count) {
                    valid = 0;
                }
            }
        }
    }
    return valid;
}

#undef CHECK_STAT_MINIMUM
#undef CHECK_ALIGNMENT_LIMIT
