/* Army class-change screen setup, adapted from the accepted HYBRID_C
 * func_000d0150 at Decomp 96b75a67. The modified implementation uses ordinary
 * C control flow and explicit class/list bindings. No byte-match claim.
 */
#include "class_menu_config.h"
void lc_prepare_class(u32 target, u8 secondary, u8 alias, u8 previous);
void lc_prepare_actor(u8 actor);
void lc_family_menu(void);
void lc_equipment_summary(void);
u16 lc_equipment_entry(u32 unused, u8 actor, u8 slot);
u32 lc_family_lookup(u8 id);

void func_000d0150(u8 preserveSelection)
{
    ClassWorkspace *owner = CLASS_WORK;
    u32 actorId = owner->menu.member, index, count, behavior;
    const CharacterRecord *actor;
    u8 primary, secondary, alias, previous, target;
    if (actorId == 0 || actorId >= 100) {
        owner->menu.current = 0;
        owner->menu.selected = 0;
        owner->menu.cursor = 0;
        owner->choices.values[0] = 0;
        owner->menu.count = 1;
        for (index = 0; index < 4; ++index)
            owner->menu.equipment[index] = 0;
        owner->menu.can_change = 0;
        owner->menu.eligible_count = 0;
        owner->menu.current_count = 0;
        return;
    }
    previous = preserveSelection ? (u8)owner->menu.selected : 0;
    actor = &g_player_character_records[actorId].record;
    primary = actor->primary_class_id;
    secondary = actor->secondary_class_id;
    alias = lc_named_class_map[primary];
    target = secondary;
    if (alias && g_class_records[primary].related_class_id == secondary)
        target = alias;
    owner->menu.current = target;
    owner->menu.selected = target;
    if (preserveSelection) target = previous;
    lc_prepare_class(target, secondary, alias, previous);
    lc_prepare_actor(actorId);
    lc_family_menu();
    lc_equipment_summary();
    owner = CLASS_WORK;
    count = owner->menu.count;
    owner->menu.cursor = 0;
    for (index = 0; index < count; ++index) {
        u32 entry = owner->choices.values[index];
#if LC_DISABLED_FLAG == 128
        entry &= 127;
#else
        entry &= 255;
#endif
        if (entry == target) {
            owner->menu.cursor = index;
            break;
        }
    }
    for (index = 0; index < 4; ++index) {
        u16 item = lc_equipment_entry(0, actorId, index + 1);
        CLASS_WORK->menu.equipment[index] = item;
    }
    /* The source-built lookup packs inherited behavior in the high half. */
    behavior = lc_family_lookup((u8)CLASS_WORK->menu.selected) >> 16;
    CLASS_WORK->menu.can_change = behavior == 1 || behavior == 2 || behavior == 5;
    CLASS_WORK->menu.selected = target;
}
