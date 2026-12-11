#include "common/types.h"
#include "game/army_records.h"
#include "game/map_unit.h"

/* Word-aligned copy extents observed in this body; no field meanings implied. */
typedef struct { u32 words[2400]; } Q7Copy2580;
typedef struct { u32 words[184]; } Q7Copy2E0;
typedef struct { u32 words[22]; } Q7Copy58;
extern Q7Copy2580 g_map_unit_pool, D_801910F0;
extern Q7Copy2E0 D_801F0D90, D_801936E8;
extern Q7Copy58 D_80193B60;
extern Q7Copy58 *D_8018F58C;
extern s32 D_801951A8;
extern u8 D_801971F1[], D_801977F6[];
extern u8 D_801F1038, D_801F365D;
extern void map_unit_init_from_squad(s32);
extern void func_00128E80(void);
extern s32 func_80186210(s32);
extern void func_00129268(void);
extern void stage_update_day_night_class_forms(s32);

static __inline__ void restore_first_blocks(void)
{
    g_map_unit_pool = D_801910F0;
    D_801F0D90 = D_801936E8;
}

static __inline__ void restore_last_block(void)
{
    g_map_unit_active_count = D_801951A8;
    *D_8018F58C = D_80193B60;
}

static __inline__ void select_records(void)
{
    s32 index = 0;
    u8 *unit = (u8 *)&g_map_unit_pool;
    SquadRecord *metadata = g_squad_records;
    for (; index < 50; ++index) {
        if (!(metadata->flags & 4)) {
            if (index < 30 || !(*(u32 *)unit & 0x11))
                map_unit_init_from_squad(index);
        }
        unit += 0xC0;
        metadata++;
    }
}

static __inline__ void update_flag(void)
{
    if (func_80186210(18))
        D_801F365D |= 2;
    else
        D_801F365D &= 0xFD;
}

void stage_init_or_restore_map_units(s32 mode)
{
    s32 index;
    s32 count;
    /* Preserve the eight unused bytes in the original 40-byte frame. */
    volatile u32 frame_pad[2];
    s32 metadata_offset;
    u8 *mapping;
    MapUnit **unit_slot;
    u8 *unit;

    if (mode == 0) {
        for (index = 0; index < 50; ++index)
            map_unit_init_from_squad(index);
        g_map_unit_active_count = index;
        goto finish_restore;
    }
    if (mode == 1) {
        restore_first_blocks();
        restore_last_block();
        select_records();
        goto finish_restore;
    }
    if ((mode == 2) | (mode == 5)) {
        restore_first_blocks();
        restore_last_block();
        select_records();
        func_00128E80();
        update_flag();
        goto finalize;
    }
    if (mode == 3) {
        restore_first_blocks();
        restore_last_block();
        select_records();
        func_00128E80();
        update_flag();
        goto finalize;
    }
    if (mode != -1)
        goto finalize;
    restore_first_blocks();
    g_map_unit_active_count = D_801951A8;
    if (D_801F1038 == 0)
        *D_8018F58C = D_80193B60;
    select_records();

finish_restore:
    func_00128E80();

finalize:
    count = g_map_unit_active_count;
    index = 0;
    if (count > 0) {
        unit_slot = g_map_unit_ptrs;
        unit = (u8 *)&g_map_unit_pool;
        do {
            *unit_slot++ = (MapUnit *)unit;
            unit += 0xC0;
            ++index;
        } while (index < count);
    }
    index = 30;
    count = 0;
    mapping = D_801977F6;
    metadata_offset = 30 * 25;
    do {
        u32 flags = D_801971F1[metadata_offset];
        /* Keep the two flag tests as separate guards. */
        if (flags & 1) {
            if (!(flags & 0x80)) {
                *mapping = count + 30;
                ++count;
            } else {
                *mapping = 0;
            }
        } else {
            *mapping = 0;
        }
        ++mapping;
        metadata_offset += 25;
        ++index;
    } while (index < 50);
    index = 30;
    {
        /* This scan has a separate pointer lifetime from the first map pass. */
        u8 *remaining = D_801977F6;
        for (; index < 50; ++index) {
            if (*remaining == 0)
                *remaining = index + count;
            ++remaining;
        }
    }
    func_00129268();
    stage_update_day_night_class_forms(2);
}
