#include "game/resource_dispatcher.h"
#include "common/types.h"
#include "game/camera_f63_view.h"

extern float D_8022A798;
extern float D_8022A79C;
extern float D_8022A7A0;
extern float D_8022A78C;
extern float D_8022A790;
extern float D_8022A794;
extern CamF63 D_8022A778;
extern float D_801D0710;
extern float D_801D0720;
extern float D_801D072C;
extern float D_801D0704;
extern float D_801D0730;
extern float D_801D083C;
extern float D_801D0700;

void func_002AF6C0(void *source)
{
    s32 *input = source;
    float scaled[7];
    s32 index;

    for (index = 0; index < 7; index++) {
        scaled[index] = input[index] / 1000.0f;
    }
    D_8022A798 = scaled[0];
    D_8022A79C = scaled[1];
    D_8022A7A0 = scaled[2];
    D_8022A78C = scaled[3];
    D_8022A790 = scaled[4];
    D_8022A794 = scaled[5];
    D_8022A778.fov = scaled[6];
    D_801D0710 = scaled[6];
    D_801D0720 = scaled[3];
    D_801D072C = scaled[4];
    D_801D0704 = scaled[5];
    D_801D0730 = scaled[0];
    D_801D083C = scaled[1];
    D_801D0700 = scaled[2];
}
