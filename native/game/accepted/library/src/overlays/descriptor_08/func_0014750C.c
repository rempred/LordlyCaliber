#include "game/ovl08_marker.h"

void func_0014750C(Ovl08Marker *marker)
{
    MapAnimation *anim = &marker->animation;
    typedef struct {
        u8 pad[0x20];
        float rotation;
    } RotationLayer;
    RotationLayer *layer = (RotationLayer *)((u8 *)marker + 0x68);
    switch (marker->step) {
    case 0:
        marker->flags |= 0x4000;
        /* fall through */
    case 1:
    case 2:
    case 5:
    case 6:
        marker->step++;
        break;
    case 3: {
        layer->rotation -= 16.0f;
        {
            float angle = layer->rotation;
            while (angle < 0)
                angle += 360;
            while (angle >= 360)
                angle -= 360;
            layer->rotation = angle;
            if (angle <= 270) {
                layer->rotation = 270;
                marker->step = 4;
            }
        }
        break;
    }
    case 4: {
        s32 mode = 0;
        if (marker->unit->unit_kind == 1) {
            u32 bits = marker->unit->flags & 0x40;
            mode = bits == 0;
        }
        anim->header.fields.mode = mode;
        anim->header.fields.class_id = func_001460B8(marker->unit, mode);
        marker->step++;
        break;
    }
    case 7:
        layer->rotation = 90;
        marker->step++;
        /* fall through */
    case 8: {
        layer->rotation -= 16.0f;
        if (layer->rotation <= 0) {
            layer->rotation = 0;
            marker->step = 9;
        } else {
            float angle = layer->rotation;
            while (angle >= 360.0f)
                angle -= 360.0f;
            layer->rotation = angle;
        }
        break;
    }
    case 9:
        marker->flags &= 0xB7FF;
        marker->state = 0;
        break;
    }
    anim->header.fields.flags |= 2;
}
