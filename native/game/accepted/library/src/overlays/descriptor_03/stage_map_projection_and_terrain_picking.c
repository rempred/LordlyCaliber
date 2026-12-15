/*
 * Build the map view frustum and project world points to screen coordinates.
 * Trace a screen ray into the terrain grid for cursor placement and
 * provide a separate intersection with the plane at Y = 0.
 */
#include "common/matrix_float.h"
#include "common/types.h"
#include "game/boot_euler_matrix.h"
#include "game/camera_f63_view.h"
#include "game/ovl03_map_draw.h"
#include "game/ovl03_terrain_height.h"
#include "game/ovl04_window_records.h"
#include "game/stage_map_draw.h"

typedef struct {
    u16 width, depth;
    float minX, maxX, minY, maxY, minZ, maxZ;
} HeightGrid;

typedef struct { HeightGrid *grids[10]; u8 pad28[0x80]; } MapSlot;

extern MapSlot D_800E8328[];
extern u8 D_800E8354[][0xA8];

void D_8007FFD0(f32 *v);
f32 *D_8007FEE0(f32 *out, f32 *a, f32 *b);
void D_80080040(f32 *out, f32 *a, f32 *b);
void D_80080190(f32 *v, f32 s);
f32 *D_8007FF70(f32 *out, f32 *v);
f32 func_0002d220(f32 x);
void D_800800C0(f32 *out, f32 *a, f32 *b);
void D_800801D0(f32 *a, f32 *b);
void D_80080150(f32 *a, f32 *b);
void D_8007FE50(f32 *dst, f32 *src);
f32 *D_80080080(f32 *out, f32 *a, f32 s);
extern float func_0002CB80(float x, float y);
extern float __builtin_sqrtf(float x);
extern void func_000F3E90(int map, int width);
f32 *D_80080020(f32 *v, f32 x, f32 y, f32 z);

void func_000f6810(f32 fov, f32 aspect, f32 *eye, f32 *at, f32 *up, f32 far, FrustumF63 *frustum) {
    f32 horizontal[3];
    f32 vertical[3];
    s32 axis;
    s32 corner;
    D_80080040(frustum->dir, at, eye);
    D_8007FFD0(frustum->dir);
    D_80080190(frustum->dir, far);
    D_8007FEE0(horizontal, up, frustum->dir);
    D_8007FFD0(horizontal);
    fov /= 360.0f;
    fov *= 3.1415927f;
    D_80080190(horizontal, far * func_0002d220(fov) * aspect);
    D_8007FF70(vertical, up);
    D_80080190(vertical, far * func_0002d220(fov));
    D_800800C0(frustum->corner[0], frustum->dir, horizontal);
    D_800801D0(frustum->corner[0], vertical);
    D_80080040(frustum->corner[1], frustum->dir, horizontal);
    D_800801D0(frustum->corner[1], vertical);
    D_80080040(frustum->corner[2], frustum->dir, horizontal);
    D_80080150(frustum->corner[2], vertical);
    D_800800C0(frustum->corner[3], frustum->dir, horizontal);
    D_80080150(frustum->corner[3], vertical);
    D_8007FFD0(D_8007FEE0(frustum->plane[0], frustum->corner[0], frustum->corner[1]));
    D_8007FFD0(D_8007FEE0(frustum->plane[1], frustum->corner[1], frustum->corner[2]));
    D_8007FFD0(D_8007FEE0(frustum->plane[2], frustum->corner[2], frustum->corner[3]));
    D_8007FFD0(D_8007FEE0(frustum->plane[3], frustum->corner[3], frustum->corner[0]));
    D_8007FE50(frustum->eye, eye);
    D_800801D0(frustum->corner[0], frustum->eye);
    D_800801D0(frustum->corner[1], frustum->eye);
    D_800801D0(frustum->corner[2], frustum->eye);
    D_800801D0(frustum->corner[3], frustum->eye);
    D_800801D0(frustum->dir, frustum->eye);
    for (axis = 0; axis < 3; axis++) {
        frustum->min[axis] = frustum->max[axis] = eye[axis];
    }
    for (corner = 0; corner < 4; corner++) {
        for (axis = 0; axis < 3; axis++) {
            if (frustum->min[axis] > frustum->corner[corner][axis]) {
                frustum->min[axis] = frustum->corner[corner][axis];
            }
            if (frustum->max[axis] < frustum->corner[corner][axis]) {
                frustum->max[axis] = frustum->corner[corner][axis];
            }
        }
    }
}

static inline f32 AbsF63(f32 v) {
    return v < 0.0f ? -v : v;
}

