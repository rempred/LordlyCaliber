/* Army category list, reconstructed from func_000BC0BC.
 * Mask 3 contributes the first two categories; every other nonzero mask
 * contributes only its lowest set bit. Preserve that rule for edited masks.
 */
#include "class_menu_config.h"
u16 army_org_build_unlocked_class_categories(void)
{
    ClassWorkspace *owner = CLASS_WORK;
    u32 id, seen = 0, count = 0;
#if LC_FAMILY_TABS
    {
        const u8 *tabs = owner->menu.images->tabs.category;
        u32 category;
        for (category = 1; category <= 255; ++category) {
            for (id = 1; id < LC_CLASS_COUNT; ++id) {
                u32 mask;
                if (!CLASS_DISCOVERED(id)) continue;
                mask = LINE_MASK(CLASS_MASKS(owner), id);
                if (tabs[id] ? tabs[id] == category :
                    category <= 8 && ((mask == 3 ? 3 : mask & (0U-mask)) & (1U << (category-1)))) {
                    owner->tabs.ids[count++] = category;
                    break;
                }
            }
        }
        owner->tabs.ids[count] = 0;
        return count;
    }
#else
    for (id = 1; id < LC_CLASS_COUNT; ++id) {
        u32 mask;
        if (!CLASS_DISCOVERED(id))
            continue;
        mask = LINE_MASK(CLASS_MASKS(owner), id);
        seen |= mask == 3 ? 3 : mask & (0U - mask);
    }
    for (id = 0; id < 8; ++id)
        if (seen & (1U << id))
            owner->tabs.ids[count++] = id + 1;
    /* Original scans a ninth byte occupied by the saved KSEG0 return address.
     * Explicitly preserve the resulting category 9 without counting it.
     */
    owner->tabs.ids[count] = 9;
    return count;
#endif
}
