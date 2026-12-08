#include "common/types.h"
#include "game/stage_map_site.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_dialog_calls.h"

extern s32 D_801EACCC, D_801F0DE0;
extern void *D_8018F58C;
extern u32 *D_801F0D54;
extern u8 D_8018F481, D_801F365D;
extern u16 g_stage_clock_hour;
extern s32 func_0005c110(s32);
extern void func_0005c090(s32, s32);
extern void func_00131050(void);

void func_00120994(void)
{
    float point[3];
    s32 message = 0;
    if (D_801EACCC == 0) {
        if (D_8018F481 == 13 && !func_0005c110(14) && !(*D_801F0D54 & 0x10))
            goto finish;
        func_0012EA80(-1, point);
        func_0010D484(point[0], point[1], point[2], D_8018F58C, 0x33);
        ++D_801EACCC;
    } else if (D_801EACCC == 1) {
        if (D_8018F481 == 13 && !func_0005c110(14)) {
            message = 0x26B;
        } else if (D_8018F481 == 13 && func_0005c110(14)) {
            message = 0x26C;
        } else {
            s32 stage = D_8018F481;
            s32 offset;
            if ((u8)stage == 17) {
                message = 0x26D;
            } else {
                if ((u8)stage == 0x27)
                    offset = 0;
                else if ((u32)(stage - 0x2F) < 2 || (u32)(stage - 0x3C) < 2)
                    offset = 3;
                else
                    offset = 6;
                switch (g_stage_clock_hour) {
                case 13:
                    message = offset + 0x26E;
                    func_0005c090(0x25, 0);
                    break;
                case 16:
                    message = offset + 0x26F;
                    func_0005c090(0x25, 0);
                    break;
                case 18:
                    message = offset + 0x270;
                    func_0005c090(0x25, 0);
                    break;
                }
            }
        }
        func_00131050();
        func_000ec838(0, (u16)message, 160, 120, 160, 50, 125, 0, 0);
        ++D_801EACCC;
    } else if (func_000ec9ec(0) & 1) {
    finish:
        D_801F0DE0 = 0;
        D_801EACCC = 0;
        D_801F365D &= ~1;
    }
}