void func_000f6b10(void *camera, f32 *point, f32 *x, f32 *y) {
    CamF63 *view = camera;
    f32 perpendicular[3];
    f32 up[3];
    f32 right[3];
    f32 forward[3];
    f32 relative[3];
    f32 projection[3];
    f32 t;
    relative[0] = point[0] - view->eye[0];
    relative[1] = point[1] - view->eye[1];
    relative[2] = point[2] - view->eye[2];
    forward[0] = view->at[0] - view->eye[0];
    forward[1] = view->at[1] - view->eye[1];
    forward[2] = view->at[2] - view->eye[2];
    D_8007FFD0(forward);
    D_8007FEE0(right, view->up, forward);
    D_8007FEE0(up, forward, right);
    D_8007FFD0(up);
    D_8007FFD0(right);
    D_80080080(projection, forward, forward[0] * relative[0] + forward[1] * relative[1] + forward[2] * relative[2]);
    perpendicular[0] = relative[0] - projection[0];
    perpendicular[1] = relative[1] - projection[1];
    perpendicular[2] = relative[2] - projection[2];
    t = sinf(view->fov / 2.0f / 360.0f * 6.2831855f) / func_00020bf0(view->fov / 2.0f / 360.0f * 6.2831855f) *
        (forward[0] * relative[0] + forward[1] * relative[1] + forward[2] * relative[2]);
    t = AbsF63(t);
    *x = 160.0f - (perpendicular[0] * right[0] + perpendicular[1] * right[1] + perpendicular[2] * right[2]) * 120.0f / t;
    *y = 120.0f - (perpendicular[0] * up[0] + perpendicular[1] * up[1] + perpendicular[2] * up[2]) * 120.0f / t;
}

void func_000f6dc4(s32 slot, void *camera, f32 *point, s32 *x, s32 *y) {
    f32 sx;
    f32 sy;
    func_000f6b10(camera, point, &sx, &sy);
    *x = sx / 320.0f * (g_state_slot_records[slot].x2 - g_state_slot_records[slot].x + 1);
    *y = sy / 240.0f * (g_state_slot_records[slot].y2 - g_state_slot_records[slot].y + 1);
}

void func_000f6ebc(s32 slot, void *camera, f32 *point, f32 *x, f32 *y) {
    f32 sx;
    f32 sy;
    func_000f6b10(camera, point, &sx, &sy);
    *x = sx / 320.0f * (g_state_slot_records[slot].x2 - g_state_slot_records[slot].x + 1);
    *y = sy / 240.0f * (g_state_slot_records[slot].y2 - g_state_slot_records[slot].y + 1);
}

static void func_000f6fa8(s32 cam, s32 m, s32 pt, f32 *x, f32 *y) {
    CamF63 *view = (CamF63 *)cam;
    f32 *p = (f32 *)pt;
    f32 perpendicular[3];
    f32 up[3];
    f32 right[3];
    f32 forward[3];
    f32 relative[3];
    f32 projection[3];
    f32 w[3];
    f32 t;
    mtx_apply_vec3((f32 (*)[4])m, p[0], p[1], p[2], &w[0], &w[1], &w[2]);
    relative[0] = w[0] - view->eye[0];
    relative[1] = w[1] - view->eye[1];
    relative[2] = w[2] - view->eye[2];
    forward[0] = view->at[0] - view->eye[0];
    forward[1] = view->at[1] - view->eye[1];
    forward[2] = view->at[2] - view->eye[2];
    D_8007FFD0(forward);
    D_8007FEE0(right, view->up, forward);
    D_8007FEE0(up, forward, right);
    D_8007FFD0(up);
    D_8007FFD0(right);
    D_80080080(projection, forward, forward[0] * relative[0] + forward[1] * relative[1] + forward[2] * relative[2]);
    perpendicular[0] = relative[0] - projection[0];
    perpendicular[1] = relative[1] - projection[1];
    perpendicular[2] = relative[2] - projection[2];
    t = sinf(view->fov / 2.0f / 360.0f * 6.2831855f) / func_00020bf0(view->fov / 2.0f / 360.0f * 6.2831855f) *
        (forward[0] * relative[0] + forward[1] * relative[1] + forward[2] * relative[2]);
    t = AbsF63(t);
    *x = 160.0f - (perpendicular[0] * right[0] + perpendicular[1] * right[1] + perpendicular[2] * right[2]) * 120.0f / t;
    *y = 120.0f - (perpendicular[0] * up[0] + perpendicular[1] * up[1] + perpendicular[2] * up[2]) * 120.0f / t;
}

void func_000f728c(s32 slot, s32 camera, s32 matrix, s32 point, s32 *x, s32 *y) {
    f32 sx;
    f32 sy;
    func_000f6fa8(camera, matrix, point, &sx, &sy);
    *x = sx / 320.0f * (g_state_slot_records[slot].x2 - g_state_slot_records[slot].x + 1);
    *y = sy / 240.0f * (g_state_slot_records[slot].y2 - g_state_slot_records[slot].y + 1);
}

