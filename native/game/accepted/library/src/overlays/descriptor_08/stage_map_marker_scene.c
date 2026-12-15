/*
 * Manage the stage map marker pool and per-unit requests.
 * Update facing and selection shading, project units through
 * Ovl08Camera and order visible markers for drawing.
 */
#include "common/matrix_float.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/boot_display_frame_buffers.h"
#include "game/map_unit.h"
#include "game/ovl08_effect_record.h"
#include "game/ovl08_marker_scene.h"
#include "game/ovl08_matrix_sprite.h"
#include "game/ovl08_sprite.h"
#include "game/ovl18_map_lookup.h"

u8 D_801FDA30;
u8 D_801FDA31;
s32 D_801FDA38;
Ovl08UnitRequest *D_801FDA3C;

typedef struct {
    s32 id;
    u16 flags;
    u8 unk06[5];
    u8 bB;
} MapEntry;

typedef struct {
    u32 flags;
    u8 unk04[0x6C];
    s32 unk70;
} Ovl08UnitArg;

typedef struct {
    u8 threshold, offset;
} OffsetFrame;

typedef struct {
    OffsetFrame frame[4];
} OffsetSequence;

typedef struct {
    Ovl08SceneUnit *unit;
    u8 pad_04[0x28];
    s32 field_2C;
    u8 pad_30[0x84];
    s32 field_B4;
    u8 kind, previous, timer, frame;
    s32 callback[2];
    union {
        s16 x;
        u8 bytes[2];
    } offset;
    s16 y;
    u8 field_C8;
} MarkerMotion;

typedef struct {
    void (*draw)(void *);
    void *transform;
    u8 alpha, side, group, variant, pulse;
} GroupSprite;

typedef struct Ovl08TileSprite Ovl08TileSprite;

extern u8 D_800E9C14;
extern u16 D_800C4BE4;
extern u16 D_800E7A0E;
extern u8 *g_scenario_resource_containers[];
extern u8 D_800E7AC2;

static s8 D_801FD0B0[][2] = { { 0, -1 }, { 0, 0 }, { 0, -1 }, { 0, 0 }, { 0, -1 }, { 0, 0 } };
static s8 D_801FD0BC[12] = { 0, 2, 3, 4, 4, 3, 2, 1, 0 };
static s8 D_801FD0C8[12] = { 0, 2, 3, 4, 4, 3, 2, 1, 0 };
static u8 D_801FD0D4[4] = { 5, 13, 24 };

static s16 sMarkerViewport[2][4] = { { 640, 480, 511, 0 }, { 640, 480, 511, 0 } };
static CombatDrawCommand D_801FD0E8[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xE200001C, 0x00552048 },
    { 0xE2001E01, 0x00000001 },
    { 0xE3001801, 0x00000040 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xD7000000, 0x00000000 },
    { 0xDC080008, (u32)sMarkerViewport },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static u32 sScenePadding[2] = { 0 };

static const OffsetSequence D_801FD9A0 = { { { 3, 1 }, { 3, 2 }, { 3, 3 }, { 8, 0 } } };
static const double sCameraAngles[] = {
    3.1415926, 180.0
};
static const u32 sAnglePadding[2] = { 0 };

float func_0002d3e0(float y, float x);
void func_0014A950(void);
void func_001462D0(void);
void func_0014CC8C(Ovl08Sprite *sprite);
void func_0014D050(Ovl08Sprite *sprite);
void func_0014D410(Ovl08Sprite *sprite);
void func_0014D7F0(Ovl08TileSprite *sprite);
void func_00146CB0(void *animation, void *marker);
void func_00145D9C(s32 callback);
void func_00145D3C(void);
void func_000225d0(void *fixed, float left, float right, float bottom, float top, float near_clip,
                          float far_clip, float scale);
void func_00020d40(float matrix[4][4], float ex, float ey, float ez, float ax, float ay, float az,
                          float ux, float uy, float uz);
void func_00145D18(void);
float sinf(float angle);
float func_00020bf0(float angle);
void guMtxL2F(float matrix[4][4], void *fixed);
void func_00145CF4(void);
void func_0014AA40(void);
void func_0014AA6C(void);
void func_00145B40(void);
void func_00145CB0(void);
void func_001466E4(u32 i);

