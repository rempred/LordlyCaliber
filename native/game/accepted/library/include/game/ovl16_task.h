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
s32 shop_recovery_open_dialogue_window(u8 window, u16 text, u16 x, u16 y, u16 targetX, u16 targetY,
                  s16 value92, u8 flag4, u8 flag8);
s32 shop_recovery_run_dialogue_task(u16 message, Task27 *task);
Task27 *shop_recovery_create_task(s32 (*callback)(u16, Task27 *));
void shop_recovery_release_task(Task27 *task);
s16 shop_recovery_match_task_state(Find27 *find);
s32 func_8022BD50(Ovl16Scroll *scroll);
#endif
