#include "class_menu_config.h"

u8 army_org_get_class_category_mask(s32 class_id)
{
    u32 id = (u8)class_id;
    u8 mask;
    if (id >= LC_CLASS_COUNT)
        mask = 0;
    else
        mask = LINE_MASK(CLASS_MASKS(CLASS_WORK), id);
    return mask;
}
