#include "game/scenario_1a9290.h"
#include "game/route_record.h"
#include "game/boot_command_stream.h"

typedef struct {
    float pad00[5], eye_x, field18, eye_z, target_x, field24, target_z;
} ScenarioCameraView;
extern ScenarioCameraView *D_8018F58C;
extern u8 D_80210219, D_8021E1EA, D_8021E382, D_801F0BD1, D_8021E3E0;
extern u8 D_801F105A[], D_801F0FE0, D_801F365D;
extern u16 D_8021E380, D_801F4020;
extern u16 *D_801F0CA0, *D_800C4BDC;
extern s32 D_801F0B94, D_801F0B98, D_801ED5B0, D_801F3618;
extern s32 D_801F0DE0, D_801F3658, D_801F0DE8;
extern void *D_801EB290, *D_801EB294, *D_801EB298, *D_801EB29C;
extern void *D_801EB2A0, *D_801EB2A4, *D_801EB2A8;
extern float D_801F3640[], D_801F3628[], D_801F3688[], D_801F36A8[], D_801F3A50[], D_801F4018[];
extern const double D_8021E320, D_8021E328;
extern u32 func_001A9290(s32, s32, u16 *, u8 *);
extern s32 func_001AF8F0(void);
extern void func_001AFB74(s8 slot), func_001ADD4C(u8 group), func_00147FA8(void);
extern float sinf(float), func_00020bf0(float);

void func_001B1070(void)
{
    float outputs[9];
    D_80210219 = 0x22;
    if (D_8021E1EA == 0) {
        if (func_001A9290(1, -1, &D_8021E380, &D_8021E382)) return;
        switch (D_8021E380) {
        case 21:
            if (D_801F105A[0] < 196) D_801F105A[0] += 60;
            else D_801F105A[0] = 255;
            break;
        case 22:
            func_001AFB74(func_001AF8F0());
            break;
        case 23:
            D_801F0B94 = 116;
            D_801F0B98 = 82;
            D_801ED5B0 = -1;
            D_801F3618 = D_8021E382;
            func_001ADD4C(D_8021E382);
            break;
        default: goto finish;
        }
        D_8021E1EA = 1;
        return;
    }
    switch (D_8021E380) {
    case 21:
        break;
    case 23:
        if ((*D_800C4BDC & (D_801F0CA0[0] | D_801F0CA0[1])) && D_8021E3E0 == 1) {
            D_8021E3E0 = 2;
            return;
        }
        if (D_8021E3E0 != 3) return;
        break;
    case 22:
        func_00147FA8();
        if (D_801F4020 < 176U && D_801F0BD1 == 0) {
            float dx, dz, sample_x, sample_z;
            ScenarioCameraView *camera;
            func_0011A9B8(D_801F4020 / 175.0f, outputs, outputs + 1, D_801F3640,
                          D_801F3628, D_801F3688, D_801F36A8, D_801F3A50, 5);
            camera = D_8018F58C;
            sample_z = outputs[1];
            sample_x = outputs[0];
            dx = camera->target_x - camera->eye_x;
            dz = camera->target_z - camera->eye_z;
            camera->target_x = (camera->target_x + sample_x) / 2.0f;
            camera->target_z = (camera->target_z + sample_z) / 2.0f;
            camera->eye_x = camera->target_x - dx;
            camera->eye_z = camera->target_z - dz;
            camera->eye_x = camera->target_x - sinf(D_801F4020 * D_8021E320 / D_8021E328) * D_801F4018[0];
            {
                ScenarioCameraView *next_camera = D_8018F58C;
                next_camera->eye_z = next_camera->target_z - func_00020bf0(D_801F4020 * D_8021E320 / D_8021E328) * D_801F4018[0];
            }
            D_801F4020++;
            return;
        }
        if (D_801F0BD1 < 64) {
            D_801F4020 = 0;
            D_801F0BD1++;
            return;
        }
        if (!(*D_800C4BDC & (D_801F0CA0[0] | D_801F0CA0[1]))) return;
        D_801F0BD1 = 0;
        D_801F0DE8 = 0;
        break;
    default:
        return;
    }
finish:
    if (D_801EB290) {
        boot_command_stream_resource_node_dispatch(0x0218E9B4, 20, -17);
        D_801EB290 = 0;
        D_801EB294 = 0;
        D_801EB298 = 0;
        D_801EB29C = 0;
        D_801EB2A0 = 0;
        D_801EB2A4 = 0;
        D_801EB2A8 = 0;
    }
    D_801F0DE0 = 3;
    D_801F3658 = -1;
    D_801F0FE0 = 2;
    D_8021E382 = 0;
    D_8021E380 = 0;
    D_8021E1EA = 0;
    D_801F0DE8 = 0;
    D_80210219 = 0x11;
    D_801F365D |= 1;
}
