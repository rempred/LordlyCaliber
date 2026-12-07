#ifndef OB64_OVL16_TASK_H
#define OB64_OVL16_TASK_H
#include "game/ovl16_callbacks.h"
#include "common/types.h"

typedef struct Task27 {
    u8 unk00[4];
    u16 state;
    u16 next;
    s32 (*fn)(u16, struct Task27 *);
    s16 hC;
    s16 hE;
    s16 h10;
    u8 unk12[0x26];
} Task27;

typedef struct {
    s16 *list;
    u16 key;
} Find27;

typedef struct {
    s16 previousX, previousY;
    s16 targetX, targetY;
    s16 field08, mode;
    s32 field0C;
} Ovl16Scroll;

typedef struct {
    s32 state;
    s16 value;
    u8 unk06[2];
    Task27 *task;
    s16 *current;
    s16 target;
    s16 step;
} Ovl16State;

extern Ovl16State *D_8022C5C0;
s32 func_0027ADD4(u8 window, u16 text, u16 x, u16 y, u16 targetX, u16 targetY,
                  s16 value92, u8 flag4, u8 flag8);
s32 func_0027B8C0(u16 message, Task27 *task);
Task27 *func_0027CEDC(s32 (*callback)(u16, Task27 *));
void func_0027CF50(Task27 *task);
s16 func_0027CFD4(Find27 *find);
s32 func_002804D4(Ovl16Scroll *scroll);
#endif
