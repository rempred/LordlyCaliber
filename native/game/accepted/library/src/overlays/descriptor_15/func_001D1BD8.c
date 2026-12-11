#include "common/types.h"

typedef struct {
    void *data;
    s16 x, y;
    u8 field08[0x1C];
} Slot1CE;

extern Slot1CE *D_801B80C0;
void *resource_free(void *pointer);
void func_001CF9C0(void);

static inline void free_slot(Slot1CE *slot)
{
    if (slot->data != 0) {
        resource_free(slot->data);
        slot->data = 0;
    }
}

void func_001D1BD8(void)
{
    s32 index;
    for (index = 0; index < 4; index++) {
        free_slot(&D_801B80C0[index]);
    }
    for (index = 0; index < 3; index++) {
        free_slot(&D_801B80C0[index + 4]);
    }
    for (index = 0; index < 3; index++) {
        free_slot(&D_801B80C0[index + 7]);
    }
    free_slot(&D_801B80C0[10]);
    free_slot(&D_801B80C0[11]);
    free_slot(&D_801B80C0[12]);
    free_slot(&D_801B80C0[16]);
    free_slot(&D_801B80C0[13]);
    free_slot(&D_801B80C0[14]);
    free_slot(&D_801B80C0[15]);
    resource_free(D_801B80C0);
    D_801B80C0 = 0;
    func_001CF9C0();
}
