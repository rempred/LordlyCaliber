/*
 * Cache effect resources by type and two keys. Track
 * references in ResourceSlot records and return each slot
 * to the free list when its last reference is released.
 */
#include "common/types.h"

typedef struct ResourceSlot {
    u16 unknown00;
    u16 code02;
    s32 key04;
    s32 key08;
    void *data0C;
    u16 next;
    u16 unknown12;
} ResourceSlot;

enum {
    RESOURCE_SLOT_COUNT = 128,
    RESOURCE_CACHE_COUNT = 32,
    RESOURCE_SLOT_END = 0xFFFF
};

extern s32 D_80220CA0;
s32 D_80220CA4;
ResourceSlot *D_80220CA8;
s32 D_80220CAC;
s32 D_80220CB0;
extern ResourceSlot *D_80220CB8[];

extern void *resource_alloc(unsigned int size);
extern void bzero(void *, int);
extern void *resource_free(void *pointer);

void func_00260420(void)
{
    s32 i;

    D_80220CA0 = RESOURCE_SLOT_COUNT;
    D_80220CA8 = resource_alloc(RESOURCE_SLOT_COUNT * sizeof(ResourceSlot));
    bzero(D_80220CA8, RESOURCE_SLOT_COUNT * sizeof(ResourceSlot));
    for (i = 0; i < D_80220CA0 - 1; i++) {
        D_80220CA8[i].next = i + 1;
    }
    D_80220CAC = RESOURCE_CACHE_COUNT;
    D_80220CA4 = 0;
    D_80220CB0 = 0;
    D_80220CA8[i].next = RESOURCE_SLOT_END;
    bzero(D_80220CB8, RESOURCE_CACHE_COUNT * sizeof(*D_80220CB8));
}

static inline void clear_resource_slots(void)
{
    s32 index;
    for (index = 0; index < D_80220CA0; index++) {
        if (D_80220CA8[index].data0C != 0) {
            resource_free(D_80220CA8[index].data0C);
        }
    }
    bzero(D_80220CA8, D_80220CA0 * sizeof(ResourceSlot));
}

void func_002604F0(void)
{
    clear_resource_slots();
}

void func_00260580(void)
{
    clear_resource_slots();
    resource_free(D_80220CA8);
}

/* A do/while (0) wrapper swaps the key and capacity registers in KMC.
 * Keep this return-only macro as a compound block. */
#define RETURN_CACHED_SLOT(slot) \
    { \
        if (++D_80220CB0 >= capacity) { \
            D_80220CB0 = 0; \
        } \
        D_80220CB8[D_80220CB0] = (slot); \
        return (slot); \
    }

static ResourceSlot *func_0026061C(void *data)
{
    s32 remaining = D_80220CAC;
    s32 index = D_80220CB0;
    s32 count;
    ResourceSlot *lower;
    ResourceSlot *middleLower;
    ResourceSlot *middleUpper;
    ResourceSlot *upper;
    s32 capacity;

    if (remaining > 0) {
        do {
            if (index < 0) {
                index = D_80220CAC - 1;
            }
            lower = D_80220CB8[index];
            if (lower != 0 && lower->data0C == data) {
                return lower;
            }
            remaining--;
            index--;
        } while (remaining > 0);
    }

    lower = D_80220CA8;
    remaining = 0;
    index = 0;
    count = D_80220CA0;
    capacity = D_80220CAC;
    middleLower = lower + count / 2;
    middleUpper = middleLower + 1;
    upper = lower + (count - 1);
    do {
        if (lower->data0C == data) {
            RETURN_CACHED_SLOT(lower);
        }
        if (middleLower->data0C == data) {
            RETURN_CACHED_SLOT(middleLower);
        }
        if (middleUpper->data0C == data) {
            RETURN_CACHED_SLOT(middleUpper);
        }
        if (upper->data0C == data) {
            RETURN_CACHED_SLOT(upper);
        }
        lower++;
        middleLower--;
        middleUpper++;
        upper--;
        if ((u32)middleLower < (u32)lower) {
            index = 1;
        }
        if ((u32)upper < (u32)middleUpper) {
            remaining = 1;
        }
    } while (!(index & remaining));
    return 0;
}

