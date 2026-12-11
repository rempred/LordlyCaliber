#include "game/story_event.h"

union EndMarker {
    struct {
        unsigned int padding : 16;
        unsigned int value : 16;
    } bits;
    u32 whole;
};

extern s32 func_00046854(s32 arg0);
extern s32 func_00048024(void);
extern void func_00048294(void);
extern void *resource_free(void *resource);

extern volatile u8 D_80197B03;
extern volatile s32 D_80197B0C;
extern s32 D_80197B10;
extern void *volatile D_80197B18;
extern void *volatile D_80197B1C;

s32 func_00047a94(void)
{
    s32 pending_flags;
    volatile s32 *active_flags;
    s32 script_base;
    union EndMarker end_marker;
    s8 *timer_ptr;
    s8 *step_index_ptr;
    s32 one;
    s32 two;
    s8 *state_index;
    s32 group_base;
    s32 step_result;
    s32 current_flags;
    u32 requested_flags;
    u8 next_step;
    s32 state_choice;
    volatile s32 *flags_temp;
    volatile u8 *phase_flag;
    s32 tail_one;
    s32 remaining_flags;
    void *helper_label_address;

    helper_label_address = &&helper_result_one;

loop_1:
    if (D_80197B03 == 0) {
        script_base = *(s32 *)0x80197B1C;
    } else {
        script_base = *(s32 *)0x80197B18;
    }

    flags_temp = &D_80197B0C;
    if (*flags_temp & 0x3F) {
        state_index = (s8 *)flags_temp - 0xC;
        step_index_ptr = (s8 *)flags_temp - 0xB;
        one = 1;
        two = 2;
        timer_ptr = (s8 *)flags_temp - 8;
        active_flags = flags_temp;

loop_6:
        group_base = script_base + *(u16 *)(script_base + (*(u8 *)state_index * 2));
        if (*(u16 *)(group_base + (*(u8 *)(state_index + 1) * 2)) != 0xFFFF) {
            end_marker.bits.padding = 0;
            end_marker.bits.value = 0xFFFF;

loop_8:
            step_result = func_00046854(
                script_base + *(u16 *)(group_base + (*(u8 *)step_index_ptr * 2)));
            if (step_result == one) {
                goto helper_result_one;
            }
            if (step_result == two) {
                goto loop_1;
            }
            goto scanner_continue;

helper_result_one:
            if (*(u8 *)0x801936A8 == 0) {
                goto helper_cleanup;
            }
            goto helper_deferred_return;

helper_cleanup:
            resource_free(D_80197B18);
            resource_free(D_80197B1C);
            D_80197B18 = 0;
            D_80197B1C = 0;
            *(s16 *)(step_index_ptr + 5) = 0;
            func_00048294();
            *(s32 *)(step_index_ptr + 0xB) = one;
            return func_00048024();

scanner_continue:
            *(s16 *)timer_ptr = 0;
            next_step = *(u8 *)(timer_ptr - 3) + 1;
            /* KMC barrier: boosts timer_ptr loop-depth weight so timer_ptr gets $s4 and step_index_ptr gets $s5 */
            do {
                *(u8 *)(timer_ptr - 3) = next_step;
            } while (0);
            if (*(u16 *)(group_base + ((next_step & 0xFF) * 2)) == end_marker.whole) {
                goto block_14;
            }
            goto loop_8;
        } else {
block_14:
            *active_flags &=
                ~*(s16 *)(0x8018F2F8 + (*(u8 *)((s8 *)active_flags - 0xC) * 2));
            current_flags = D_80197B0C;
            if (current_flags & 1) {
                *(s8 *)0x80197B00 = 0;
            } else if (current_flags & 2) {
                *((s8 *)active_flags - 0xC) = one;
            } else if (current_flags & 4) {
                *((s8 *)active_flags - 0xC) = two;
            } else if (current_flags & 8) {
                state_choice = 3;
                *((s8 *)active_flags - 0xC) = state_choice;
            } else if (current_flags & 0x10) {
                state_choice = 4;
                *((s8 *)active_flags - 0xC) = state_choice;
            } else if (current_flags & 0x20) {
                state_choice = 5;
                *((s8 *)active_flags - 0xC) = state_choice;
            }

no_active_state:
            remaining_flags = D_80197B0C;
            *(s8 *)0x80197B01 = 0;
            *(s16 *)0x80197B04 = 0;
            if (!(remaining_flags & 0x3F)) {
                goto block_25;
            }
            goto loop_6;
        }
    } else {
block_25:
        phase_flag = &D_80197B03;
        tail_one = 1;
        if (*phase_flag != 0) {
            goto block_36;
        }

        /* KMC barrier: preserves CSE register split between D_80197B10 copy and 6-way bit scan */
        do {
            pending_flags = D_80197B10;
        } while (0);
        *phase_flag = tail_one;
        D_80197B0C = pending_flags;
        requested_flags = D_80197B10;

        if (requested_flags & 1) {
            *(s8 *)0x80197B00 = 0;
        } else if (requested_flags & 2) {
            *(s8 *)0x80197B00 = tail_one;
        } else if (requested_flags & 4) {
            *(s8 *)0x80197B00 = 2;
        } else if (requested_flags & 8) {
            *(s8 *)0x80197B00 = 3;
        } else if (requested_flags & 0x10) {
            *(s8 *)0x80197B00 = 4;
        } else if (requested_flags & 0x20) {
            *(s8 *)0x80197B00 = 5;
        }

        *(s8 *)0x80197B01 = 0;
        *(s16 *)0x80197B04 = 0;
        goto loop_1;

block_36:
        if (!(D_80197B10 & 8)) {
            goto block_39;
        }
        *(u16 *)0x8018F1A0 = 0x8000;
        *(u16 *)0x8018F1A2 = func_00046738(0xFF);
        return D_80197B10 & 8;

helper_deferred_return:
        return *(s32 *)(step_index_ptr + 0x13);

block_39:
        if (*(u16 *)0x8018F1A0 == 0) {
            *(u16 *)0x8018F1A2 = func_00046738(0xFF);
        }
        return 0;
    }
}
