/* Category class list and current/eligible roster counts (Army BBDAC).
 * This is modified-game C, not an accepted byte-matching decompilation.
 */
#include "class_menu_config.h"
void lc_clear(void *data, u32 size);
u8 lc_check_change(u8 actor, u8 target);

static u8 roster_class(const CharacterRecord *actor);

u16 army_org_build_class_category_counts(u16 category)
{
    u32 categoryBit = 1U << ((category - 1U) & 31), count = 0;
    u32 id, actorId, index;
    ClassWorkspace *owner = CLASS_WORK;
    const CharacterRecord *actor;
#if LC_FAMILY_TABS
    const u8 *tabs = owner->menu.images->tabs.category;
#endif
    u16 *entries = owner->classes.ids;
    u16 *current = owner->current.counts;
    u16 *eligible = owner->eligible.counts;
#if LC_FAMILY_TABS
    if (category > 8) categoryBit = 0;
    lc_clear(current, LC_CATEGORY_ELIGIBLE_OFFSET - LC_CATEGORY_CURRENT_OFFSET + LC_CATEGORY_CAPACITY * 2);
#else
    lc_clear(current, LC_CATEGORY_CAPACITY * 2);
    lc_clear(eligible, LC_CATEGORY_CAPACITY * 2);
#endif
    for (id = 1; id < LC_CLASS_COUNT; ++id) {
        u32 mask = LINE_MASK(CLASS_MASKS(owner), id);
        if (!CLASS_DISCOVERED(id) ||
#if LC_FAMILY_TABS
            (tabs[id] ? tabs[id] != category : !(mask & categoryBit)))
#else
            !(mask & categoryBit))
#endif
            continue;
        entries[count] = id;
        ++count;
    }
    for (actorId = 1; actorId < PLAYER_CHARACTER_TABLE_COUNT; ++actorId) {
        u32 mask;
        actor = &g_player_character_records[actorId].record;
        if (!actor->primary_class_id) continue;
        id = roster_class(actor);
        mask = id < LC_CLASS_COUNT ? LINE_MASK(CLASS_MASKS(owner), id) : 0;
#if LC_FAMILY_TABS
        if (tabs[id] ? tabs[id] != category : !(mask & categoryBit)) continue;
#else
        if (!(mask & categoryBit)) continue;
#endif
        for (index = 0; index < count && entries[index] != id; ++index) {}
        if (index == count) ++count;
        entries[index] = id;
        ++current[index];
        ++eligible[index];
    }
    entries[count] = 0;
    for (actorId = 1; actorId < PLAYER_CHARACTER_TABLE_COUNT; ++actorId) {
        actor = &g_player_character_records[actorId].record;
        if (!actor->primary_class_id) continue;
        id = roster_class(actor);
        for (index = 0; index < count; ++index)
            if (id != (u8)entries[index] && lc_check_change(actorId, entries[index]))
                ++eligible[index];
    }
    return count;
}

static u8 roster_class(const CharacterRecord *actor)
{
    u32 primary = actor->primary_class_id;
    u8 secondary = actor->secondary_class_id, alias = lc_named_class_map[primary];
    if (alias && g_class_records[primary].related_class_id == secondary)
        secondary = alias;
    return secondary;
}