#define SLOT_MATCHES(slot, kind) \
    ((slot)->data0C != 0 && (slot)->code02 == (kind) && \
     (slot)->key04 == key04 && (slot)->key08 == key08)

static ResourceSlot *func_00260828(s32 value, s32 key04, s32 key08)
{
    s32 remaining = D_80220CAC;
    s32 index = D_80220CB0;
    s32 ringLength = remaining;
    s32 codeLow;
    ResourceSlot *lower;
    ResourceSlot *middleLower;
    ResourceSlot *middleUpper;
    ResourceSlot *upper;
    s32 capacity;

    if (remaining > 0) {
        do {
            if (index < 0) {
                index = ringLength - 1;
            }
            lower = D_80220CB8[index];
            if (lower != 0 && SLOT_MATCHES(lower, (u16)value)) {
                return lower;
            }
            remaining--;
            index--;
        } while (remaining > 0);
    }

    lower = D_80220CA8;
    remaining = 0;
    index = 0;
    /* Reusing the incoming word for the count after saving its low halfword
     * avoids the extra argument-saving move emitted for a separate count. */
    codeLow = (u16)value;
    value = D_80220CA0;
    capacity = D_80220CAC;
    middleLower = lower + value / 2;
    middleUpper = middleLower + 1;
    upper = lower + (value - 1);
    do {
        if (SLOT_MATCHES(lower, codeLow)) {
            RETURN_CACHED_SLOT(lower);
        }
        if (SLOT_MATCHES(middleLower, codeLow)) {
            RETURN_CACHED_SLOT(middleLower);
        }
        if (SLOT_MATCHES(middleUpper, codeLow)) {
            RETURN_CACHED_SLOT(middleUpper);
        }
        if (SLOT_MATCHES(upper, codeLow)) {
            RETURN_CACHED_SLOT(upper);
        }
        lower++;
        middleLower--;
        middleUpper++;
        upper--;
        if ((u32)middleLower < (u32)lower) {
            index = 1;
        }
        if ((u32)upper < (u32)middleUpper) {
            remaining = 1;
        }
    } while (!(index & remaining));
    return 0;
}

#undef SLOT_MATCHES
#undef RETURN_CACHED_SLOT

void *func_00260B0C(u16 code, s32 key04, s32 key08)
{
    void *data = 0;
    ResourceSlot *slot = func_00260828(code, key04, key08);

    if (slot != 0) {
        data = slot->data0C;
    }
    return data;
}

void func_00260B44(void *data)
{
    ResourceSlot *slot = D_80220CA8;
    s32 i;

    for (i = 0; i < D_80220CA0; i++, slot++) {
        if (slot->data0C == data) {
            slot->unknown00++;
            return;
        }
    }
}

ResourceSlot *func_00260B98(void)
{
    ResourceSlot *slot;

    if (D_80220CA4 == RESOURCE_SLOT_END) {
        /* Retail spins here when the free-list sentinel is reached. */
        for (;;) {
        }
    }
    slot = &D_80220CA8[D_80220CA4];
    D_80220CA4 = slot->next;
    if (++D_80220CB0 >= D_80220CAC) {
        D_80220CB0 = 0;
    }
    D_80220CB8[D_80220CB0] = slot;
    slot->data0C = slot;
    return slot;
}

static inline void release_slot(ResourceSlot *slot)
{
    slot->next = D_80220CA4;
    D_80220CA4 = slot - D_80220CA8;
    resource_free(slot->data0C);
    slot->data0C = 0;
    slot->unknown00 = 0;
    slot->code02 = 0;
    slot->key04 = 0;
    slot->key08 = 0;
}

void func_00260C24(void *data)
{
    ResourceSlot *slot;

    if (data != 0) {
        slot = func_0026061C(data);
        if (slot != 0 && --slot->unknown00 == 0) {
            release_slot(slot);
        }
    } else {
        /* Retail does not return when passed a null pointer. */
        for (;;) {
        }
    }
}

void func_00260CE0(u16 code, s32 key04, s32 key08)
{
    ResourceSlot *slot = func_00260828(code, key04, key08);

    if (slot != 0) {
        if (--slot->unknown00 == 0) {
            release_slot(slot);
        }
    } else {
        /* Retail spins if the typed lookup finds no entry. */
        for (;;) {
        }
    }
}
