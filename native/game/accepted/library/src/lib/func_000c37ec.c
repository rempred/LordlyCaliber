#include "common/types.h"

s32 func_000bbd50(s32);
s32 func_000bbd80(s32);

s32 func_000c37ec(s32 first_class, s32 second_class)
{
    s32 result;
    u8 class_a;
    u8 class_b;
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
