#include "game/ovl08_effect_record.h"
#include "game/ovl08_marker_scene.h"

typedef struct {
    u8 threshold, offset;
} OffsetFrame;
typedef struct {
    OffsetFrame frame[4];
} OffsetSequence;

typedef struct {
    Ovl08SceneUnit *unit;
    u8 pad_04[0xB4];
    u8 kind, previous, timer, frame;
    s32 callback[2];
    union {
        s16 x;
        u8 bytes[2];
    } offset;
    s16 y;
} MarkerMotion;

extern const s8 D_801FD0B0[][2], D_801FD0BC[], D_801FD0C8[];
extern const OffsetSequence D_801FD9A0;
extern float func_0002d3e0(float y, float x);
extern void func_0014A950(void);
extern void func_001462D0(void);

static __inline__ void update_motion(void)
{
    /* effect motion */
    {
        s32 index;
        for (index = 0; index < D_801FDA32; index++) {
            MarkerMotion *motion = (MarkerMotion *)D_801FDA34[index];
            if (!motion || !(motion->unit->flags & 1))
                continue;
            motion->kind = motion->unit->effect & 0xF0;
            if (((motion->kind != 0x40) & (motion->kind != 0x20)) &&
                (!motion->kind || !motion->unit->remaining)) {
                motion->unit->effect = 0;
                motion->previous = motion->kind = 0;
                continue;
            }
            if (motion->previous != motion->kind) {
                memset_00023780(&motion->timer, 2);
                motion->previous = motion->kind;
            }
            switch (motion->kind) {
            case 0x40:
                motion->offset.x = motion->y = 0;
                if (++motion->timer >= 32) {
                    motion->offset.x = D_801FD0B0[motion->frame][0];
                    motion->y = D_801FD0B0[motion->frame][1];
                    if (++motion->frame >= 6)
                        motion->timer = motion->frame = 0;
                }
                break;
            case 0x10:
                motion->offset.x = D_801FD0BC[motion->frame >> 1];
                if (++motion->frame >= 18) {
                    motion->frame = 0;
                    motion->unit->remaining--;
                }
                break;
            case 0x20:
                motion->offset.x = D_801FD0C8[motion->frame >> 1];
                if (++motion->frame >= 18) {
                    motion->frame = 0;
                    motion->unit->remaining--;
                }
                break;
            case 0x30: {
                OffsetSequence sequence = D_801FD9A0;
                if (++motion->timer >= sequence.frame[motion->frame].threshold) {
                    motion->timer = 0;
                    if (++motion->frame == 3)
                        motion->unit->remaining--;
                    if (motion->frame >= 4)
                        motion->frame = 0;
                }
                motion->offset.bytes[0] = sequence.frame[motion->frame].offset;
                break;
            }
            }
            if (((motion->kind != 0x40) & (motion->kind != 0x20)) && !motion->unit->remaining) {
                motion->unit->effect = 0;
            }
        }
    }
}

void func_00147FF4(Ovl08Camera *camera)
{
    s32 i, j, target, unit_count;
    float heading;
    Ovl08Marker *marker;
    DisplayUnit **units = g_map_unit_ptrs;
    unit_count = g_map_unit_active_count;
    for (i = 0; i < unit_count; i++) {
        if (!(D_801FDA3C[i].flags & 1) && (units[i]->flags & 1)) {
            func_001479D0(units[i]);
            D_801FDA3C[i].flags |= 1;
            D_801FDA30 = 1;
        }
        if (D_801FDA3C[i].flags & 2) {
            DisplayUnit *unit = units[i];
            Rec149 *effect;
            Ovl08UnitRequest *request;
            for (j = 0; j < D_801FDA32; j++) {
                if (D_801FDA34[j] && D_801FDA34[j]->unit == unit)
                    break;
            }
            if (j >= D_801FDA32)
                for (;;) {
                }
            effect = func_0014A7D8(5, (s32)D_801FDA34[j]);
            request = (Ovl08UnitRequest *)(i * sizeof(*request) + (u32)D_801FDA3C);
            *(u16 *)(effect->data + 2) = request->value;
            request->flags &= ~2;
        }
    }
    heading = func_0002d3e0(camera->at[2] - camera->eye[2], camera->at[0] - camera->eye[0]);
    heading = (heading * 180.0f / 3.1415927f + 180.0f) - 90.0f;
    {
        s32 index;
        for (index = 0; index < D_801FDA32; index++) {
            Ovl08Marker *marker;
            marker = D_801FDA34[index];
            if (marker && (marker->unit->flags & 1)) {
                MapAnimation *animation = &marker->animation;
                float angle = OVL08_UNIT(marker)->heading * 360.0f + heading;
                if (angle < 0.0f) {
                    s32 lower_bound = 0;
                    do {
                        angle += 360.0f;
                    } while (angle < lower_bound);
                }
                while (angle >= 360.0f)
                    angle -= 360.0f;
                animation->header.fields.direction = func_00145EB0(angle / 360.0f);
            }
        }
    }
    {
        s32 index;
        Ovl08Marker *marker;
        {
            for (index = 0; index < D_801FDA32; index++) {
                marker = D_801FDA34[index];
                if (marker && (marker->unit->flags & 1))
                    marker->flags &= ~0x300;
            }
        }
        if (D_801F3658 != -1) {
            DisplayUnit *selected_unit = g_map_unit_ptrs[D_801F3658];
            {
                for (index = 0; index < D_801FDA32; index++) {
                    marker = D_801FDA34[index];
                    if (marker && (marker->unit->flags & 1) && selected_unit != marker->unit) {
                        marker->flags |= 0x200;
                    }
                }
            }
        }
        target = -1;
        if (D_801F3658 != -1) {
            Ovl08SceneUnit *selected = (Ovl08SceneUnit *)g_map_unit_ptrs[D_801F3658];
            if ((selected->flags & 0x204) == 4 && selected->target != -1)
                target = selected->target;
        }
        {
            for (index = 0; index < D_801FDA32; index++) {
                marker = D_801FDA34[index];
                {
                    s32 no_target = -1;
                    s32 *scene_mode = &D_801F0DE0;
                    if (marker && (marker->unit->flags & 1)) {
                        if (marker->unit->flags & 0x800)
                            marker->flags |= 0x100;
                        else if (target != no_target && OVL08_UNIT(marker)->group == target) {
                            if (((*scene_mode) == 1) | ((*scene_mode) == 0x2A))
                                marker->flags &= ~0x200;
                        } else if ((*scene_mode) == 1) {
                            if (!(marker->unit->flags & 8)) {
                                if (target == no_target)
                                    marker->flags &= ~0x200;
                            }
                        }
                    }
                }
            }
        }
    }
    {
        s32 index;
        for (index = 0; index < D_801FDA32; index++) {
            Ovl08Marker *marker;
            marker = D_801FDA34[index];
            if (marker) {
                if (!(marker->unit->flags & 1))
                    marker->alpha = 0;
                else
                    func_00147720(marker);
            }
        }
    }
    func_0014A950();
    {
        s32 index;
        for (index = 0; index < D_801FDA32; index++) {
            Ovl08Marker *marker;
            marker = D_801FDA34[index];
            if (marker && (marker->unit->flags & 1))
                func_001469B0(&marker->animation, marker->animation.header.fields.state);
        }
    }
    func_001462D0();
    update_motion();
    D_801FDA31++;
}
