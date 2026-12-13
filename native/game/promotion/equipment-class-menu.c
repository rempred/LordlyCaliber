/* Standard-equipment purchase list, based on Army func_000BF5DC.
 * The class-line list flag is independent of family membership and the
 * disabled bit in each resulting row. Runtime addresses come from the export.
 */
#include "class_menu_config.h"
extern volatile u32 lc_goth;
void lc_equipment_summary(void);
u32 lc_equipment_cost(u32 classId);
u8 lc_equipment_full(u32 classId);

void army_org_build_purchasable_class_list(void)
{
    ClassWorkspace *owner;

    u16 *entries;
    u32 id, count = 0;
    lc_equipment_summary();
    owner = CLASS_WORK;
    entries = owner->choices.values;
    for (id = 0; id < LC_CLASS_COUNT; ++id) {
        u32 cost;
        if (!(LINE_FLAGS(CLASS_FLAGS(owner), id) & 0x80))
            continue;
        if (!CLASS_DISCOVERED(id))
            continue;
        entries[count] = id;
        cost = lc_equipment_cost(id);
        if (lc_goth < cost || lc_equipment_full(id))
            entries[count] |= LC_DISABLED_FLAG;
        ++count;
    }
    entries[count] = 0;
    owner->menu.count = count;
}
