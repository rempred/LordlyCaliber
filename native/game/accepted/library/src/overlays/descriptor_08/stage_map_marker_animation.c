/*
 * Choose a squad marker's class and facing and advance its animation.
 * Batch pending MapAnimation frames by image and offset, switch
 * buffers and dispatch the marker's current effect state.
 */
#include "common/types.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/ovl08_class_selection.h"
#include "game/ovl08_effect_keys.h"
#include "game/ovl08_marker.h"

struct MapOverlaySprite;

typedef struct {
    u32 flags;
    u8 unk04[0x6C];
    s32 unk70;
} Ovl08UnitArg;

typedef struct { u16 v[3]; } U16x3;

typedef struct {
    void **frames;
    u8 palette, frame, timer, pad;
    s32 callback[2];
    void *colors, *indices;
    u8 field_18, red, green, blue, alpha;
    float scale_x, scale_y;
} MarkerEffect;

u16 D_801FDA60;

extern u8 D_80187C59[][0x48];
extern s32 D_801F3658;

static u8 D_801FCFC0[][2] = { { 0, 0 }, { 4, 1 }, { 8, 2 }, { 0, 0 } };

static Key145 D_801FCFC8[] = {
    { 0, { 0 }, 0.0f, 0.0f },
    { 3, { 0 }, 0.2f, 0.3f },
    { 5, { 0 }, 0.4f, 0.6f },
    { 7, { 0 }, 0.6f, 0.8f },
    { 8, { 0 }, 0.8f, 1.2f },
    { 10, { 0 }, 1.0f, 1.4f },
    { 12, { 0 }, 1.0f, 1.2f },
    { 14, { 0 }, 1.0f, 1.0f },
};

static Key145 D_801FD028[] = {
    { 0, { 0 }, 1.0f, 1.0f },
    { 5, { 0 }, 1.0f, 0.9f },
    { 6, { 0 }, 1.0f, 0.8f },
    { 7, { 0 }, 1.0f, 0.6f },
    { 8, { 0 }, 1.0f, 0.3f },
    { 9, { 0 }, 1.0f, 0.3f },
    { 11, { 0 }, 1.0f, 0.3f },
    { 13, { 0 }, 1.0f, 0.3f },
    { 14, { 0 }, 1.0f, 0.0f },
};

void (*D_801FD094[])(Ovl08Marker *marker) = {
    func_001497D0,
    func_00147074,
    func_001497D8,
    func_00149888,
    func_00149954,
    func_00149A10,
    func_0014750C,
};

static const u32 sDirectionPadding[2] = { 0 };
static const double sDirectionBounds[] = {
    0.9375, 0.0625, 0.1875, 0.1875, 0.3125, 0.3125, 0.4375, 0.4375,
    0.5625, 0.5625, 0.6875, 0.6875, 0.8125, 0.8125, 0.9375
};
static const U16x3 D_801FD958 = { { 4, 6, 8 } };
static const u16 sFramePadding = 0;

void func_00145D9C(s32 v);
void func_0014B8D0(struct MapOverlaySprite *sprite);

#define FRAME_AT(row) ((MapFrameBuffer *)((row) + 0x10))

s32 func_00145EB0(float angle)
{
    double boundary = sDirectionBounds[0];
    if (boundary <= angle || angle < (boundary = sDirectionBounds[1])) {
        return 2;
    }
    if (boundary <= angle) {
        boundary = sDirectionBounds[2];
        if (angle < boundary) {
            return 3;
        }
    } else {
        boundary = sDirectionBounds[3];
    }
    if (boundary <= angle) {
        boundary = sDirectionBounds[4];
        if (angle < boundary) {
            return 4;
        }
    } else {
        boundary = sDirectionBounds[5];
    }
    if (boundary <= angle) {
        boundary = sDirectionBounds[6];
        if (angle < boundary) {
            return 5;
        }
    } else {
        boundary = sDirectionBounds[7];
    }
    if (boundary <= angle) {
        boundary = sDirectionBounds[8];
        if (angle < boundary) {
            return 6;
        }
    } else {
        boundary = sDirectionBounds[9];
    }
    if (boundary <= angle) {
        boundary = sDirectionBounds[10];
        if (angle < boundary) {
            return 7;
        }
    } else {
        boundary = sDirectionBounds[11];
    }
    if (boundary <= angle) {
        boundary = sDirectionBounds[12];
        if (angle < boundary) {
            return 0;
        }
    } else {
        boundary = sDirectionBounds[13];
    }
    if (boundary <= angle && angle < sDirectionBounds[14]) {
        return 1;
    }
    return 0;
}

