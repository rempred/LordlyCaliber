#include "game/battle_callbacks.h"

typedef struct ChildView ChildView;
typedef struct {
    void *field00;
    ChildView *active;
    u8 field08[0x10];
    ChildView *first;
    ChildView *second;
} ChildOwner;
struct ChildView {
    u8 field00[0x18];
    int handle;
    s16 position[3], position_offset[3];
    u8 field28[0x18];
    ChildOwner *owner;
    u8 field44[4];
    u16 pose;
};
typedef struct DrawImage DrawImage;
int func_001F3C00(void *, int, int, DrawImage *, int, int);
void func_002062D0(int, u8 *);
int func_0020C120(void *);
int func_001F5654(void *);

static inline void draw_relative(ChildView *relative, ChildView *child)
{
    signed char offsets[6];
    int pair;
    ChildOwner *owner;
    if ((relative != 0) & (child != 0)) {
        owner = child->owner;
        if (!func_0020C120(owner) || owner->active != child) {
            func_002062D0(child->handle, (u8 *)offsets);
            switch ((s16)(relative->pose - 1)) {
            case 0: case 1: case 2: case 3:
            case 12: case 13: case 14: case 15:
                pair = 0;
                break;
            case 4: case 5: case 6: case 7:
            case 16: case 17: case 18: case 19:
                pair = 2;
                break;
            default:
                pair = 4;
                break;
            }
            relative->position_offset[0] = child->position_offset[0];
            relative->position_offset[1] = child->position_offset[1];
            relative->position_offset[2] = child->position_offset[2];
            relative->position[0] = child->position[0];
            relative->position[1] = child->position[1];
            relative->position[2] = child->position[2];
            func_001F3C00(relative, 1, 1, 0, offsets[pair], -offsets[pair + 1]);
        }
    }
}

int func_001F7370(void *input)
{
    ChildView *child = input;
    ChildOwner *owner = child->owner;
    draw_relative(owner->second, child);
    func_001F5654(input);
    draw_relative(owner->first, child);
    return 0;
}
