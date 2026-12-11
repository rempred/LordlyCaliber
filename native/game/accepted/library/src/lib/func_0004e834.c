#include "common/types.h"
#include "game/cutscene_audio_envelope.h"

extern s32 event_flag_test(s16 flag);
extern s32 func_00283DF0(void);
extern void func_00286524(void);
extern void event_flag_set(s32 flag, s32 value);
extern s32 func_00046694(s32 mask);
extern u8 func_002836BC(void);
extern void func_8007337C(void);
extern s32 func_0020BCF4(void);
extern void func_0004eb90(void);
#include "game/ovl14_scene.h"
extern void func_00208EB0(void);
extern void func_00208D80(void);
extern u16 D_800E8100, D_800E79B0, D_800C4C26;
extern u8 D_8022A998, D_8022A999;
extern s32 D_8018F1A4;

void func_0004e834(void)
{
    s32 state;
    cutscene_audio_envelope_update();
    if (event_flag_test(0xB3) == 1 && (u8)func_00283DF0() != 1 &&
        (D_800E8100 & 0x1000) && D_8022A998 != 1) {
        func_00286524();
        D_8022A999 = 1;
        event_flag_set(0xB4, 1);
    }
    if (D_8018F1A4) {
        if ((u8)func_00283DF0() != 1 && (D_800E8100 & 0x4000) && D_8022A998 != 1) {
            func_00286524();
            D_8022A999 = 1;
        }
    } else if ((u8)func_00283DF0() != 1) {
        if (D_800E79B0 & 8) {
            if (D_800E79B0 & 4) {
                if (D_800E79B0 & 2) {
                    if (D_800E79B0 & 1) {
                        if (func_00046694(0x40) == 0x40) func_00286524();
                    }
                }
            }
        }
    }
    if (func_002836BC() == 0xFF) {
        func_8007337C();
        state = func_0020BCF4();
        if (state != 0) {
            if (state == 6) D_800C4C26 = 0x8006;
            else if (state != 5) {
                if (state == 2) D_800C4C26 = 0x8002;
                else func_00282F58();
            } else func_0004eb90();
        }
    } else {
        func_00208EB0();
        func_00208D80();
    }
}
