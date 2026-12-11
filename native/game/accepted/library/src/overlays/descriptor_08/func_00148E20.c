#include "game/ovl08_marker_scene.h"
#include "game/ovl08_matrix_sprite.h"
#include "common/matrix_float.h"

typedef struct {
    u32 pad[2];
    u8 (*matrices)[64];
} MarkerMatrixBank;
extern MarkerMatrixBank *g_active_frame_buffers;
extern u16 D_800C4BE4, D_800E7A0E;
extern u8 *g_scenario_resource_containers[], D_800E7AC2, D_801FD0D4[];
extern CombatDrawCommand D_801FD0E8[];
extern const double D_801FD9A8, D_801FD9B0;
extern void func_000225d0(void *fixed, float left, float right, float bottom, float top, float near_clip,
                          float far_clip, float scale);
extern void func_00020d40(float matrix[4][4], float ex, float ey, float ez, float ax, float ay, float az,
                          float ux, float uy, float uz);
extern void func_00145D18(void);
extern float sinf(float angle), func_00020bf0(float angle);
extern void guMtxL2F(float matrix[4][4], void *fixed);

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
    pool = g_active_frame_buffers->matrices;
    D_801FDA5A = mode;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD0E8);
    D_801FDA64 = pool + next_matrix;
    func_000225d0(D_801FDA64, -160, 160, -120, 120, -1000, 1000, 1);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801FDA64++);
    func_00145D18();
    func_00145E18(mode);
    func_00020d40(view, camera->eye[0], camera->eye[1], camera->eye[2], camera->at[0], camera->at[1],
                  camera->at[2], camera->up[0], camera->up[1], camera->up[2]);
    half_angle = (camera->field_of_view / 2.0f) * D_801FD9A8 / D_801FD9B0;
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
        guMtxL2F(matrix, g_active_frame_buffers->matrices[D_800E7A0E]);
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
    D_800C4BE4 += D_801FDA64 - (g_active_frame_buffers->matrices + D_800C4BE4);
    resource_free(visible);
}
