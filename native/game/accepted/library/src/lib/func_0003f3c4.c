#include "game/sound_loader_calls.h"
extern SoundChannel D_800EB0B0, D_800EB100, D_800EB150, D_800EB1A0, D_800EB1F0, D_800EB240, D_800EB290;
s32 func_00011f08(s32 handle);
s32 func_00011e54(s32 handle, s32 frames);

void func_0003f3c4(void)
{
    func_0003f674(&D_800EB0B0);
    func_0003f674(&D_800EB100);
    func_0003f674(&D_800EB150);
    func_0003f674(&D_800EB1A0);
    func_0003f674(&D_800EB1F0);
    func_0003f674(&D_800EB240);
    func_0003f674(&D_800EB290);

    if (D_800EB0B0.unk38 && D_800EB0B0.param) {
        if (!--D_800EB0B0.param) {
            if (func_00011f08(D_800EB0B0.handle)) {
                func_00011e54(D_800EB0B0.handle, 0);
                D_800EB0B0.param = 1;
            } else if (D_800EB0B0.unk38 == 2) {
                D_800EB0B0.unk38 = 0;
                D_800EB0B0.saved[0] = *(s32 *)&D_800EB0B0.unk40[0];
                func_0003fa18(&D_800EB0B0);
            }
        }
    }
    if (D_800EB100.unk38 && D_800EB100.param) {
        if (!--D_800EB100.param) {
            if (D_800EB100.unk38 == 2) {
                D_800EB100.unk38 = 0;
                D_800EB100.saved[0] = *(s32 *)&D_800EB100.unk40[0];
                func_0003fa18(&D_800EB100);
            }
        }
    }
    if (D_800EB150.unk38 && D_800EB150.param) {
        if (!--D_800EB150.param) {
            if (D_800EB150.unk38 == 2) {
                D_800EB150.unk38 = 0;
                D_800EB150.saved[0] = *(s32 *)&D_800EB150.unk40[0];
                func_0003fa18(&D_800EB150);
            }
        }
    } else if (D_800EB150.saved[0] && !func_00011f08(D_800EB150.handle)) {
        func_0003fa18(&D_800EB150);
    }
    if (D_800EB1A0.unk38 && D_800EB1A0.param) {
        if (!--D_800EB1A0.param) {
            if (D_800EB1A0.unk38 == 2) {
                D_800EB1A0.unk38 = 0;
                D_800EB1A0.saved[0] = *(s32 *)&D_800EB1A0.unk40[0];
                func_0003fa18(&D_800EB1A0);
            }
        }
    }
    if (D_800EB1F0.unk38 && D_800EB1F0.param) {
        D_800EB1F0.param--;
    }
    if (D_800EB240.unk38 && D_800EB240.param) {
        D_800EB240.param--;
    }
    if (D_800EB290.unk38 && D_800EB290.param) {
        D_800EB290.param--;
    }
}