int func_00146094(void *record) {
    int masked_value;
    int result;

    result = 0;
    if (((MapUnit *)record)->unit_kind == 1) {
        masked_value = ((MapUnit *)record)->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER;
        result = masked_value == 0;
    }
    return result;
}

s32 func_001460B8(MapUnit *unit, s32 mode)
{
    u8 group = unit->squad_index;
    u8 member = D_801971F2[group].members[0];
    u8 primary, fallback, alternate;
    s32 selected;
    if (unit->flags & MAP_UNIT_FLAG_PLAYER) {
        if (group >= 30)
            goto other;
        primary = g_player_character_records[member].record.primary_class_id;
        fallback = g_player_character_records[member].record.secondary_class_id;
    } else {
    other:
        primary = g_scenario_character_records[member].primary_class_id;
        fallback = g_scenario_character_records[member].secondary_class_id;
    }
    alternate = D_80187C59[primary][0];
    if (alternate == 0) {
        selected = primary;
        if (selected != fallback)
            selected = fallback;
    } else {
        selected = primary;
        if (alternate != fallback)
            selected = fallback;
    }
    if (selected >= 0xAA)
        selected = fallback;
    if (func_00145210(selected, mode) == -1)
        selected = fallback;
    return selected;
}

s32 func_001461D4(Ovl08UnitArg *u) {
    s32 n = g_map_unit_active_count;
    s32 i;
    for (i = 0; i < n; i++) {
        if (g_map_unit_ptrs[i] == (MapUnit *)u) {
            return i;
        }
    }
    for (;;) {
    }
}

void func_0014621C(u8 *source, u8 *image, u8 *record)
{
    ovl08_copy_frame(source, image, (MapFrameBuffer *)record);
}

static __inline__ MapFrameBuffer *pending_buffer(MapAnimation *anim)
{
    return &anim->buffers[anim->pending];
}

static __inline__ s32 collect_batch(void)
{
    s32 queued = 0, count = 0;
    MapAnimation **batch;

    while (D_801FDA68 != D_801FDA6A && queued < (s16)D_801FDA60) {
        MapAnimation *anim = ((MapAnimation **)D_801FDA5C)[D_801FDA68++];
        s32 i, found;
        if (D_801FDA68 >= D_801FDA58)
            D_801FDA68 = 0;
        found = 0;
        for (i = 0; i < D_801FDA32; i++) {
            Ovl08Marker *marker = D_801FDA34[i];
            if (marker && &marker->animation == anim) {
                found = 1;
                break;
            }
        }
        if (found) {
            MapFrameBuffer *buffer = pending_buffer(anim);
            if (buffer->image == buffer->last_image && buffer->offset == buffer->last_offset &&
                buffer->palette == buffer->last_palette && buffer->size == buffer->last_size) {
                func_001469B0(anim, 2);
            } else {
                ((MapAnimation **)D_801FDA50)[count++] = anim;
                queued++;
            }
        }
    }
    batch = D_801FDA50;
    batch[count] = 0;
    return count;
}

void func_001462D0(void)
{
    s32 count = collect_batch();
    s32 i;
    s32 last_image, last_offset;
    u8 *image, *source;
    MapAnimation **batch = D_801FDA50;
    if (count <= 0)
        return;
    {
        s32 row, candidate, limit;
        MapAnimation **sorted;
        /* The last entry is a candidate for every preceding row. */
        for (row = 0, limit = count - 1; row < limit; ++row, limit = count - 1) {
            sorted = batch;
            limit = count;
            for (candidate = row + 1; candidate < limit; candidate++) {
                MapFrameBuffer *right = pending_buffer(sorted[candidate]);
                MapFrameBuffer *left = pending_buffer(sorted[row]);
                if ((right->image == left->image && right->offset < left->offset) ||
                    right->image < left->image) {
                    MapAnimation *swap = sorted[candidate];
                    sorted[candidate] = sorted[row];
                    sorted[row] = swap;
                }
            }
        }
    }
    image = source = 0;
    last_offset = -1;
    last_image = -1;
    for (i = 0; i < count; i++) {
        MapAnimation *anim = ((MapAnimation **)D_801FDA50)[i];
        MapFrameBuffer *buffer = pending_buffer(anim);
        if (last_image != buffer->image) {
            if (image)
                func_00145290(image);
            last_offset = -1;
            image = func_0014595C(buffer->image);
            last_image = buffer->image;
        }
        if (last_offset != buffer->offset) {
            if (source)
                func_00145290(source);
            source = func_00145914(buffer->image + buffer->offset);
            last_offset = buffer->offset;
        }
        ovl08_copy_frame(source, image, buffer);
        func_001469B0(((MapAnimation **)D_801FDA50)[i], 2);
    }
    if (image)
        func_00145290(image);
    if (source)
        func_00145290(source);
}

