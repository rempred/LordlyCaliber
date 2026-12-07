#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_state.h"
#include "game/loader_2447a0_pose.h"

extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *pointer);
extern void func_002073CC(int key, int value);
extern void *func_0002CD70(void *destination, int value, unsigned count);
extern s16 D_801D74B0[];

static inline Loader244Slot *new_slot(void)
{
    int i;
    for (i = 0; i < 20; i++) {
        if (!D_801D7EE0.slots[i].type) {
            Loader244Slot *slot = &D_801D7EE0.slots[i];
            memset_00023780(slot, sizeof(*slot));
            return slot;
        }
    }
    return 0;
}

static inline Loader244Slot *get_slot(int index)
{
    if ((index >= 0) & ((u32)index < 20)) {
        if (D_801D7EE0.slots[index].type) return &D_801D7EE0.slots[index];
    }
    return 0;
}

s32 func_00245208(void)
{
    s32 wait = 0;
    do {
        u8 *script = D_801D7EE0.script;
        s16 *cmd = (s16 *)(script + ((s32 *)D_801D7EE0.script)[D_801D7EE0.sequence]);
        Loader244Slot *slot;
        Loader244Pose *pose;
        cmd += D_801D7EE0.pc;
        switch (cmd[0]) {
        case 0: return 1;
        case 1:
            slot = new_slot();
            slot->type = 1;
            slot->field14 = cmd[1];
            break;
        case 2:
            slot = new_slot();
            slot->type = 2;
            pose = (Loader244Pose *)&slot->field14;
            {
                u16 value = cmd[2];
                s16 handle = cmd[1];
                pose->handle = handle;
                pose->field04 = (s16)value;
                func_002073CC(handle, (s16)value);
            }
            pose->step = -1;
            pose->delay = pose->x = pose->y = pose->z = 0;
            pose->depth = 0;
            pose->loops = 0;
            func_0002CD70(pose->levels, 255, 16);
            memset_00023780(pose->increments, 16);
            break;
        case 3:
            slot = new_slot();
            slot->type = 3;
            func_002449B0((Loader244Path *)&slot->field14, (Loader244Knot *)(D_801D7EE0.script + cmd[1]));
            break;
        case 4: {
            u16 ticks = cmd[1];
            D_801D7EE0.fade[FADE_REMAINING] = D_801D7EE0.fade[FADE_DURATION] = ticks;
            D_801D7EE0.fade[FADE_REVERSE] = 1;
            break;
        }
        case 5: {
            u16 ticks = cmd[1];
            D_801D7EE0.fade[FADE_REMAINING] = D_801D7EE0.fade[FADE_DURATION] = ticks;
            D_801D7EE0.fade[FADE_REVERSE] = 0;
            break;
        }
        case 6:
            if (D_801D7EE0.fade[FADE_REMAINING] != 0) wait = 1;
            break;
        case 7:
            func_00244CE8(cmd[1], cmd[2], cmd[3]);
            break;
        case 8:
            func_00244BB0(cmd[1], cmd[2]);
            break;
        case 9:
            if (D_801D7EE0.elapsed++ < cmd[1]) wait = 1;
            break;
        case 10:
            D_801D7EE0.playback.path = (Loader244Path *)&get_slot(cmd[1])->field14;
            break;
        case 11:
            if (D_801D7EE0.counter) {
                resource_free(D_801D7EE0.counter);
                D_801D7EE0.counter = 0;
            }
            D_801D7EE0.counter = resource_alloc(sizeof(*D_801D7EE0.counter));
            memset_00023780(D_801D7EE0.counter, sizeof(*D_801D7EE0.counter));
            func_00248708(D_801D7EE0.counter, (u16)cmd[1], (u16)cmd[2], (u16)cmd[3],
                          (u16)cmd[4], (u16)cmd[5], (u16)cmd[6], cmd[7], cmd[8]);
            break;
        case 12:
            if (func_0024879C(D_801D7EE0.counter) != 0) wait = 1;
            break;
        case 13:
            D_801D7EE0.x = cmd[1];
            D_801D7EE0.y = cmd[2];
            break;
        case 14:
            if (get_slot(cmd[1])) {
                Loader244Slot *target = get_slot(cmd[1]);
                target->x = cmd[2];
                target->y = cmd[3];
            }
            break;
        case 15:
            if (get_slot(cmd[1])) {
                Loader244Slot *target = get_slot(cmd[1]);
                if (target->type == 2) {
                    Loader244Pose *pose = (Loader244Pose *)&target->field14;
                    u16 sequence = cmd[2];
                    pose->step = -1;
                    pose->sequence = sequence;
                }
            }
            break;
        case 16:
            D_801D7EE0.top = cmd[1];
            D_801D7EE0.bottom = cmd[2];
            break;
        case 17:
            if (D_801D7EE0.playback.path != 0) wait = 1;
            break;
        }
        if (!wait) {
            D_801D7EE0.pc += D_801D74B0[cmd[0]];
            D_801D7EE0.elapsed = 0;
        }
    } while (!wait);
    return 0;
}
