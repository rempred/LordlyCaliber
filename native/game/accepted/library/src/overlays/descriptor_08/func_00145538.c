#include "game/ovl08_resource_slots.h"

#include "common/bcopy.h"
extern void memset_00023780(void *destination, int bytes);
extern u8 *func_001453E8(u16 variant);

static __inline__ s32 message_differs(u8 *stored, u8 *requested, s32 remaining)
{
    do {
        if (*stored != *requested) {
            return 1;
        }
        stored++;
        requested++;
    } while (--remaining);
    return 0;
}

static __inline__ Ovl08ResourceSlot *find_slot(s32 kind, Ovl08ResourceMessage *message)
{
    s32 i;
    Ovl08ResourceSlot *match = 0;
    i = 0;
    if (D_801FDA00 > 0)
        do {
            Ovl08ResourceSlot *slot = (Ovl08ResourceSlot *)(i * sizeof(*slot) + (u32)D_801FDA54);
            if (slot->kind == (u8)kind && !message_differs(slot->message.bytes, message->bytes, 8)) {
                match = (Ovl08ResourceSlot *)(i * sizeof(*slot) + (u32)D_801FDA54);
                break;
            }
        } while (++i < D_801FDA00);
    return match;
}

static __inline__ Ovl08ResourceSlot *allocate_slot(void)
{
    Ovl08ResourceSlot *slot;
    if (D_801FDA02 == 0xFF) {
        for (;;) {
        }
    }
    slot = &D_801FDA54[D_801FDA02];
    D_801FDA02 = slot->next;
    slot->kind = 0;
    slot->references = 0;
    slot->resource = 0;
    memset_00023780(&slot->message, 8);
    return slot;
}

u8 *func_00145538(s32 kind, void *request)
{
    /* Retail leaves eight bytes between the outgoing arguments and saved registers. */
    s32 frame_space[2];
    Ovl08ResourceMessage *message;
    s32 resource_kind;
    Ovl08ResourceSlot *slot;
    message = request;
    resource_kind = kind;
    slot = find_slot(resource_kind, message);
    if (slot) {
        if (slot->references > 0xFFFEU) {
            for (;;) {
            }
        }
        slot->references++;
        goto acquired;
    }
    slot = allocate_slot();
    slot->kind = resource_kind;
    slot->references = 1;
    memcpy(message, &slot->message, 8);
    resource_kind = (u8)resource_kind;
    switch ((u8)resource_kind) {
    case 2:
        slot->resource = boot_command_stream_dispatch(message->request.key, message->request.index, -2);
        break;
    case 3:
        slot->resource = boot_command_stream_dispatch(message->request.key, message->request.index, -3,
                                                      message->request.variant);
        break;
    case 4:
        slot->resource = boot_command_stream_dispatch(0x0209D322, message->short_key, -10);
        break;
    case 5:
        slot->resource = boot_command_stream_dispatch(0x0209D322, message->short_key, -1);
        break;
    case 6:
        slot->resource = func_001453E8(message->bytes[0]);
        break;
    }
acquired:
    return slot->resource;
}
