#include "common/bcopy.h"
#include "game/boot_slot_payload.h"

extern void *func_000016C4(void *pointer);

void func_00008564(BootStateSlotPayload *payload, void *destination)
{
    if (payload != 0) {
        func_00023460((unsigned char *)payload + 6, destination, payload->payload_size_02);
        func_000016C4(payload);
    }
}
