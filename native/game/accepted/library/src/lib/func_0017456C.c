#include "game/scenario_loader_171ea0.h"
#include "game/boot_command_stream.h"
#include "game/dialog134.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_site.h"
#include "game/stage_site.h"

extern s32 D_80214F64, D_801F0DE0, D_801F0DE8, D_801F3658, D_8021AC28;
extern s32 D_8018F548, D_8018F54C, D_8021AFD0, D_8021AFD4, D_8021AFDC, D_8021AFE0;
extern u8 D_8018F550, D_8018F551, D_8018F552, D_8021AFD8, D_8021AFD9, D_8021AFDA;
extern s8 D_8021AFE4, D_8021AFE5, D_8021AFE6;
extern u8 D_8021AFE7, D_8021AFE8, D_8021AFE9, D_8021AFEA, D_8021AFEB, D_8021AC18, D_8021AC2C;
extern u8 D_80214E84, D_8018F481, D_801F365D, D_801F0FE0, D_801F0E0C;
extern void *D_8018F58C, *D_8018F500, *D_8018F504, *D_8018F508, *D_8021AC24;
extern Panel *D_801ED56C, *D_8021AC20;
extern u16 *D_800C4BDC, *D_801F0CA0;
extern u8 D_80193BF8[];
extern s32 D_801F1070;
void func_0013109C(s32 site);
void func_00052284(Panel *panel);
s32 func_0005c110(s32 flag);
void func_0005c090(s32 flag, s32 value);
void func_0015DF10(u32 value);
s32 func_00130794(void);
s32 func_00131660(void);
Panel *func_00054f10(void *, u16, s16, s16, s16, s16, s16, s16, s16, s16);

