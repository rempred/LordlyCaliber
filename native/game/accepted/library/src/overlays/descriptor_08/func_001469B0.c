#include "game/ovl08_marker.h"

static __inline__ s32 direction_for(MapAnimation *anim)
{
    s32 direction;
    if (anim->header.fields.class_id != 0x87)
        direction = anim->header.fields.direction;
    else
        direction = 8;
    return direction;
}

static __inline__ void select_pending(MapAnimation *anim, MapFrameBuffer *buffer)
{
    u8 direction = direction_for(anim);
    buffer->offset = D_801FCD2C[direction][anim->header.fields.step * 2 + 1] & 15;
    buffer->image = func_00145210(anim->header.fields.class_id, anim->header.fields.mode);
    buffer->palette = anim->header.fields.class_id == 0x87 ? 0 : anim->header.fields.palette;
    buffer->size = func_00145280(anim->header.fields.class_id);
}

void func_001469B0(MapAnimation *anim, u8 state)
{
    s32 changed;
    u8 *steps;
    switch (state) {
    case 1:
        break;
    case 2:
        anim->header.fields.state = 3;
        anim->active ^= 1;
        break;
    case 3:
        changed = 0;
        if (!(anim->header.fields.flags & 2))
            anim->header.fields.timer++;
        steps = D_801FCD2C[direction_for(anim)];
        if (anim->header.fields.timer >= steps[anim->header.fields.step * 2]) {
            anim->header.fields.step++;
            anim->header.fields.timer = 0;
            changed = 1;
            if (steps[anim->header.fields.step * 2] == 0 && steps[anim->header.fields.step * 2 + 1] == 255)
                anim->header.fields.step = 0;
        } else if (anim->last_class != anim->header.fields.class_id ||
                   anim->last_mode != anim->header.fields.mode ||
                   anim->last_palette != anim->header.fields.palette ||
                   anim->last_direction != anim->header.fields.direction) {
            changed = 2;
        }
        if (changed) {
            anim->pending = anim->active ^ 1;
            select_pending(anim, &anim->buffers[anim->pending]);
            if (changed == 1) {
                s16 last = D_801FDA68 - 1;
                if (last < 0)
                    last = D_801FDA58 - 1;
                if (D_801FDA6A == last) {
                    for (;;) {
                    }
                }
                ((MapAnimation **)D_801FDA5C)[D_801FDA6A++] = anim;
                if (D_801FDA6A >= D_801FDA58)
                    D_801FDA6A = 0;
            } else {
                if (--D_801FDA68 < 0)
                    D_801FDA68 = D_801FDA58 - 1;
                if (D_801FDA6A == D_801FDA68) {
                    for (;;) {
                    }
                }
                ((MapAnimation **)D_801FDA5C)[D_801FDA68] = anim;
            }
            anim->header.fields.state = 1;
        }
        anim->last_class = anim->header.fields.class_id;
        anim->last_mode = anim->header.fields.mode;
        anim->last_palette = anim->header.fields.palette;
        anim->last_direction = anim->header.fields.direction;
        break;
    }
}