void func_001466E4(u32 i) {
    U16x3 t = D_801FD958;
    if (i >= 3) {
        i = 0;
    }
    D_801FDA60 = t.v[i];
}

static __inline__ s32 direction_from_word(MapAnimation *anim)
{
    const MapAnimationHeaderWord *header = &anim->header.word;
    s32 direction;
    /* The class occupies byte two of the big-endian header. */
    if ((u8)(*header >> 40) != 0x87)
        direction = anim->header.fields.direction;
    else
        direction = 8;
    return direction;
}

static __inline__ void select_pending_from_word(MapAnimation *anim, MapFrameBuffer *buffer)
{
    u8 direction = direction_from_word(anim);
    buffer->offset = D_801FCD2C[direction][anim->header.fields.step * 2 + 1] & 15;
    buffer->image = func_00145210(anim->header.fields.class_id, anim->header.fields.mode);
    buffer->palette = anim->header.fields.class_id == 0x87 ? 0 : anim->header.fields.palette;
    buffer->size = func_00145280(anim->header.fields.class_id);
}

void func_00146730(MapAnimation *anim, void *transform, s32 palette, s32 class_id, s32 direction, s32 mode)
{
    u32 i;

    bzero(anim, 4);
    anim->last_class = anim->header.fields.class_id = class_id;
    anim->last_palette = anim->header.fields.palette = palette;
    anim->last_mode = anim->header.fields.mode = mode;
    anim->last_direction = anim->header.fields.direction = direction;
    for (i = 0; i < 2; i++) {
        u8 *row = (u8 *)anim + i * sizeof(MapFrameBuffer);
        MapFrameBuffer *buffer;
        u32 size;
        u8 *image, *source;
        switch (func_00145280(anim->header.fields.class_id)) {
        case 0:
            size = 0x400;
            break;
        case 1:
            size = 0x780;
            break;
        default:
            for (;;) {
            }
        }
        FRAME_AT(row)->colors = resource_alloc(size * 2);
        FRAME_AT(row)->indices = resource_alloc(size / 2);
        buffer = FRAME_AT(row);
        select_pending_from_word(anim, buffer);
        FRAME_AT(row)->last_image = FRAME_AT(row)->image;
        FRAME_AT(row)->last_offset = FRAME_AT(row)->offset;
        FRAME_AT(row)->last_palette = FRAME_AT(row)->palette;
        FRAME_AT(row)->last_size = FRAME_AT(row)->size;
        image = func_0014595C(FRAME_AT(row)->image);
        source = func_00145914(FRAME_AT(row)->image + FRAME_AT(row)->offset);
        ovl08_copy_frame(source, image, FRAME_AT(row));
        func_00145290(image);
        func_00145290(source);
    }
    func_00145DC8(anim->callback, (s32)func_0014B0A8);
    func_00145DD0(anim->callback, (s32)transform);
    anim->draw_data[11] = anim->draw_data[12] = anim->draw_data[13] = anim->draw_data[14] = 255;
    *(float *)(anim->draw_data + 0x18) = 0;
    *(float *)(anim->draw_data + 0x10) = *(float *)(anim->draw_data + 0x14) = 1;
    anim->header.fields.state = 3;
}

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

typedef struct {
    u8 pad_00[8];
    u16 *colors;
    u8 *indices;
    s8 mode;
    u8 flags;
    s8 size;
    u8 red, green, blue, alpha;
} MarkerDrawData;

