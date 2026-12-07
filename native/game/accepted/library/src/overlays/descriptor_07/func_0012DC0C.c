#include "common/bcopy.h"
#include "game/unit_record_lookup.h"
#include "game/runtime_unit_source.h"

extern RuntimeUnitSource *D_801F0CB0[];
extern unsigned char D_801969BA[][11], D_801977D8[];
void *resource_alloc(unsigned);
void *resource_free(void *);

int *func_0012DC0C(int *list, int include_members)
{
    int expanded_count, length, index, other_index;
    int *cursor, *scan;
    int *ordered;
    int unit_index, group;
    int count, best, selected = 0;
    RuntimeUnitSource *unit;

    if (list[0] == -1)
        return list;
restart:
    cursor = list;
    while (*cursor != -1) {
        unit = D_801F0CB0[*cursor++];
        if (include_members) {
            if (unit->flags & 0x40) {
                for (count = 0; count < 5; count++) {
                    group = D_801969BA[func_0012E968(unit)][count];
                    if (group == 255)
                        continue;
                    for (length = 0, scan = list; *scan != -1; length++, scan++)
                        if (*scan == group)
                            break;
                    if (*scan == -1 && (D_801F0CB0[group]->flags & 0x20)) {
                        ordered = resource_alloc((length + 2) * sizeof(int));
                        memcpy(list, ordered, (length + 1) * sizeof(int));
                        ordered[length] = group;
                        ordered[length + 1] = -1;
                        resource_free(list);
                        list = ordered;
                        goto restart;
                    }
                }
            }
        } else if ((unit->flags & 0xC0) == 0x40) {
            group = D_801969BA[func_0012E968(unit)][0];
            for (count = 0, scan = list; *scan != -1; count++, scan++)
                if (*scan == group)
                    break;
            if (*scan == -1) {
                ordered = resource_alloc((count + 2) * sizeof(int));
                memcpy(list, ordered, (count + 1) * sizeof(int));
                ordered[count] = group;
                ordered[count + 1] = -1;
                resource_free(list);
                list = ordered;
                goto restart;
            }
        }
    }
    for (expanded_count = 0; list[expanded_count] != -1; expanded_count++) {}
    ordered = resource_alloc((expanded_count + 1) * sizeof(int));
    for (count = 0; ; count++) {
        best = 30000;
        for (index = 0; (unit_index = list[index]) != -1; index++) {
            if (unit_index == -2)
                continue;
            unit = D_801F0CB0[unit_index];
            if ((unit->flags & 0xC0) == 0x40) {
                for (other_index = 0; list[other_index] != -1; other_index++) {
                    RuntimeUnitSource *other;
                    if (list[other_index] == -2)
                        continue;
                    other = D_801F0CB0[list[other_index]];
                    if ((other->flags & 0x80) && func_0012E968(other) == func_0012E968(unit))
                        break;
                }
                if (list[other_index] != -1)
                    continue;
            }
            unit_index = D_801977D8[unit_index];
            if (unit_index < best) {
                best = unit_index;
                selected = index;
            }
        }
        if (best == 30000)
            break;
        ordered[count] = list[selected];
        list[selected] = -2;
        unit = D_801F0CB0[ordered[count]];
        if (unit->flags & 0x80) {
            group = func_0012E968(unit);
            for (;;) {
                best = 30000;
                for (index = 0; (unit_index = list[index]) != -1; index++) {
                    if (unit_index == -2)
                        continue;
                    unit = D_801F0CB0[unit_index];
                    if (!(unit->flags & 0x40) || func_0012E968(unit) != group)
                        continue;
                    unit_index = D_801977D8[unit_index];
                    if (unit_index < best) {
                        best = unit_index;
                        selected = index;
                    }
                }
                if (best == 30000)
                    break;
                ordered[++count] = list[selected];
                list[selected] = -2;
            }
        }
    }
    ordered[count] = -1;
    resource_free(list);
    return ordered;
}
