/*
 * Check event flags 5 through 10 for the stage map Pedra command.
 * Choose a dialog variant from the first member of the speaking squad.
 */
#include "common/types.h"
extern s32 event_flag_test(s16);
extern u8 D_801971F2[][25];
extern u8 D_80193BD1[][56], D_80193BDB[][56], D_80193BD4[][56];

s32 func_00131660(void)
{
    if (event_flag_test(5) || event_flag_test(6) || event_flag_test(7)) return 1;
    if (event_flag_test(8) || event_flag_test(9)) return 1;
    return event_flag_test(10) != 0;
}

s32 func_001316D0(void *unit)
{
    s32 index = D_801971F2[((u8 *)unit)[4]][0];
    u8 kind = D_80193BD1[index][0];
    u8 threshold_value = D_80193BDB[index][0];
    u8 fallback_flag = D_80193BD4[index][0];
    s32 result;

    switch (kind) {
    case 0x51: case 0x52: case 0x53:
        result = 4;
        break;
    case 0xA3:
        result = 5;
        break;
    case 0x54: case 0x55:
        result = 6;
        break;
    case 0x56: case 0x57:
        result = 7;
        break;
    case 0x58:
        result = 8;
        break;
    case 0x59:
        result = 9;
        break;
    case 0x5A:
        result = 10;
        break;
    case 0x5B:
        result = 11;
        break;
    case 0x5C:
        result = 12;
        break;
    case 0x5D:
        result = 13;
        break;
    case 0x5E:
        result = 14;
        break;
    case 0x5F: case 0x60:
        result = 15;
        break;
    case 0x61:
        result = 16;
        break;
    case 0x75:
        result = 17;
        break;
    case 0x76:
        result = 18;
        break;
    case 0x77:
        result = 19;
        break;
    case 0x78:
        result = 20;
        break;
    case 0x79:
        result = 21;
        break;
    case 0x7A:
        result = 22;
        break;
    case 0x7B:
        result = 23;
        break;
    case 0x7C:
        result = 24;
        break;
    default:
        result = 0;
    }
    if (result == 0) {
        if (threshold_value >= 66) result = 3;
        else if (threshold_value >= 35) result = 2;
        else result = fallback_flag == 1;
    }
    return result;
}