inline MapEntry *func_00147B80(s32 id) {
    s32 pad;
    s32 i;
    MapEntry *r = ((void *)0);
    for (i = 0; i < D_801FDA32; i++) {
        if (D_801FDA34[i] != ((void *)0) && (s32)D_801FDA34[i]->unit == id) {
            r = (MapEntry *)D_801FDA34[i];
            break;
        }
    }
    return r;
}

static inline s32 func_001461D4(Ovl08UnitArg *u) {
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

void func_00147BDC(void *u) {
    s32 i;
    u32 k;
    MapEntry *e;
    u8 *p;
    for (i = 0; i < D_801FDA32; i++) {
        if (D_801FDA34[i] != ((void *)0) && (s32)D_801FDA34[i]->unit == (s32)u) {
            break;
        }
    }
    if (i < D_801FDA32) {
        e = (MapEntry *)D_801FDA34[i];
        p = (u8 *)e + 0x30;
        for (k = 0; k < 2; k++) {
            u8 *q = (u8 *)(k * 0x14 + (s32)p);
            q += 0x10;
            resource_free(((void **)q)[0]);
            resource_free(((void **)q)[1]);
        }
        resource_free(e);
        D_801FDA34[i] = ((void *)0);
        i = func_001461D4(u);
        D_801FDA3C[i].flags &= ~1;
    }
}

s32 func_00147D44(s32 id) {
    MapEntry *e = func_00147B80(id);
    if (e != ((void *)0)) {
        return e->bB;
    }
    return 0;
}

s32 func_00147DA0(s32 id) {
    s32 pad;
    s32 i;
    for (i = 0; i < D_801FDA32; i++) {
        if (D_801FDA34[i] != ((void *)0) && (s32)D_801FDA34[i]->unit == id) {
            break;
        }
    }
    if (i >= D_801FDA32) {
        for (;;) {
        }
    }
    return (D_801FDA34[i]->flags >> 6) & 1;
}

void func_00147E28(s32 id) {
    MapEntry *e = func_00147B80(id);
    if (e != ((void *)0)) {
        e->flags |= 0x400;
    }
}

void func_00147E94(s32 id) {
    s32 pad;
    s32 i;
    for (i = 0; i < D_801FDA32; i++) {
        if (D_801FDA34[i] != ((void *)0) && (s32)D_801FDA34[i]->unit == id) {
            break;
        }
    }
    if (i >= D_801FDA32) {
        for (;;) {
        }
    }
    D_801FDA34[i]->flags |= 0x800;
}

s32 func_00147F1C(s32 id) {
    s32 pad;
    s32 i;
    for (i = 0; i < D_801FDA32; i++) {
        if (D_801FDA34[i] != ((void *)0) && (s32)D_801FDA34[i]->unit == id) {
            break;
        }
    }
    if (i >= D_801FDA32) {
        for (;;) {
        }
    }
    return (*(u32 *)&D_801FDA34[i]->flags & 0xC000000) != 0;
}

void func_00147FA8(void)
{
    D_801FDA30 = 1;
}

void func_00147FB8(int unused0, int index) {
    int offset = index * sizeof(Ovl08UnitRequest);
    MapUnit *entry = g_map_unit_ptrs[index];
    Ovl08UnitRequest *request = (Ovl08UnitRequest *)(offset + (u32)D_801FDA3C);

    entry->flags |= 0x04000000U;
    request->flags |= 2;
}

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
                bzero(&motion->timer, 2);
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
    MapUnit **units = g_map_unit_ptrs;
    unit_count = g_map_unit_active_count;
    for (i = 0; i < unit_count; i++) {
        if (!(D_801FDA3C[i].flags & 1) && (units[i]->flags & 1)) {
            func_001479D0(units[i]);
            D_801FDA3C[i].flags |= 1;
            D_801FDA30 = 1;
        }
        if (D_801FDA3C[i].flags & 2) {
            MapUnit *unit = units[i];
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
            MapUnit *selected_unit = g_map_unit_ptrs[D_801F3658];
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

void func_00148864(s32 count, Ovl08Marker **visible)
{
    s32 i, j;
    Ovl08Marker *marker;
    {
        s32 i, j;
        Ovl08Marker *marker = 0;
        for (i = 0; i < count - 1; i++) {
            for (j = i + 1; j < count; j++) {
                s32 right = OVL08_PROJECTION(visible[j])->sort_key;
                s32 left = OVL08_PROJECTION(visible[i])->sort_key;
                if ((right == left && (u16)visible[j]->priority < (u16)visible[i]->priority) ||
                    right < left) {
                    marker = visible[j];
                    visible[j] = visible[i];
                    visible[i] = marker;
                }
            }
        }
        if (D_801F3658 != -1) {
            Ovl08SceneUnit *selected = (Ovl08SceneUnit *)g_map_unit_ptrs[D_801F3658];
            if (selected->target != -1 && (selected->flags & 0x204) == 4) {
                MapUnit *unit = g_map_unit_ptrs[selected->target];
                for (i = 0; i < count; i++) {
                    if (visible[i]->unit == unit) {
                        marker = visible[i];
                        break;
                    }
                }
                for (j = i + 1; j < count; j++)
                    visible[i++] = visible[j];
                if (i < count)
                    visible[i] = marker;
            }
            if (D_801F3658 != -1) {
                MapUnit *unit = g_map_unit_ptrs[D_801F3658];
                for (i = 0; i < count; i++) {
                    if (visible[i]->unit == unit) {
                        marker = visible[i];
                        break;
                    }
                }
                for (j = i + 1; j < count; j++)
                    visible[i++] = visible[j];
                if (i < count)
                    visible[i] = marker;
            }
        }
    }
    for (i = count - 1; i >= 0; i--) {
        s32 draw;
        marker = visible[i];
        if (!marker)
            continue;
        if ((marker->unit->flags & 0x21) == 0x21) {
            draw = 0;
            switch (((MarkerMotion *)marker)->kind) {
            case 0:
                break;
            case 0x10:
                draw = (s32)func_0014CC8C;
                break;
            case 0x20:
                draw = (s32)func_0014D050;
                break;
            case 0x30:
                draw = (s32)func_0014D7F0;
                break;
            case 0x40:
                draw = (s32)func_0014D410;
                break;
            }
            if (draw) {
                s32 *callback = ((MarkerMotion *)marker)->callback;
                func_00145DC8(callback, draw);
                func_00145DD0(callback, (s32)marker->transform);
                func_00145D9C((s32)callback);
            }
        }
        if (((MarkerMotion *)marker)->field_B4)
            func_00145D9C(((MarkerMotion *)marker)->field_B4);
        if ((marker->flags & 2) && (marker->unit->flags & 0x20)) {
            u8 *display = (u8 *)marker + 0x8C;
            if (marker->flags & 0x8000)
                display[0x18] = 1;
            else
                display[0x18] = 0;
            func_00145D9C((s32)(display + 8));
        }
        func_00146CB0(&marker->animation, marker);
        if (((MarkerMotion *)marker)->field_2C)
            func_00145D9C(((MarkerMotion *)marker)->field_2C);
    }
    func_00145D3C();
    if (D_800E9C14) {
        s32 i;
        u32 j;
        Ovl08Marker *marker;
        Ovl08Marker **batch;
        MapUnit *unit;
        i = (D_801FDA32 + 1) * sizeof(*visible);
        batch = resource_alloc(i);
        bzero(batch, i);
        unit = 0;
        for (i = 0; i < 10; i++) {
            LegionRecord *group = g_legion_records + i;
            u8 flash = 0;
            if (!(group->flags & 1))
                continue;
            for (j = 0; j < 5; j++) {
                u32 index = group->squads[j];
                s32 k, found;
                GroupSprite *sprite;
                if (index == 255)
                    continue;
                unit = g_map_unit_ptrs[index];
                if (j == 0 && (unit->flags & 0x4000))
                    flash = 1;
                found = 0;
                for (k = 0; k < count; k++) {
                    if (visible[k]->unit == unit) {
                        found = 1;
                        break;
                    }
                }
                if (!found)
                    continue;
                marker = visible[k];
                if (((MarkerMotion *)marker)->field_C8)
                    continue;
                sprite = (GroupSprite *)marker->callback;
                sprite->group = group->number;
                sprite->variant = group->move_type;
                sprite->side = !(unit->flags & 8);
                if (marker->flags & 0x2000)
                    sprite->alpha = marker->field_0c;
                else
                    sprite->alpha = marker->alpha;
                if (flash) {
                    u16 step = ((GroupSprite *)marker->callback)->pulse;
                    s32 alpha;
                    if ((step & 15) >= 8)
                        step = 7;
                    if (!(step & 0x80)) {
                        alpha = (step & 15) << 5;
                        if ((++step & 15) >= 8) {
                            step = (step - 1) | 0x80;
                            alpha = 255;
                        }
                    } else if (step & 15) {
                        alpha = (step & 15) << 5;
                        step--;
                    } else {
                        step &= 0x7F;
                        alpha = 0;
                    }
                    ((GroupSprite *)marker->callback)->pulse = step;
                    ((GroupSprite *)marker->callback)->alpha = alpha;
                }
                batch[k] = marker;
            }
        }
        if (unit) {
            for (i = 0; i < count; i++) {
                if (batch[i]) {
                    GroupSprite *sprite = (GroupSprite *)batch[i]->callback;
                    sprite->draw(sprite);
                }
            }
        }
        resource_free(batch);
    }
}

static __inline__ s32 marker_for_unit(MapUnit *selected_unit)
{
    s32 i;
    for (i = 0; i < D_801FDA32; i++) {
        if (D_801FDA34[i] && D_801FDA34[i]->unit == selected_unit)
            break;
    }
    if (i >= D_801FDA32)
        for (;;) {
        }
    return i;
}

void func_00148E20(u8 mode, Ovl08Camera *camera)
{
    float view[4][4];
    struct {
        float x, y, z;
        float w;
    } projected;
    float matrix[4][4];
    struct {
        float x, y, z;
        float w;
    } local;
    Ovl08Marker **visible = resource_alloc((D_801FDA32 + 1) * sizeof(*visible));
    Ovl08Marker *marker;
    float half_angle;
    s32 i, count;
    u8(*pool)[64];
    u16 next_matrix;
    next_matrix = D_800C4BE4;
    pool = ((u8 (*)[64])g_active_frame_buffers->matrix_slots);
    D_801FDA5A = mode;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD0E8);
    D_801FDA64 = pool + next_matrix;
    func_000225d0(D_801FDA64, -160, 160, -120, 120, -1000, 1000, 1);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801FDA64++);
    func_00145D18();
    func_00145E18(mode);
    func_00020d40(view, camera->eye[0], camera->eye[1], camera->eye[2], camera->at[0], camera->at[1],
                  camera->at[2], camera->up[0], camera->up[1], camera->up[2]);
    half_angle = (camera->field_of_view / 2.0f) * sCameraAngles[0] / sCameraAngles[1];
    count = 0;
    for (i = 0; i < D_801FDA32; i++) {
        Ovl08Projection *projection;
        Ovl08SceneUnit *unit;
        float extent, offset;
        s32 cell, row;
        u32 j;
        s32 tile;
        marker = D_801FDA34[i];
        if (!marker || !(marker->unit->flags & 1))
            continue;
        unit = OVL08_UNIT(marker);
        projection = OVL08_PROJECTION(marker);
        mtx_apply_vec3(view, unit->x, unit->y, unit->z, &projected.x, &projected.y, &projected.z);
        if (0.0f <= projected.z || projected.z <= -camera->far_clip)
            continue;
        extent = projected.z * sinf(half_angle);
        extent /= func_00020bf0(half_angle);
        extent = -extent;
        {
            float px, py;
            px = projected.x * 120.0f / extent;
            py = projected.y * 120.0f / extent;
            projection->x = px;
            projection->y = py;
        }
        if (!(-208.0f < projection->x && projection->x < 208.0f && projection->y < 136.0f &&
              -184.0f < projection->y))
            continue;
        projection->scale_y = projection->scale_x = -8.826717f / projected.z;
        {
            u8 *terrain;
            cell = OVL08_UNIT(marker)->cell;
            terrain = g_scenario_resource_containers[D_800E7AC2];
            row = cell / 64;
            cell = row * 1024 + (cell - row * 64) * 4;
            tile = terrain[cell];
        }
        marker->flags &= ~0x8000;
        for (j = 0; j < 3; j++) {
            if (tile == D_801FD0D4[j]) {
                marker->flags |= 0x8000;
                break;
            }
        }
        offset = (marker->flags & 0x8000) ? 0.15f : 0.0f;
        guMtxL2F(matrix, g_active_frame_buffers->matrix_slots[D_800E7A0E].matrix);
        OVL08_PROJECTION(marker)->depth =
            0x3FE0 + (s32)((matrix[0][2] * projected.x + matrix[1][2] * projected.y +
                            matrix[2][2] * (projected.z + offset) + matrix[3][2]) *
                           16352.0f /
                           (matrix[0][3] * projected.x + matrix[1][3] * projected.y +
                            matrix[2][3] * projected.z + matrix[3][3]));
        visible[count++] = marker;
    }
    visible[count] = 0;
    func_00020d40(matrix, camera->eye[0], 0, camera->eye[2], camera->at[0], 0, camera->at[2], camera->up[0],
                  camera->up[1], camera->up[2]);
    {
        s32 i;
        for (i = 0; i < count; i++) {
            Ovl08SceneUnit *unit;
            Ovl08Marker *marker = visible[i];
            unit = OVL08_UNIT(marker);
            {
                float x, z;
                x = (s32)(unit->x * 100.0f) / 100.0f;
                z = (s32)(unit->z * 100.0f) / 100.0f;
                local.x = x;
                local.z = z;
                mtx_apply_vec3(matrix, x, 0, z, &local.x, &local.y, &local.z);
            }
            OVL08_PROJECTION(marker)->sort_key = (s32)(local.z * 100.0f);
        }
    }
    if (D_801F3658 != -1 && D_801F3658 != D_801FDA38) {
        Ovl08Marker **group = resource_alloc((D_801FDA32 + 1) * sizeof(*group));
        Ovl08Marker *selected, *marker;
        s32 i;
        s32 n;
        MapUnit *selected_unit = g_map_unit_ptrs[D_801F3658];
        i = marker_for_unit(selected_unit);
        selected = D_801FDA34[i];
        for (i = 0, n = 0; i < D_801FDA32; i++) {
            marker = D_801FDA34[i];
            if (marker && (marker->unit->flags & 1) && marker != selected &&
                OVL08_PROJECTION(marker)->sort_key == OVL08_PROJECTION(selected)->sort_key) {
                group[n++] = marker;
            }
        }
        group[n++] = selected;
        for (i = 0; i < n; i++)
            group[i]->priority = i;
        resource_free(group);
        D_801FDA38 = D_801F3658;
    }
    if (count > 0)
        func_00148864(count, visible);
    D_800C4BE4 += D_801FDA64 - (((u8 (*)[64])g_active_frame_buffers->matrix_slots) + D_800C4BE4);
    resource_free(visible);
}

void func_001495D4(void)
{
    s32 i;
    resource_free(D_801FDA3C);
    func_00145CF4();
    resource_free(D_801FDA50);
    D_801FDA50 = 0;
    resource_free(D_801FDA5C);
    D_801FDA5C = 0;
    func_0014AA40();
    func_001459EC();
    for (i = 0; i < D_801FDA32; i++) {
        Ovl08Marker *entry = D_801FDA34[i];
        if (entry) {
            u32 part;
            MapAnimation *animation = &entry->animation;
            for (part = 0; part < 2; part++) {
                void **pair = (void **)(part * sizeof(MapFrameBuffer) + (s32)animation);
                pair += 4;
                resource_free(pair[0]);
                resource_free(pair[1]);
            }
            resource_free(entry);
        }
    }
    resource_free(D_801FDA34);
}

void func_001496F0(void) {
    s32 n;
    D_801FDA32 = 0x19;
    D_801FDA34 = resource_alloc(0x64);
    bzero(D_801FDA34, 0x64);
    D_801FDA31 = 0;
    D_801FDA30 = 0;
    D_801FDA38 = -1;
    func_00145B40();
    func_0014AA6C();
    D_801FDA58 = 0x1A;
    D_801FDA5C = resource_alloc(0x68);
    D_801FDA50 = resource_alloc(0x68);
    D_801FDA6A = 0;
    D_801FDA68 = 0;
    func_001466E4(0);
    func_00145CB0();
    n = g_map_unit_active_count * 4;
    D_801FDA3C = resource_alloc(n);
    bzero(D_801FDA3C, n);
}
