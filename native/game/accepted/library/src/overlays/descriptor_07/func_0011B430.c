#include "common/types.h"
#include "game/stage_map_selection.h"
typedef struct { u8 bytes[36]; } SiteRecord;
typedef struct { u8 pad00[20]; float speed; } MapZoom;
extern MapZoom *D_801AB850;
extern u8 D_801F365D, D_801F105F[], D_801F105A, D_800E9C13, D_800E7AB9;
extern u16 *D_800C4BDC, *D_801F0CA0;
extern s32 D_801F3610, D_801F0DFC, D_801F0DE0, D_801F0DF8, D_801F0DF0;
extern s32 D_801F0BA8, D_801F3658, D_801F3A30;
extern void *D_8018F58C;
extern s32 *D_801F0BB0[];
extern float D_801F0BB4[3];
extern SiteRecord D_801951B0[];
extern u8 D_801F0FE0;
extern void func_001172B0(void), func_00131050(void), stage_update_units_fatigue_and_recovery(void);
extern void func_0015DF10(u32), func_00105CC0(s32);
extern s32 func_00156F38(void *, s32 *, s32), func_00156E90(u8);

void func_0011B430(void)
{
    /* Retail reserves eight bytes above the outgoing argument area. */
    u32 frame_space[2];
    s32 index;
    SiteRecord *site;
    if (!(D_801F365D & 2) && !D_801F3610) {
        func_001172B0();
        if (D_801F0DFC || D_801F0DE0) return;
    }
    if (*D_800C4BDC & D_801F0CA0[15]) {
        D_801F105F[0] ^= 1;
        func_0015DF10(6);
    } else if ((*D_800C4BDC & D_801F0CA0[3]) && !D_801F3610) {
        if (D_801F365D & 2) D_801F365D &= ~2;
        else D_801F365D |= 2;
        func_0015DF10(0x2d6);
    }
    if (D_801AB850->speed == 0.0f && !D_801F3610) {
        if (*D_800C4BDC & D_801F0CA0[11]) {
            D_801F0DE0 = 3;
            D_801F0FE0 = 0;
            D_801F365D |= 1;
            func_0015DF10(6);
        } else if (*D_800C4BDC & D_801F0CA0[0]) {
            if (*D_801F0BB0[0] != -1 || D_801F0BA8 != -1) {
                func_00131050();
                D_801F0BB0[0] = func_0012DC0C(D_801F0BB0[0], 1);
                D_801F0DE0 = 7;
                D_801F0DF0 = 0;
                D_801F365D |= 1;
                index = 0;
                if (D_801F0BB0[0][0] != -1) {
                    do {
                        ++index;
                    } while (D_801F0BB0[0][index] != -1);
                }
                index += D_801F0BA8 != -1;
                D_801F0DF8 = index;
                site = D_801F0BA8 == -1 ? 0 : &D_801951B0[D_801F0BA8];
                if (D_801F0DF8 >= 2) {
                    func_00131050();
                    func_00156F38(site, D_801F0BB0[0], -1);
                } else if (*D_801F0BB0[0] != -1) {
                    D_801F3658 = *D_801F0BB0[0];
                    func_0010D484(D_801F0BB4[0], D_801F0BB4[1], D_801F0BB4[2], D_8018F58C, 2);
                    D_801F3A30 = D_801F3658;
                } else {
                    D_801F3658 = -1;
                    func_0010D484(D_801F0BB4[0], D_801F0BB4[1], D_801F0BB4[2], D_8018F58C, 2);
                    D_801F3A30 = D_801F0BA8 + 100;
                }
                func_0015DF10(6);
            }
        } else if (*D_800C4BDC & (D_801F0CA0[10] | D_801F0CA0[2])) {
            D_801F0DE0 = 14;
            D_801F365D |= 1;
            func_00131050();
            func_00156E90(0);
        }
    }
    if (!(D_801F365D & 2) && !D_801F3610) {
        s32 steps = D_800E9C13 + 1;
        if (!steps) steps = 1;
        index = 0;
        if (steps != 0) {
            do {
                if (!D_801F105A) stage_update_units_fatigue_and_recovery();
                else if (!index) stage_update_units_fatigue_and_recovery();
                func_00105CC0(D_800E7AB9);
            } while (++index < steps);
        }
    }
}
