#include "game/descriptor_15_slot_state.h"
#include "game/sound_channel_table.h"

extern s32 D_801BA534, D_801BA538, D_801BA530, D_801BA540, D_801BA6F0, D_801BA6EC;
extern u8 D_801BA544, D_801BA545, D_801BA6E1;
extern u16 D_800C4B28, D_800E9BE4;
extern SoundChannel g_bgm_sound_channel;
s32 func_00046694(s32 mask);
void func_001D1DAC(void);
void func_001D207C(void);

static inline void skip_phase(void)
{
    if (D_801BA530) D_801BA530 = 0;
    D_801BA6F0 = 0;
    D_801BA6EC = 14;
}

static inline void wait_phase(s32 duration)
{
    if (++D_801BA6F0 >= duration) {
        D_801BA6F0 = 0;
        D_801BA6EC++;
    }
}

static inline s32 cycle_index(s32 old)
{
    if (old == 2) return 0;
    return old + 1;
}

s32 func_001D21EC(void)
{
    s32 i;
    s32 phase;
    if (++D_801BA534 == 6) {
        D_801BA538 = cycle_index(D_801BA538);
        D_801BA534 = 0;
    }
    for (i = 0; i < 3; i++) {
        s32 offset;
        Descriptor15SceneSlot *slot;
        /* Keep the byte offset as the loop induction variable. */
        do {
            offset = (i + 7) * sizeof(Descriptor15SceneSlot);
        } while (0);
        slot = (Descriptor15SceneSlot *)((u8 *)D_801B80C0 + offset);
        slot->state.motion.x -= slot->state.motion.rate;
        if (slot->state.motion.x <= -slot->data->w) slot->state.motion.x = 0;
    }
    phase = D_801BA6EC;
    if ((u32)(phase - 2) < 15) {
        if (!D_801BA544) {
            u32 keys;
            if (func_00046694(32)) {
                keys = D_800C4B28;
            } else {
                keys = D_800C4B28 & 0x1000;
            }
            if (keys) {
                D_801BA544 = 1;
                skip_phase();
                return 0;
            }
        } else if (phase >= 15 && !D_801BA545 && D_800E9BE4) {
            skip_phase();
            return 0;
        }
    }
    switch (D_801BA6EC) {
    case 0:
        D_801BA6E1 = 1;
        D_801BA6EC++;
        break;
    case 1:
        if (!D_801BA6F0) func_800EA6B0(&g_bgm_sound_channel, 0, 10);
        D_801BA530 = 255 - ++D_801BA6F0 * 255 / 10;
        if (D_801BA6F0 >= 10) {
            D_801BA6F0 = 0;
            D_801BA530 = 0;
            D_801BA6EC++;
        }
        break;
    case 2: wait_phase(240); break;
    case 9: case 11: wait_phase(120); break;
    case 3: case 4: case 5: case 6: case 7: case 8: case 10: case 12:
        wait_phase(80);
        break;
    case 13: {
        u8 *record = (u8 *)D_801B80C0 + 0x1D8;
        s16 *counter = (s16 *)(record + 2);
        s16 ticks = *counter;
        *counter = ticks + 1;
        if (ticks == 20) {
            *counter = 0;
            record[0] ^= 1;
        }
        break;
    }
    case 14:
        func_001D1DAC();
        if (D_801BA540 >= 2000) {
            D_801BA540 = 2001;
            if (D_801BA6F0++ >= 201) {
                D_801BA6F0 = 0;
                D_801BA6EC = 15;
            }
        }
        break;
    case 15: case 16:
        D_801BA530 = ++D_801BA6F0 * 255 / 10;
        if (D_801BA6F0 >= 10) {
            D_801BA530 = 255;
            D_801BA6F0 = 0;
            D_801BA6EC = 17;
        }
        break;
    case 17:
        if (++D_801BA6F0 != 1) {
            D_801BA6E1 = 0;
            D_801BA6F0 = 0;
            D_801BA6EC = 18;
        }
        break;
    case 18:
        if (++D_801BA6F0 == 4) {
            if (D_801BA545 == 1) func_001D207C();
            return D_801BA545 ? D_801BA545 : 4;
        }
        break;
    }
    if (++D_801BA540 == 2001) D_801BA6EC = 16;
    return 0;
}

