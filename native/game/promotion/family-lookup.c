#include "class_menu_config.h"

/* High half is inherited behavior. Low half is the linked family identity. */
u32 army_org_get_class_change_family(int class_id)
{
    u8 id = class_id;
    return id < LC_CLASS_COUNT ? CLASS_WORK->menu.data->family[id] : 0;
}
