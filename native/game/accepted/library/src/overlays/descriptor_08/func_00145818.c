#include "game/ovl08_resource_slots.h"

extern void memset_00023780(void *destination, int bytes);

static __inline__ s32 message_differs(u8 *stored, u8 *requested, s32 remaining)
{
    do {
        if (*stored != *requested)
            return 1;
        stored++;
        requested++;
    } while (--remaining);
    return 0;
}

static __inline__ Ovl08ResourceSlot *find_slot(u8 kind, Ovl08ResourceMessage *message)
{
    s32 i;
    Ovl08ResourceSlot *match = 0;
    i = 0;
    if (D_801FDA00 > 0)
        do {
            Ovl08ResourceSlot *slot = (Ovl08ResourceSlot *)(i * sizeof(*slot) + (u32)D_801FDA54);
            if (slot->kind == kind && !message_differs(slot->message.bytes, message->bytes, 8)) {
                match = (Ovl08ResourceSlot *)(i * sizeof(*slot) + (u32)D_801FDA54);
                break;
            }
        } while (++i < D_801FDA00);
    return match;
}

u8 *func_00145818(u32 key, u8 index, u8 variant)
{
    Ovl08ResourceMessage storage[2];
    Ovl08ResourceSlot *slot;
    Ovl08ResourceMessage *message = storage;
    memset_00023780(storage, 8);
    message->request.key = key;
    message->request.index = index;
    message->request.variant = variant;
    slot = find_slot(3, storage);
    if (!slot) {
        for (;;) {
        }
    }
    return slot->resource;
}
