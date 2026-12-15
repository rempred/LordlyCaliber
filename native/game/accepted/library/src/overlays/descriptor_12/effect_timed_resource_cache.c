/*
 * Keep recently requested effect resources for five update ticks. Refresh
 * a matching ResourceEntry16 on access and release its reference on expiry.
 */
#include "game/effect_model_e06_internal.h"

enum {
    RESOURCE_ENTRY_COUNT = 64,
    RESOURCE_ENTRY_LIFETIME = 5,
    RESOURCE_ENTRY_END = 0xFFFF
};

typedef struct ResourceEntry16 {
    s16 remaining;
    u16 code02;
    s32 key04;
    void *data08;
    u16 next0C;
    u16 unknown0E;
} ResourceEntry16;

static u16 D_80220E10;
static ResourceEntry16 *D_80220E14;

extern void *func_00261608(u16 code, s32 key04);

void func_00263690(void)
{
    s32 index;

    D_80220E14 = resource_alloc(RESOURCE_ENTRY_COUNT * sizeof(*D_80220E14));
    bzero(D_80220E14, RESOURCE_ENTRY_COUNT * sizeof(*D_80220E14));
    for (index = 0; index < RESOURCE_ENTRY_COUNT - 1; index++) {
        D_80220E14[index].next0C = index + 1;
    }
    D_80220E10 = 0;
    D_80220E14[index].next0C = RESOURCE_ENTRY_END;
}

void func_00263708(void)
{
    resource_free(D_80220E14);
}

void func_0026372C(void)
{
    ResourceEntry16 *entry;

    for (entry = D_80220E14; entry < D_80220E14 + RESOURCE_ENTRY_COUNT; entry++) {
        if (entry->remaining != 0 && --entry->remaining == 0) {
            func_00260C24(entry->data08);
            /* This store order preserves the retail field-relative addressing
             * in KMC; placing the link store after the clears changes it. */
            entry->next0C = D_80220E10;
            entry->code02 = 0;
            entry->key04 = 0;
            entry->data08 = 0;
            D_80220E10 = entry - D_80220E14;
        }
    }
}

/* Keeping the pop inline retains KMC's separate address and argument copies.
 * Writing the same operations directly in the caller removes both moves. */
static inline ResourceEntry16 *take_resource_entry(void)
{
    ResourceEntry16 *entry;

    if (D_80220E10 == RESOURCE_ENTRY_END) {
        for (;;) {
        }
    }
    entry = &D_80220E14[D_80220E10];
    D_80220E10 = entry->next0C;
    return entry;
}

void *func_002637DC(u16 code, s32 key04)
{
    ResourceEntry16 *entry;

    for (entry = D_80220E14; entry < D_80220E14 + RESOURCE_ENTRY_COUNT; entry++) {
        if (entry->remaining != 0 && entry->code02 == code &&
            entry->key04 == key04) {
            entry->remaining = RESOURCE_ENTRY_LIFETIME;
            return entry->data08;
        }
    }
    entry = take_resource_entry();
    entry->remaining = RESOURCE_ENTRY_LIFETIME;
    entry->code02 = code;
    entry->key04 = key04;
    entry->data08 = func_00261608(code, key04);
    if (entry->data08 == 0) {
        /* The resource-creation failure has its own retail spin. */
        for (;;) {
        }
    }
    return entry->data08;
}

static const u32 s_80220B54[3] = { 0 };
