#include "game/scenario_1b_scene.h"
#include "game/character_record.h"
#include "game/character_display_records.h"
extern u8 *D_8021C9B8;
extern unsigned long long D_8021C9C0_mask[2];
void *resource_alloc(u32);
u32 func_0002def4(u32);
void *func_0002dfb8(void *, u32);
void bzero(void *, s32);
s32 func_00131480(void *, s32);

u8 func_001B7414(void)
{
    s32 member, unit;
    u8 count;
    D_8021C9B8 = resource_alloc(func_0002def4(0x3188AE));
    func_0002dfb8(D_8021C9B8, 0x3188AE);
    member = 1;
    count = 0;
    for (; member < 100; member++) {
        u8 cls = D_80193BC0[member].record.primary_class_id;
        u8 base = D_80193BC0[member].record.secondary_class_id;
        if (((D_80193BC0[member].record.hp == 0) & (cls != 0)) && (D_8021C9B8[cls - 1] & 16) &&
            (D_8021C9B8[base - 1] & 16))
            count++;
    }
    bzero(D_8021C9C0_mask, 16);
    for (member = 1; member < 100; member++) {
        for (unit = 0; unit < 30; unit++) {
            s32 slot;
            for (slot = 0; slot < 5; slot++) {
                if (D_801971F2[unit].members[slot] == member) {
                    if (func_00131480(D_801F0CB0[unit], 30)) {
                        /* KMC emits a word shift here. On the R4300, counts 32..63 wrap within the word.
                         */
                        D_8021C9C0_mask[member / 64] |= (s32)(1U << (member % 64));
                    }
                    goto next_member;
                }
            }
        }
    next_member:;
    }
    return count;
}
