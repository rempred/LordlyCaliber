#ifndef OB64_BATTLE_CHILD_SPRITE_H
#define OB64_BATTLE_CHILD_SPRITE_H

#include "game/battle_callbacks.h"

typedef struct ChildView ChildView;
typedef struct {
    void *field00;
    ChildView *active;
    u8 field08[0x10];
    ChildView *first;
    ChildView *second;
} ChildOwner;
typedef struct {
    u32 handle;
    u16 pose;
    u8 field06[4];
    s16 index;
    u8 field0C[0x44];
} ChildPose;

struct ChildView {
    u8 field00[0x18];
    int handle;
    s16 pos[3], rotation[3];
    u8 field28[0x18];
    ChildOwner *owner;
    ChildPose record;
    int amount;
};
typedef struct DrawImage DrawImage;
int func_001F3C00(void *, int, int, DrawImage *, int, int);
void func_002062D0(int, u8 *);
int battle_actor_secondary_class_is_10_25_or_123(void *);

typedef struct DrawObject DrawObject;
int func_001F6098(DrawObject *, DrawImage *, int, int);
void *battle_scene_get_cached_resource(int);
void func_0020C6C4(u8 *, int *, int *);

static inline void draw_relative(ChildView *relative, ChildView *child)
{
    signed char offsets[6];
    int pair;
    ChildOwner *owner;
    if ((relative != 0) & (child != 0)) {
        owner = child->owner;
        if (!battle_actor_secondary_class_is_10_25_or_123(owner) || owner->active != child) {
            func_002062D0(child->handle, (u8 *)offsets);
            switch ((s16)(relative->record.pose - 1)) {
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
            relative->rotation[0] = child->rotation[0];
            relative->rotation[1] = child->rotation[1];
            relative->rotation[2] = child->rotation[2];
            relative->pos[0] = child->pos[0];
            relative->pos[1] = child->pos[1];
            relative->pos[2] = child->pos[2];
            func_001F3C00(relative, 1, 1, 0, offsets[pair], -offsets[pair + 1]);
        }
    }
}

#endif
