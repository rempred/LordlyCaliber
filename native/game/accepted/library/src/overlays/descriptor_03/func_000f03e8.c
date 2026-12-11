#include "game/ovl03_map_draw.h"
#include "common/types.h"
#include "common/matrix_float.h"


typedef struct {
    u8 pad00[0xC0];
    float (*matrices)[4][4];
    u8 padC4[0x60];
    u16 *matrixIndices;
} NodeMatrixState;


extern NodeMatrixState *D_801ABA58;
extern DynE *g_active_frame_buffers;
extern void *resource_alloc(u32 bytes);
extern float __builtin_sqrtf(float value);
extern void func_000287c0(void *matrix, float x, float y, float z,
                          float *outX, float *outY, float *outZ);
extern Tree0E *func_000f058c(Tree0E *root, Tree0E *node);

Tree0E *func_000f03e8(Tree0E *root, u16 kind, u32 value, u16 order,
                      u16 matrix, Camera *view)
{
    float origin[3];
    float x, y, z;
    DrawNode0E *node = resource_alloc(sizeof(DrawNode0E));
    if (kind == 10) {
        node->frame = 0;
        mtx_apply_vec3(D_801ABA58->matrices[matrix], 0, 0, 0,
                       &origin[0], &origin[1], &origin[2]);
    } else {
        node->frame = 1;
        func_000287c0(&g_active_frame_buffers->mtx[D_801ABA58->matrixIndices[matrix]], 0, 0, 0,
                      &origin[0], &origin[1], &origin[2]);
    }
    x = view->eye[0] - origin[0];
    y = view->eye[1] - origin[1];
    z = view->eye[2] - origin[2];
    node->dist = __builtin_sqrtf(x*x + y*y + z*z);
    node->c = value;
    node->key = order;
    node->m = matrix;
    node->link.left = 0;
    node->link.right = 0;
    return func_000f058c(root, &node->link);
}
