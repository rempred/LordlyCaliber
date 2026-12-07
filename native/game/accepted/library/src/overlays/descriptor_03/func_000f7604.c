#include "common/types.h"
#include "game/camera_f63_view.h"
#include "game/stage_map_draw.h"

extern void D_80080040(float *out, float *a, float *b);
extern void D_8007FFD0(float *v);
extern float *D_8007FEE0(float *out, float *a, float *b);
extern void D_80080190(float *v, float factor);
extern float D_8009CE20(float angle);
extern void D_800801D0(float *a, float *b);
extern void D_800800C0(float *out, float *a, float *b);
extern float hypotf(float x, float y);
extern float __builtin_sqrtf(float x);
#include "game/ovl03_terrain_height.h"
extern void func_000F3E90(int map, int width);

typedef struct {
    u16 width, depth;
    float minX, maxX, minY, maxY, minZ, maxZ;
} HeightGrid;
typedef struct { HeightGrid *grids[10]; u8 pad28[0x80]; } MapSlot;
extern MapSlot D_800E8328[];
extern u8 D_800E8354[][0xA8];

static inline void camera_ray(CamF63 *c, float x, float y, float w, float h, float *dir) {
    float fwd[3];
    float up[3];
    float right[3];
    D_80080040(fwd, c->at, c->eye);
    D_8007FFD0(fwd);
    D_8007FEE0(right, fwd, c->up);
    D_8007FFD0(right);
    D_8007FEE0(up, fwd, right);
    D_8007FFD0(up);
    D_80080190(fwd, 1.0f / D_8009CE20(c->fov * 0.5f / 360.0f * 6.2831855f));
    D_80080190(up, 2.0f * (y / h - 0.5f));
    D_80080190(right, 2.0f * ((x / w - 0.5f) * w / h));
    D_800801D0(fwd, up);
    D_800800C0(dir, fwd, right);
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
    camera_ray(view, x, y, 320.0f, 240.0f, dir);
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
    length = hypotf(dir[0], dir[2]);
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
