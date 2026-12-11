#include "common/types.h"

typedef struct {
    u8 unk00[2];
    u16 hi;
    u8 mid;
    u8 lo;
} TimeStamp;

extern TimeStamp D_8023DF10;
extern TimeStamp D_80197810[];
extern s16 D_8023DF16;

TimeStamp *func_0028ab74(u8 index) {
    if (D_8023DF10.hi == 0) {
        D_8023DF16 = -1;
    }
    if (D_8023DF16 == index) {
        return &D_8023DF10;
    }
    if (D_8023DF16 != -1 && D_8023DF16 < index) {
        index--;
    }
    if (D_80197810[index].unk00[0] != 0xFF) {
        return &D_80197810[index];
    }
    return 0;
}
