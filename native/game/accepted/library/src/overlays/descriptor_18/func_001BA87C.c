#include "overlays/descriptor_18_panels.h"

typedef struct {
    u8 opcode, slot;
    u16 id;
    s16 left, top, right, bottom;
    s32 text_index;
    u16 sprite;
    u8 palette, flags;
} ScriptCommand;

typedef struct {
    u8 pad00[8];
    ScriptCommand *volatile pc;
} ScriptContext;

extern s32 *D_8022A214;
extern void func_001C0FC8(u8 *, s32, s32, s32);
extern void func_001C1024(u32, s32);

s32 func_001BA87C(ScriptContext *context) {
    ScriptCommand *initial = context->pc;
    ScriptCommand *command;
    s32 id = initial->id;
    s32 text_index = initial->text_index;
    u8 *base;
    u8 *text;
    u8 *record;
    s16 left, top, right, bottom;
    if (!D_8022A214) {
        for (;;) {}
    }
    base = (u8 *)D_8022A214;
    text = base + ((s32 *)base)[text_index];
    command = context->pc;
    if (command->flags & 0x10) {
        s32 mid_x = (command->left + command->right) / 2;
        s32 mid_y = (command->top + command->bottom) / 2;
        left = mid_x - 4;
        right = mid_x + 4;
        top = mid_y - 4;
        bottom = mid_y + 4;
    } else {
        left = command->left;
        top = command->top;
        right = command->right;
        bottom = command->bottom;
    }
    record = func_001C1158(id, text, context->pc->flags, left, top, right, bottom,
                           context->pc->left, context->pc->top, context->pc->right, context->pc->bottom);
    {
        ScriptCommand *next = context->pc;
        if (next->sprite) {
            func_001C0FC8(record, next->sprite, next->palette, next->flags);
        }
    }
    func_001C1024(id, (u8)(context->pc->slot + 1));
    context->pc += 1;
    return 0;
}
