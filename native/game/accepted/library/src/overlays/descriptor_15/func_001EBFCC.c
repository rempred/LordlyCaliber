#include "common/types.h"

extern u8 *D_801B989C;
void func_001E91C0(void);
void func_001E9154(void);
void *resource_free(void *);

static inline void release_slots(void)
{
    s16 index;
    u8 **slots[] = {
        (u8 **)(D_801B989C + 0x18), (u8 **)(D_801B989C + 0x40),
        (u8 **)(D_801B989C + 0x68), (u8 **)(D_801B989C + 0x90),
        (u8 **)(D_801B989C + 0xB8), (u8 **)(D_801B989C + 0xE0),
        (u8 **)(D_801B989C + 0x108), 0
    };

    for (index = 0; slots[index]; index++) {
        u8 **slot = slots[index];
        if (slot[0]) {
            resource_free(slot[0]);
            resource_free(slot[1]);
            slot[0] = 0;
            slot[1] = 0;
        }
    }
}

void func_001EBFCC(void)
{
    u8 *state;

    func_001E91C0();
    state = D_801B989C;
    if (*(void **)(state + 8)) {
        resource_free(*(void **)(state + 8));
        *(void **)(state + 8) = 0;
    }
    release_slots();
    resource_free(D_801B989C);
    D_801B989C = 0;
    func_001E9154();
}
