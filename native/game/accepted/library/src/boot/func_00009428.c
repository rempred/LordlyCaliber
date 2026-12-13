#include "common/types.h"
#include "common/matrix_float.h"
#include "game/loader_2447a0_frame.h"
#include "game/boot_archive_record.h"

extern Loader244Frame *g_active_frame_buffers;
extern u16 D_800C4C24, D_800E7A0E;
extern ResourceNode28 *g_command_resource_root;
extern float __builtin_sqrtf(float);
void guMtxL2F(float matrix[4][4], void *fixed);

typedef struct {
    float x, y, z, w;
} Vector4;

u16 func_00009428(float matrix[4][4], const float point[3], float range)
{
    float origin[3];
    float dx, dy, dz, distance;
    mtx_apply_vec3(matrix, 0.0f, 0.0f, 0.0f, &origin[0], &origin[1], &origin[2]);
    dx = point[0] - origin[0];
    dy = point[1] - origin[1];
    dz = point[2] - origin[2];
    distance = __builtin_sqrtf(dx * dx + dy * dy + dz * dz);
    return ~(u32)((distance / range) * 65534.0f);
}

static inline void transform_point(float matrix[4][4], void *fixed, float x, float y, float z,
                                   float *out_x, float *out_y, float *out_z, float *out_w)
{
    guMtxL2F(matrix, fixed);
    *out_x = matrix[0][0] * x + matrix[1][0] * y + matrix[2][0] * z + matrix[3][0];
    *out_y = matrix[0][1] * x + matrix[1][1] * y + matrix[2][1] * z + matrix[3][1];
    *out_z = matrix[0][2] * x + matrix[1][2] * y + matrix[2][2] * z + matrix[3][2];
    *out_w = matrix[0][3] * x + matrix[1][3] * y + matrix[2][3] * z + matrix[3][3];
}

static s32 func_0000953C(float x, float y, float z)
{
    Vector4 local;
    float matrix[4][4];
    Vector4 projected;
    transform_point(matrix, g_active_frame_buffers->matrices[D_800C4C24], x, y, z,
                    &local.x, &local.y, &local.z, &local.w);
    transform_point(matrix, g_active_frame_buffers->matrices[D_800E7A0E], local.x, local.y, local.z,
                    &projected.x, &projected.y, &projected.z, &projected.w);
    return (s32)(projected.z * 16352.0f / projected.w) + 0x3fe0;
}

static u32 func_00009758(const u32 *words)
{
    u32 sum = 0, index;
    for (index = 0; index < 16; index++) {
        sum += *words++;
    }
    return sum;
}

static void func_00009780(void)
{
    g_command_resource_root = 0;
}
