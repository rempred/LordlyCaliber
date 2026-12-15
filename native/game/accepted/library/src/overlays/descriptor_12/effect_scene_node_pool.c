/*
 * Manage 256 E03Pool80 slots for battle scene nodes.
 * Allocate a bare node or install a callback and append it
 * to the primary scene list, then recycle the slot on removal.
 */
#include "common/types.h"

/* The private definitions precede the shared extern declarations to retain internal linkage. */
static u16 D_80220D50;
static u32 D_80220D54;
static struct E03Pool80 *D_80220D58;

#include "game/effect_runtime_e03_internal.h"

void func_00261C90(void)
{
    E03Pool80 *slot;
    u32 last;
    u32 index;

    D_80220D54 = 0x100;
    slot = resource_alloc(0x100 * sizeof(*slot));
    last = D_80220D54 - 1;
    D_80220D58 = slot;
    D_80220D50 = 0;

    for (index = 0; index < last; index++, slot++) {
        slot->next_00 = index + 1;
    }
    slot->next_00 = 0xFFFF;
}

void func_00261D00(void)
{
    resource_free(D_80220D58);
}

void *func_00261D24(void)
{
    E03Pool80 *record;

    if (D_80220D50 != 0xFFFF) {
        record = &D_80220D58[D_80220D50];
        D_80220D50 = record->next_00;
    } else {
        /* The original pool-exhaustion branch spins at ROM 00261D58. */
        for (;;) {
        }
    }
    record->field_18 = 1;
    record->field_10 = 0;
    record->field_0C = 0;
    record->field_08 = 0;
    record->field_14 = 0;
    return &record->field_04;
}

static inline void release_pool_record(void *payload)
{
    E03Pool80 *record;

    record = (E03Pool80 *)((u8 *)payload - 4);
    record->next_00 = D_80220D50;
    D_80220D50 = record - D_80220D58;
}

void func_00261D7C(void *payload)
{
    release_pool_record(payload);
}

/* The inline helper preserves KMC allocation and return-value lifetimes. */
static inline void *allocate_pool_record(void)
{
    E03Pool80 *record;

    if (D_80220D50 != 0xFFFF) {
        record = &D_80220D58[D_80220D50];
        D_80220D50 = record->next_00;
    } else {
        for (;;) {
        }
    }
    record->field_10 = 0;
    record->field_0C = 0;
    record->field_08 = 0;
    record->field_14 = 0;
    record->field_18 = 1;
    return &record->field_04;
}

void *func_00261DA8(void *value)
{
    void *payload;

    payload = allocate_pool_record();
    if (payload != 0) {
        *(s32 *)payload = (s32)value;
        battle_scene_append_primary_node(payload);
    }
    return payload;
}

void func_00261E30(void *payload)
{
    if (payload != 0) {
        func_001F0F90(payload);
        release_pool_record(payload);
    }
}
