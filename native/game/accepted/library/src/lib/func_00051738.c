#include "game/cold_boot_071280.h"
#include "game/cold_boot_loader_79730.h"

extern s32 D_801977C8;
extern u16 D_800C4C26, D_8018F1A2;
extern u8 D_801939D1;
extern s32 func_000aeb8c(void);
extern void func_00048294(void);
extern int func_00048024(void);
extern void func_000466f4(void);

void func_00051738(void)
{
    s32 result;
    switch (D_801977C8) {
    case 0: break;
    case 1:
        switch (func_00079e7c()) {
        case 1: D_800C4C26 = 0xfffe; break;
        case 2: D_800C4C26 = 6; break;
        case 3: D_800C4C26 = 8; break;
        case 9:
        case 10:
        case 11: D_800C4C26 = 2; break;
        case 12: D_800C4C26 = 1; break;
        }
        break;
    case 2:
        result = func_000aeb8c();
        switch (result) {
        case 1: D_800C4C26 = 0xfffe; break;
        case 3:
            func_00048294();
            func_00048024();
            func_000466f4();
            D_800C4C26 = D_8018F1A2;
            break;
        case 2: D_800C4C26 = 7; break;
        }
        break;
    case 3:
        result = func_00071e00();
        switch (result) {
        case 1:
            if (D_801939D1 == 3) {
                D_800C4C26 = 0xfffe;
            } else {
                func_00048294();
                func_00048024();
                func_000466f4();
                D_800C4C26 = D_8018F1A2;
            }
            break;
        case 2: D_800C4C26 = 0x8010; break;
        }
        break;
    }
}
