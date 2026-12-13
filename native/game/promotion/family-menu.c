/* Modified-game class menu. Addresses and layout are supplied by the exporter.
 * Families use a u16 identity and a u16 inherited behavior, packed in one word.
 * This replaces the complete Army menu builder, not individual instructions.
 */
#include "class_menu_config.h"

#if LC_CLASS_COUNT < 1 || LC_CLASS_COUNT > 256
#error Class IDs must fit their byte representation
#endif
#if LC_LIST_CAPACITY < LC_CLASS_COUNT + 1
#error The class list needs room for every class and its terminator
#endif
#if LC_DISABLED_FLAG < LC_CLASS_COUNT
#error The disabled flag overlaps a class ID
#endif

s32 army_org_can_change_class(s32 member, s32 target);

void army_org_build_class_change_list(void)
{
    ClassWorkspace *work = CLASS_WORK;
    const u32 *families = work->menu.data->family;
    u16 *entries = work->choices.values;
    u32 selected = work->menu.selected;
    u32 packed = selected < LC_CLASS_COUNT ? families[selected] : 0;
    u32 family = packed & 65535;
    u32 behavior = packed >> 16;
    u32 count = 0;
    u32 id;

    if (!family) {
        entries[count++] = selected | LC_DISABLED_FLAG;
    } else {
        for (id = 0; id < LC_CLASS_COUNT; ++id) {
            u32 entry;
            if ((families[id] & 65535) != family &&
                !(behavior == 1 && (id == 0x26 || id == 0x2B)) &&
                !(behavior == 2 && id == 0x26))
                continue;
            if (!CLASS_DISCOVERED(id))
                continue;
            entry = id;
            if (id == selected ||
                (behavior != 1 && behavior != 2 && behavior != 5) ||
                !(u8)army_org_can_change_class(work->menu.member, id))
                entry |= LC_DISABLED_FLAG;
            entries[count++] = entry;
        }
    }
    work->menu.count = count;
    entries[count] = 0;
}