void func_000f738c(s32 slot, s32 camera, s32 matrix, s32 point, f32 *x, f32 *y) {
    f32 sx;
    f32 sy;
    func_000f6fa8(camera, matrix, point, &sx, &sy);
    *x = sx / 320.0f * (g_state_slot_records[slot].x2 - g_state_slot_records[slot].x + 1);
    *y = sy / 240.0f * (g_state_slot_records[slot].y2 - g_state_slot_records[slot].y + 1);
}

inline void func_000f7480(CamF63 *c, f32 x, f32 y, f32 w, f32 h, f32 *dir) {
    f32 forward[3];
    f32 up[3];
    f32 right[3];
    D_80080040(forward, c->at, c->eye);
    D_8007FFD0(forward);
    D_8007FEE0(right, forward, c->up);
    D_8007FFD0(right);
    D_8007FEE0(up, forward, right);
    D_8007FFD0(up);
    D_80080190(forward, 1.0f / func_0002d220(c->fov * 0.5f / 360.0f * 6.2831855f));
    D_80080190(up, 2.0f * (y / h - 0.5f));
    D_80080190(right, 2.0f * ((x / w - 0.5f) * w / h));
    D_800801D0(forward, up);
    D_800800C0(dir, forward, right);
    D_8007FFD0(dir);
}

int func_000f7604(int map, void *view, float x, float y, float *point)
{
    float dir[3], start[3], end[3];
    HeightGrid *grid = D_800E8328[map].grids[D_800E8354[map][0]];
    float sizeX = grid->maxX - grid->minX;
    float sizeY = grid->maxY - grid->minY;
    float sizeZ = grid->maxZ - grid->minZ;
    float length;
    func_000f7480(view, x, y, 320.0f, 240.0f, dir);
    if (dir[0] == 0.0f && dir[2] == 0.0f) {
        float vertical;
        if (dir[1] == 0.0f) return 0;
        if (point[0] < grid->minX || point[0] > grid->maxX ||
            point[2] < grid->minZ || point[2] > grid->maxZ) return 0;
        point[0] = ((CamF63 *)view)->eye[0];
        point[2] = ((CamF63 *)view)->eye[2];
        point[1] = func_000F315C(map, point[0], point[2]);
        vertical = dir[1];
        if ((vertical < 0.0f && point[1] < ((CamF63 *)view)->eye[1]) || (vertical > 0.0f && point[1] > ((CamF63 *)view)->eye[1])) return 1;
        return 0;
    }
    length = func_0002CB80(dir[0], dir[2]);
    D_80080190(dir, __builtin_sqrtf(sizeX * sizeX + sizeZ * sizeZ) / length);
    start[0] = ((((CamF63 *)view)->eye[0] - grid->minX) / sizeX) * (grid->width - 1);
    start[1] = ((((CamF63 *)view)->eye[1] - grid->minY) / sizeY) * 65279.0f;
    start[2] = ((((CamF63 *)view)->eye[2] - grid->minZ) / sizeZ) * (grid->depth - 1);
    end[0] = ((((CamF63 *)view)->eye[0] + dir[0] - grid->minX) / sizeX) * (grid->width - 1);
    end[1] = ((((CamF63 *)view)->eye[1] + dir[1] - grid->minY) / sizeY) * 65279.0f;
    end[2] = ((((CamF63 *)view)->eye[2] + dir[2] - grid->minZ) / sizeZ) * (grid->depth - 1);
    func_000F3E90(map, grid->width - 1);
    if (!func_000F3EB0(start[0], start[1], start[2], end[0], end[1], end[2], point)) {
        func_000f7b70(view, x, y, point);
        return 0;
    }
    point[0] = (point[0] / (grid->width - 1)) * sizeX + grid->minX;
    point[1] = (point[1] / 65279.0f) * sizeY + grid->minY;
    point[2] = (point[2] / (grid->depth - 1)) * sizeZ + grid->minZ;
    return 1;
}

s32 func_000f7b70(CamF63 *c, f32 x, f32 y, f32 *out) {
    f32 dir[3];
    f32 t;
    if (c->eye[1] == 0.0f) {
        D_8007FE50(out, c->eye);
        return 1;
    }
    func_000f7480(c, x, y, 320.0f, 240.0f, dir);
    if (!(c->eye[1] * dir[1] >= 0.0f)) {
        t = -c->eye[1] / dir[1];
        D_80080020(out, c->eye[0] + t * dir[0], 0.0f, c->eye[2] + t * dir[2]);
        return 1;
    }
    return 0;
}
