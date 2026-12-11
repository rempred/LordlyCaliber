#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/unit_cleanup.h"

extern u8 g_scenario_character_records[];
extern u16 D_801953F4[120];
extern u8 D_801974DE[];
extern u8 D_801969B9[];
extern void *resource_free(void *resource);
extern void memset_00023780(void *destination, s32 bytes);

void stage_cleanup_runtime_units_and_enemies(void)
{
    s32 index;
    u8 *character_bytes;
    u8 *status_flags;
    s32 offset;
    u32 address;
    LegionRecord *last_record;

    for (index = 0; index < g_map_unit_active_count; index++) {
        MapUnit *unit = g_map_unit_ptrs[index];
        void *fieldA8;

        func_0010746C(unit);
        fieldA8 = *(void **)((u8 *)unit + 0xA8);
        if (fieldA8 != 0) {
            resource_free(fieldA8);
        }
        memset_00023780(unit, 0xC0);
    }

    index = 1;
    /* An integer base preserves the shared address before both byte offsets.
       Pointer CSE instead folds the base into a cursor and drops a retail instruction. */
    /* The character cursor starts at slot 1 and the flag cursor at its +0x33 status byte. */
    address = (u32)g_scenario_character_records;
    status_flags = (u8 *)(address + 0x67);
    character_bytes = (u8 *)(address + 0x34);
    for (; index < 99; index++) {
        memset_00023780(character_bytes, 0x34);
        character_bytes += 0x34;
        /* Keep the flag publication after the clear call, as in the ROM. */
        *status_flags &= 0x7F;
        status_flags += 0x34;
    }

    for (index = 119; index >= 0; index--) {
        D_801953F4[index] = 0;
    }

    index = 30;
    {
        u8 *rows25 = D_801974DE;
        for (; index < 50; index++) {
            memset_00023780(rows25, 25);
            rows25 += 25;
        }
    }

    index = 0;
    last_record = g_legion_records;
    offset = 0;
    for (; index < 10; index++, offset += 11) {
        if (D_801969B9[offset] & 0x80) {
            memset_00023780(last_record, 11);
        }
        last_record++;
    }
}
