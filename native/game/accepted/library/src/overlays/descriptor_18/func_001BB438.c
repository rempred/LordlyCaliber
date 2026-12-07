#include "common/types.h"

typedef struct {
    u8 pad00;
    u8 state;
    u8 pad02[6];
    u8 *pc;
} ScriptContext;

extern s32 func_001C1078(s32 index);

s32 func_001BB438(ScriptContext *context) {
    s32 pending = 1;
    switch (context->state) {
        case 0:
            if (func_001C1078(*(u16 *)(context->pc + 2))) context->state = 1;
            break;
        case 1:
            pending = 0;
            context->state = 0;
            context->pc += 4;
            break;
        default:
            break;
    }
    return pending;
}
