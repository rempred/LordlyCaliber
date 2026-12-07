#include "game/battle_child_sprite.h"

int func_001F7828(void *input)
{
    ChildView *child = input;
    ChildOwner *owner = child->owner;
    ChildPose *record = &child->record;
    int previous, last;
    draw_relative(owner->second, child);
    func_0020C6C4((u8 *)record, &previous, &last);
    if (child->amount < 256) {
        record->index = previous;
        func_001F6098(input, func_001F0A9C(0x32219E), 0, 255 - (u8)child->amount);
        record->index = last;
        func_001F6098(input, func_001F0A9C(0x32219E), 1, 255 - (u8)child->amount);
    } else {
        func_001F3C00(input, 1, 1, 0, 0, 0);
    }
    draw_relative(owner->first, child);
    return 0;
}
