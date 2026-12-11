#include "common/types.h"
#include "game/nu_sc_client.h"

void func_00011d08(u32 flags, s32 speed);
extern u8 D_800A9890;
extern NUScClient D_800E7970;

void func_00011480(s16 command, s32 value)
{
    switch (command) {
    case 2:
        func_00011d08(2, 25);
        func_00011d08(1, 25);
        break;
    case 1:
        if (value == 28) {
            D_800A9890 = 0;
            func_00019524(&D_800E7970);
        }
        break;
    }
}
