#include "game/ovl08_marker.h"

void func_00147720(Ovl08Marker *marker)
{
    MapAnimation *anim;
    s32 alpha, mode;
    u32 flags = marker->unit->flags;
    if (!(flags & 1))
        return;
    if ((flags & 0x60000) != 0x40000)
        marker->flags |= 1;
    else
        marker->flags &= ~1;
    anim = &marker->animation;
    mode = 0;
    if (marker->unit->unit_kind == 1) {
        u32 bits = marker->unit->flags & 0x40;
        mode = bits == 0;
    }
    marker->animation.header.fields.mode = mode;
    marker->animation.header.fields.flags &= ~1;
    {
        u32 vis_flags = marker->unit->flags;
        if ((vis_flags & 0x28) || (!(vis_flags & 0x20) && marker->alpha))
            marker->animation.header.fields.flags |= 1;
        else {
            if ((marker->unit->flags & 0x11) == 1)
                anim->header.fields.flags |= 1;
        }
    }
    if ((marker->flags & 1) && ((anim->header.fields.step == 0) | (anim->header.fields.step == 2)))
        anim->header.fields.flags |= 2;
    else
        anim->header.fields.flags &= ~2;
    {
        s32 shade;
        if (marker->flags & 0x200) {
            shade = marker->red;
            shade -= 32;
            if (shade <= 100)
                shade = 100;
            marker->red = marker->green = marker->blue = shade;
        } else {
            shade = marker->red;
            shade += 64;
            if (shade >= 255)
                shade = 255;
            marker->red = marker->green = marker->blue = shade;
        }
    }
    if (marker->flags & 0x100) {
        anim->header.fields.flags |= 1;
        if (marker->flags & 0x80) {
            alpha = marker->alpha;
            alpha -= 32;
            if (alpha <= 0) {
                alpha = 0;
                marker->flags &= ~0x80;
            }
            marker->alpha = alpha;
        } else {
            alpha = marker->alpha;
            alpha += 32;
            if (alpha >= 255) {
                alpha = 255;
                marker->flags |= 0x80;
            }
            marker->alpha = alpha;
        }
    } else {
        alpha = marker->alpha;
        if (marker->unit->flags & 0x28) {
            if (alpha < 223)
                alpha += 32;
            else
                alpha = 255;
        } else {
            if (alpha > 64)
                alpha -= 32;
            else
                alpha = 0;
        }
        marker->alpha = alpha;
    }
    if (!marker->state) {
        u32 unit_flags = marker->unit->flags;
        if (!(unit_flags & 0x10)) {
            marker->state = 2;
            marker->step = 0;
        } else if (marker->flags & 0x400) {
            marker->state = 5;
            marker->step = 0;
        } else if (marker->flags & 0x800) {
            marker->state = 6;
            marker->step = 0;
        } else if ((unit_flags & 0x28) == 8) {
            marker->state = 4;
            marker->step = 0;
        } else if (unit_flags & 0x20000) {
            marker->state = 1;
            marker->step = 0;
        } else if (unit_flags & 0x80000) {
            marker->state = 3;
            marker->step = 0;
        }
    }
    D_801FD094[marker->state](marker);
}
