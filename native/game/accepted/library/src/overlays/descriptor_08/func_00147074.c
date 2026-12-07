#include "game/ovl08_marker.h"

#include "game/ovl08_effect_keys.h"
typedef struct {
    void **frames;
    u8 palette, frame, timer, pad;
    s32 callback[2];
    void *colors, *indices;
    u8 field_18, red, green, blue, alpha;
    float scale_x, scale_y;
} MarkerEffect;

extern Key145 D_801FCFC8[], D_801FD028[];
extern u8 D_801FCFC0[][2];
struct MapOverlaySprite;
extern void func_0014B8D0(struct MapOverlaySprite *sprite);

static __inline__ void init_effect(Ovl08Marker *marker)
{
    MarkerEffect *effect = (MarkerEffect *)marker->pad_8c;
    effect->frame = 0;
    marker->flags |= 0x4002;
    effect->palette = !(marker->unit->flags & 8);
    effect->frames = (void **)func_001459A4(effect->palette);
    func_00145DC8(effect->callback, (s32)func_0014B8D0);
    func_00145DD0(effect->callback, (s32)marker->transform);
    effect->red = effect->green = effect->blue = effect->alpha = 255;
    effect->scale_x = effect->scale_y = 1;
}

static __inline__ void advance_effect(MarkerEffect *effect)
{
    s32 lo, hi;
    if (++effect->frame >= 12)
        effect->frame = 0;
    lo = 0;
    hi = 2;
    while (lo < hi) {
        s32 mid = (lo + hi) / 2;
        if (effect->frame < D_801FCFC0[mid + 1][0])
            hi = mid;
        else
            lo = mid + 1;
    }
    effect->colors = effect->frames[D_801FCFC0[lo][1]];
    effect->indices = effect->frames[D_801FCFC0[lo][1] + 3];
}

void func_00147074(Ovl08Marker *marker)
{
    MarkerEffect *effect = (MarkerEffect *)marker->pad_8c;
    u8 *layer = (u8 *)marker + 0x68;
    s32 finished;
    switch (marker->step) {
    case 0:
        init_effect(marker);
        effect->timer = 0;
        marker->step = 1;
        /* fall through */
    case 1:
        if (layer[0x16] < 16)
            layer[0x16] = 0;
        else
            layer[0x16] -= 16;
        finished = func_00146F08((u8 *)effect, D_801FCFC8, 8, 20);
        advance_effect(effect);
        if (finished) {
            layer[0x16] = 0;
            marker->step = 4;
        }
        break;
    case 2:
        if (layer[0x16] >= 240)
            layer[0x16] = 255;
        else
            layer[0x16] += 16;
        finished = func_00146F08((u8 *)effect, D_801FD028, 9, 20);
        advance_effect(effect);
        if (finished) {
            layer[0x16] = 255;
            effect->alpha = 0;
            effect->frame = 0;
            marker->step = 5;
            marker->flags &= ~2;
        }
        break;
    case 3:
        init_effect(marker);
        marker->step = 4;
        /* fall through */
    case 4:
        layer[0x16] = 0;
        advance_effect(effect);
        effect->red = marker->red;
        effect->green = marker->green;
        effect->blue = marker->blue;
        effect->alpha = marker->alpha;
        if (!(marker->unit->flags & 0x20000)) {
            effect->timer = 0;
            marker->step = 2;
        } else
            marker->animation.header.fields.flags &= ~1;
        break;
    case 5:
        if (++effect->frame >= 4) {
            func_00145290(effect->frames);
            marker->state = 0;
            marker->flags &= 0xBFFD;
        }
        break;
    }
}
