#include "class_menu_config.h"
s32 army_org_get_class_category_mask(s32 id);
s32 army_org_get_class_change_family(s32 id);

s32 army_org_class_change_masks_compatible(s32 source, s32 target)
{
    u8 first = source, second = target;
    u16 mask = army_org_get_class_category_mask(first);
    u16 other = army_org_get_class_category_mask(second);
    if (mask == 8) {
        u32 family = army_org_get_class_change_family(first);
        return (family >> 16) == 5 &&
               (u16)army_org_get_class_change_family(second) == (u16)family;
    }
    return (mask == 1 || mask == 2) &&
           (first == second || (u16)army_org_get_class_change_family(first)) &&
           (mask & other) != 0;
}