#define PRESSED() ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1]))
#define SHOW(id, first, count, width) { \
    args[0] = (first); \
    args[1] = D_8018F504; \
    args[2] = D_8018F508; \
    func_00134830(id, args[0], args[1], args[2], count, width); \
}
#define ADVANCE(current, step, target) { \
    current += step; \
    if ((step) >= 0) { \
        if ((current) >= (target)) { \
            (current) = (target); \
            ++D_8021AC28; \
        } \
    } \
    else if ((current) < (target)) { \
        (current) = (target); \
        ++D_8021AC28; \
    } \
}
void func_0017456C(void)
{
    float position[3];
    void *args[3];
    s32 site;
    switch (D_80214F64) {
    case 0:
        if (func_00175B5C() == 2) {
            ++D_80214F64;
            func_00175B9C(position);
            func_0010D484(position[0], position[1], position[2], D_8018F58C, 40);
        }
        break;
    case 1:
        func_00175C44();
        if (D_8018F481 == 2 && !func_0005c110(0)) {
            func_00175B48();
            D_80214F64 += 101;
        } else ++D_80214F64;
        break;
    case 2:
        if (D_8021AC2C) {
            if (func_00175B5C() == 1) {
                func_0012EA80(-1, position);
                func_0010D484(position[0], position[1], position[2], D_8018F58C, 40);
                D_8021AC2C = 0;
                ++D_80214F64;
            }
        } else {
            if (!D_8021AFE9) {
                if (D_80214E84) break;
            } else if (!PRESSED()) break;
            func_00052284(D_801ED56C);
            D_801ED540.id = -1;
            func_00175B48();
            D_8021AC2C = 1;
        }
        break;
    case 3:
        for (site = 0; site < D_801F1070; ++site) {
            if (g_stage_site_records[site].flags & 16) break;
        }
        func_0013109C((u16)site);
        SHOW(40, D_80193BF8, 2, 23);
        ++D_80214F64;
        break;
    case 4:
        if (!D_80214E84) {
            func_00052284(D_801ED56C);
            D_801ED540.id = -1;
            func_00175B48();
            ++D_80214F64;
        }
        break;
    case 5:
        if (func_00175B5C() == 1) {
            if (D_801F0E0C != 255) {
                SHOW(41, D_8018F500, 2, 120);
                ++D_80214F64;
            } else if (D_8018F481 == 4) {
                SHOW(116, D_8018F500, 2, 120);
                ++D_80214F64;
            } else D_80214F64 += 2;
        }
        /* Fall through to process the dialog in the same update. */
    case 6:
        if (D_801ED540.id != -1 && !D_801ED56C->field26 && PRESSED()) {
            func_00052284(D_801ED56C);
            D_801ED540.id = -1;
            if (D_8018F481 == 4) ++D_80214F64;
            else {
                D_80214F64 = 20;
                D_8021AFE8 = 15;
            }
        }
        break;
    case 20:
        if (!--D_8021AFE8) {
            SHOW(49, D_8018F500, 1, 100);
            func_0015DF10(9);
            ++D_80214F64;
        }
        break;
    case 21:
        if (D_801ED540.id != -1 && !D_801ED56C->field26 && PRESSED()) {
            func_00052284(D_801ED56C);
            D_801ED540.id = -1;
            D_8021AFE8 = 0;
            D_80214F64 = 7;
        }
        break;
    case 7:
        if (D_8021AFE7 >= 5) D_8021AFE7 -= 5;
        else {
            D_8021AFE7 = 0;
            D_8021AC18 = 0;
            ++D_80214F64;
            if (D_8021AFEA) D_80214F64 = 9;
        }
        break;
    case 8:
        D_8021AC28 = 0;
        if (!D_8021AC18) {
            if (D_8021AFE8 < 251) D_8021AFE8 += 5;
            else D_8021AFE8 = 255;
            if (D_8021AFE8 == 255) D_8021AC18 = 1;
        }
        ADVANCE(D_8018F548, D_8021AFDC, D_8021AFD0);
        ADVANCE(D_8018F54C, D_8021AFE0, D_8021AFD4);
        ADVANCE(D_8018F550, D_8021AFE4, D_8021AFD8);
        ADVANCE(D_8018F551, D_8021AFE5, D_8021AFD9);
        ADVANCE(D_8018F552, D_8021AFE6, D_8021AFDA);
        if (D_8021AC28 >= 5 && D_8021AC18 == 1) ++D_80214F64;
        break;
    case 9:
        if (D_8021AFE8 >= 5) D_8021AFE8 -= 5;
        else D_8021AFE8 = 0;
        if (!D_8021AFE8) D_8021AC18 = 0;
        if (!D_8021AC18) {
            s32 *state = &D_801F0DE0;
            boot_command_stream_resource_node_dispatch(0x0218E9B4, 25, -20, 1);
            boot_command_stream_resource_node_dispatch(0x0218E9B4, 25, -20, 4);
            D_80214F64 = 0;
            *state = 0;
            D_801F0DE8 = 0;
            D_801F365D &= ~1;
            if (!func_0005c110(34) && !func_00130794()) {
                *state = 47;
                D_801F365D |= 1;
                D_8021AC20 = func_00054f10(D_8021AC24, 0x100, 152, 82, 168, 98, 39, 70, 281, 140);
                D_8021AC20->content->field5F4 = 4;
                D_8021AC20->content->key = 0x10000;
                func_0005c090(34, 1);
            }
            if (D_8021AFEA) {
                D_801F0DE0 = 3;
                D_801F3658 = -1;
                D_801F0DE8 = 0;
                D_801F0FE0 = 4;
                D_801F365D |= 1;
                if (func_00131660()) ++D_801F0FE0;
            }
            if (D_8018F481 == 2 && func_0005c110(0) && !D_8021AFEB) {
                func_0012EA80(7, position);
                func_0010D484(position[0], position[1], position[2], D_8018F58C, 40);
                D_80214F64 = 10;
            }
        }
        break;
    case 10:
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        D_80214F64 = 0;
        D_801F365D &= ~1;
        break;
    case 102:
        if (func_00175B5C() == 2) D_80214F64 -= 100;
        break;
    }
}