void func_00146CB0(void *animationView, void *markerView)
{
    MapAnimation *animation = animationView;
    Ovl08Marker *marker = markerView;
    u8 *table;
    u16 flags;
    u8 bits;
    MarkerDrawData *draw;

    if (animation->header.fields.flags & 1) {
        flags = marker->flags;
        draw = (MarkerDrawData *)animation->callback;
        if (flags & 8) {
            if (flags & 0x10) {
                draw->mode = 3;
            } else {
                draw->mode = 2;
            }
        } else if (flags & 0x8000) {
            draw->mode = 1;
        } else {
            draw->mode = 0;
        }
        if (!(marker->flags & 0x4000)) {
            draw->red = marker->red;
            draw->green = marker->green;
            draw->blue = marker->blue;
            draw->alpha = marker->alpha;
        }
        draw->colors = animation->buffers[animation->active].colors;
        draw->indices = animation->buffers[animation->active].indices;
        draw->size = func_00145280(animation->header.fields.class_id);
        table = D_801FCD2C[animation->header.fields.direction];
        bits = draw->flags & 0xF8;
        draw->flags = bits;
        if (table[animation->header.fields.step * 2 + 1] & 0x80) {
            draw->flags = bits | 1;
        }
        if (table[animation->header.fields.step * 2 + 1] & 0x40) {
            draw->flags |= 2;
        }
        if (D_801F3658 != -1 && marker->unit == g_map_unit_ptrs[D_801F3658]) {
            draw->flags |= 4;
        }
        func_00145D9C((s32)draw);
    }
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

void func_00146E54(u8 *record)
{
    advance_effect((MarkerEffect *)record);
}

s32 func_00146F08(u8 *record, Key145 *keys, u8 count, u8 endTime) {
    u8 time = ++((MarkerEffect *)record)->timer;
    s32 lo = 0;
    s32 hi = count - 1;
    s32 done = time >= endTime;
    while (lo < hi) {
        s32 mid = (lo + hi) / 2;
        s32 next = mid + 1;
        if (time < keys[next].t) {
            hi = mid;
        } else {
            lo = next;
        }
    }
    hi = lo + 1;
    if (lo == count - 1) {
        ((MarkerEffect *)record)->scale_x = keys[lo].x;
        ((MarkerEffect *)record)->scale_y = keys[lo].y;
    } else {
        ((MarkerEffect *)record)->scale_x = keys[lo].x + (keys[hi].x - keys[lo].x) * (float)(((MarkerEffect *)record)->timer - keys[lo].t) / (float)(keys[hi].t - keys[lo].t);
        ((MarkerEffect *)record)->scale_y = keys[lo].y + (keys[hi].y - keys[lo].y) * (float)(((MarkerEffect *)record)->timer - keys[lo].t) / (float)(keys[hi].t - keys[lo].t);
    }
    return done;
}

static __inline__ void init_effect(Ovl08Marker *marker)
{
    MarkerEffect *effect = (MarkerEffect *)marker->pad_8c;
    effect->frame = 0;
    marker->flags |= 0x4002;
    effect->palette = !(marker->unit->flags & MAP_UNIT_FLAG_PLAYER);
    effect->frames = (void **)func_001459A4(effect->palette);
    func_00145DC8(effect->callback, (s32)func_0014B8D0);
    func_00145DD0(effect->callback, (s32)marker->transform);
    effect->red = effect->green = effect->blue = effect->alpha = 255;
    effect->scale_x = effect->scale_y = 1;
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
            u32 bits = marker->unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER;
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
        u32 bits = marker->unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER;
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

static __inline__ s32 unit_index(MapUnit *unit)
{
    s32 i;
    s32 count = g_map_unit_active_count;
    MapUnit **units = g_map_unit_ptrs;
    for (i = 0; i < (s32)count; i++) {
        if (units[i] == unit)
            return i;
    }
    for (;;) {
    }
}

void func_001479D0(MapUnit *unit)
{
    Ovl08Marker *marker = resource_alloc(0xDC);
    s32 slot, i, palette, direction;
    s32 mode;
    bzero(marker, 0xDC);
    for (slot = 0; slot < D_801FDA32; slot++) {
        if (!D_801FDA34[slot])
            break;
    }
    mode = 0;
    palette = !(unit->flags & MAP_UNIT_FLAG_PLAYER);
    direction = func_00145EB0(unit->angle);
    if (unit->unit_kind == 1) {
        u32 bits = unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER;
        mode = bits == 0;
    }
    func_00146730(&marker->animation, marker->transform, palette, func_001460B8(unit, mode), direction,
                  mode);
    if (unit->flags & 0x20000) {
        marker->state = 1;
        marker->step = 3;
    }
    marker->red = marker->green = marker->blue = marker->alpha = 255;
    marker->alpha = 0;
    marker->unit = unit;
    marker->priority = g_map_unit_active_count - unit_index(unit);
    func_00145DC8(marker->callback, (s32)func_0014C59C);
    func_00145DD0(marker->callback, (s32)marker->transform);
    D_801FDA34[slot] = marker;
}
