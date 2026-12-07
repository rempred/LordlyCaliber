#include "game/ovl08_resource_slots.h"

static __inline__ void release_slot(Ovl08ResourceSlot *slot)
{
    Ovl08ResourceMessage *message = &slot->message;
    switch (slot->kind) {
    case 2:
        boot_command_stream_resource_node_dispatch(message->request.key, message->request.index, -17);
        break;
    case 3:
        boot_command_stream_resource_node_dispatch(message->request.key, message->request.index, -20,
                                                   message->request.variant);
        break;
    case 4:
    case 5:
        boot_command_stream_resource_node_dispatch(0x0209D322, message->short_key, -17);
        break;
    case 6:
        resource_free(slot->resource);
        break;
    }
    slot->next = D_801FDA02;
    D_801FDA02 = slot - D_801FDA54;
    slot->kind = 0;
    slot->references = 0;
}

static __inline__ Ovl08ResourceSlot *find_resource(void *resource)
{
    Ovl08ResourceSlot *slot = 0;
    s32 i;
    for (i = 0; i < D_801FDA00; i++) {
        Ovl08ResourceSlot *entry = &D_801FDA54[i];
        if (entry->kind && entry->resource == resource) {
            slot = entry;
            break;
        }
    }
    return slot;
}

void func_00145290(void *resource)
{
    Ovl08ResourceSlot *slot = find_resource(resource);
    if (!slot) {
        for (;;) {
        }
    }
    if (--slot->references == 0) {
        release_slot(slot);
    }
}
