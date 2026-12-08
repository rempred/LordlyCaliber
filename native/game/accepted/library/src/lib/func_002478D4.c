#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_slots.h"
#include "game/loader_2447a0_cache.h"
#include "game/loader_2447a0_pose.h"
#include "game/loader_2447a0_state.h"
#include "game/sound_channel.h"

extern s32 D_801D74D4;
extern u16 D_800E8100, D_800C4C26, D_8018F1A2;
extern SoundChannel g_bgm_sound_channel, D_800EB100, D_800EB150, D_800EB1A0, D_800EB1F0, D_800EB240, D_800EB290;
extern void *resource_free(void *resource);
extern void func_002071F4(void);
extern void func_00048294(void);
extern s32 func_00048024(void);
extern void func_000466f4(void);
extern s32 event_flag_test(s16 flag);
extern void event_flag_set(s32 flag, s32 value);
extern void func_0003fd74(SoundChannel *channel, s32 value);

static inline void finish(void)
{
    func_00048294();
    func_00048024();
    func_000466f4();
    *(volatile s32 *)&D_801D7EE0.finished = 1;
    D_800C4C26 = D_8018F1A2;
}

s32 func_002478D4(void)
{
    s32 i;
    u32 index;
    D_801D74D4++;
    for (i = 0; i < 32; i++) {
        if (D_801D7D60.keys[i] && --D_801D7D60.timers[i] == 0) {
            resource_free(D_801D7D60.images[i]);
            D_801D7D60.images[i] = 0;
            D_801D7D60.keys[i] = 0;
        }
    }
    func_002071F4();
    if (func_00245208()) {
        if (!D_801D7EE0.finished) finish();
        return 1;
    }
    if ((D_800E8100 & 0x1000) && event_flag_test(0xB3)) {
        if (!D_801D7EE0.finished) {
            event_flag_set(0xB4, 1);
            func_00048294();
            func_00048024();
            func_000466f4();
            D_801D7EE0.finished = 1;
            D_800C4C26 = D_8018F1A2;
            func_0003fd74(&g_bgm_sound_channel, 10);
            func_0003fd74(&D_800EB100, 10);
            func_0003fd74(&D_800EB150, 10);
            func_0003fd74(&D_800EB1A0, 10);
            func_0003fd74(&D_800EB1F0, 10);
            func_0003fd74(&D_800EB240, 10);
            func_0003fd74(&D_800EB290, 10);
        }
        return 2;
    }
    func_002459B0();
    for (index = 0; index < 20; index++) {
        Loader244Slot *slot = lookup_slot(index);
        if (slot && slot->type == 2) {
            func_00244E70((Loader244Pose *)&slot->field14);
        }
    }
    return 0;
}
