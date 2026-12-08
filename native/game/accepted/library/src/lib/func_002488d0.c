#include "common/types.h"
#include "game/army_records.h"

extern u8 D_80193BF3[][0x38];
extern void memset_00023780(void *destination, s32 size);
extern u8 func_8016BFC0(void);
extern u8 func_801D4880(u8 index);
extern void func_8016C150(u8 index);

s32 func_002488D0(u8 *staged, u32 selector)
{
    SquadRecord *record;
    u32 i;

    if ((u8)selector == 0xFF) {
        for (i = 0; (u8)i < 30; i++) {
            if ((g_squad_records[(u8)i].flags & 1) == 0) {
                selector = i;
                break;
            }
        }
        if ((u8)i == 30) {
            return 1;
        }
    }
    record = &g_squad_records[(u8)selector];
    memset_00023780(record, 0x19);
    record->number = func_8016BFC0();
    record->flags = 1;
    /* Keep the increments on their separate paths. GCC 2.7.2 otherwise
     * advances the wide counter in the first test's unconditional delay slot. */
    for (i = 0; (u8)i < 5;) {
        if (staged[(u8)i * 8] != 0) {
            if (staged[(u8)i * 8 + 1] != 0) {
                record->members[(u8)i] = staged[(u8)i * 8];
                record->positions[(u8)i] = staged[(u8)i * 8 + 1] - 1;
            }
            i++;
        } else {
            i++;
        }
    }
    record->field_18 = func_801D4880(selector);
    /* Mark status bit 1 on the first persistent character. */
    D_80193BF3[record->members[0]][0] |= 2;
    func_8016C150(selector);
    return 0;
}
