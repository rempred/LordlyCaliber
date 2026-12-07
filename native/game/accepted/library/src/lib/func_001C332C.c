#include "game/ovl18_table_script.h"

typedef struct {
    u8 bytes[16];
    s16 tail;
} ScriptSettings;

extern s32 D_801F3658, D_80230590, D_80230598, D_802305A0;
extern s32 D_801F0DE0, D_801F0DE8;
extern volatile u16 D_80230594;
extern u16 D_801E7D62;
extern u8 D_80196AEE[], D_801971E4[], D_80197AE6, D_801951A0, D_80197701;
extern u16 *D_801AB850;
extern s32 D_8022CF98[][2];
extern ScriptSettings D_800E9C08, D_800ABD80;
extern s32 func_000f7e5c(s32 slot, u8 flags);
extern void func_001BA5E8(void);

void func_001C332C(void)
{
    s32 index;

    if (D_801F3658 != -1) {
        D_80230590 = D_801F3658;
    }
    if (D_80230594 & 1) {
        D_801F0DE0 = D_80230598;
    }
    if (D_80230594 & 2) {
        D_801F0DE8 = -1;
    }
    if (D_80230594 & 4) {
        for (index = 0; index < 4; index++) {
            D_80196AEE[index] = 0;
            D_801971E4[index] = 0;
        }
    }
    if (D_80230594 & 8) {
        if (D_80197AE6 != D_802305A0) {
            for (;;) {
            }
        }
        if (D_80197AE6 >= D_801951A0) {
            u16 slot = *D_801AB850;
            D_801E7D62 = 0x400;
            D_801E7D62 |= func_000f7e5c(slot, 15);
            D_801F0DE0 = 99;
        } else {
            D_80197AE6++;
            func_001BAAF0(0, D_8022CF98[D_80197AE6][0], 0);
            func_001BA3EC(D_8022CF98[D_80197AE6][1]);
            D_800E9C08 = D_800ABD80;
            D_800E9C08.bytes[9] = D_80197701;
        }
        D_80230594 &= ~8;
    }
    func_001BA5E8();
}
