#include "game/ovl16_task.h"
#include "game/sound_channel_services.h"

extern u8 D_800EB0B0[];
void func_0003fcfc(void);
void func_0003fd74(SoundChannel *channel, s32 value);
s32 func_0005c110(s32 flag);
void func_001FFE80(void);
void battle_scene_sort_draw_queue(void);
void func_0025FCB4(void);
s32 func_0027B1B4(void);
void func_0027CE10(void);

static inline s16 next_state(Task27 *task)
{
    s16 message = func_0027CFD4((Find27 *)task);
    if (message == 0) {
        return 0;
    }
    switch (message) {
    case 0x12F:
        if (func_0005c110(19)) {
            task->state = 0x103;
        } else {
            task->state = 0x109;
        }
        return 4;
    case 0x130:
        func_0003fd74((SoundChannel *)D_800EB0B0, 120);
        task->state = 0x107;
        return 5;
    }
    return message;
}

s32 func_0027CB50(void)
{
    s16 state;
    switch (D_8022C5C0->state) {
    case 1:
        return 1;
    case 0:
        D_8022C5C0->task = func_0027CEDC(func_0027B8C0);
        D_8022C5C0->state = 2;
        D_8022C5C0->current = &D_8022C5C0->value;
        D_8022C5C0->target = 10;
        D_8022C5C0->step = 60;
        break;
    case 2:
        if ((s16)func_0027B1B4()) {
            D_8022C5C0->current = &D_8022C5C0->value;
            D_8022C5C0->target = 255;
            D_8022C5C0->step = 60;
            D_8022C5C0->state = 4;
        }
        break;
    case 4:
        state = next_state(D_8022C5C0->task);
        if (state) {
            D_8022C5C0->state = state;
        }
        break;
    case 5:
        if ((s16)func_0027B1B4()) {
            func_0003fcfc();
            D_8022C5C0->state = 1;
        }
        break;
    }
    func_001FFE80();
    func_0027CE10();
    func_0025FCB4();
    battle_scene_sort_draw_queue();
    return 0;
}
