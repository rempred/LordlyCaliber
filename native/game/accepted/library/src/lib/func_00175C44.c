#include "game/scenario_loader_171ea0.h"
#include "game/dialog134.h"

extern u8 D_8018F481, D_801974E0, D_801974F9, D_8021AFE9;
extern void *D_8018F500, *D_8018F504, *D_8018F508;
extern u8 g_scenario_character_records[][0x34];
int func_0005c110(int flag);
int func_00130C2C(void);
void func_0013109C(int site);

void func_00175C44(void) {
    void *args[3];
    switch (D_8018F481) {
    case 2:
        if (!func_0005c110(0)) {
            args[0] = D_8018F500;
            args[1] = D_8018F504;
            args[2] = D_8018F508;
            func_00134830(0x2a, args[0], args[1], args[2], 2, 100);
            D_8021AFE9 = 1;
        } else {
            func_0013109C((u16)func_00130C2C());
            args[0] = D_8018F500;
            args[1] = D_8018F504;
            args[2] = D_8018F508;
            func_00134830(0x27, args[0], args[1], args[2], 2, 37);
        }
        break;
    case 0x27:
    case 0x2f:
    case 0x30:
    case 0x33:
    case 0x3c:
    case 0x3d:
        func_0013109C((u16)func_00130C2C());
        if (((D_8018F481 == 0x27) | (D_8018F481 == 0x30)) || ((D_8018F481 == 0x3d) | (D_8018F481 == 0x33)) || func_0005c110(0)) goto primary;
        args[0] = g_scenario_character_records[D_801974F9];
        goto selected;
    primary:
        args[0] = g_scenario_character_records[D_801974E0];
    selected:
        args[1] = D_8018F504;
        args[2] = D_8018F508;
        func_00134830(0x2b, args[0], args[1], args[2], 2, 37);
        break;
    case 0x2d:
    case 0x2e:
        func_0013109C(7);
        args[0] = D_8018F500;
        args[1] = D_8018F504;
        args[2] = D_8018F508;
        func_00134830(0x2e, args[0], args[1], args[2], 2, 37);
        break;
    default:
        func_0013109C((u16)func_00130C2C());
        args[0] = D_8018F500;
        args[1] = D_8018F504;
        args[2] = D_8018F508;
        func_00134830(D_8018F481 == 0x25 || D_8018F481 == 0x26 || D_8018F481 == 0x32 ? 0x7e : 0x27,
                       args[0], args[1], args[2], 2, 37);
        break;
    }
}
