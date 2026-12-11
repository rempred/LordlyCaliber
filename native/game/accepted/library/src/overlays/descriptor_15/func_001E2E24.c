#include "game/descriptor_15_tasks.h"
#include "game/boot_mode_message_fields.h"
#include "common/bcopy.h"

extern u8 D_801B93F0[];
void func_001E9138(void);
void func_001E9170(void);
void func_0004ef60(void);
void func_001E0B60(void);
void func_801AAAC0(void);
void bzero(void *buffer, s32 bytes);
void *resource_load_decompressed(u32 key);
s32 func_00050620(u8 **cursor);
u8 *func_000507e8(s32 id);

static inline void initialize_tasks(void)
{
    Descriptor15Task *task;
    s32 index;

    D_801BA5DA = 3;
    D_801B94BC = resource_alloc(3 * sizeof(Descriptor15Task));
    D_801BA6E4 = D_801B94BC;
    for (index = 0; index < D_801BA5DA; index++) {
        D_801BA6E4[index].callback = 0;
    }
    task = D_801BA6E4;
    for (index = 1; index < D_801BA5DA; index++) {
        task->next = index;
        task++;
    }
    task->next = 0xFFFF;
}

void func_001E2E24(void)
{
    s16 index;
    u8 **records;
    u8 *cursor;
    Descriptor15TaskScene *scene;

    func_001E9138();
    initialize_tasks();
    func_00003564(0, 1, 1, 0x200, 1, 0x800, 0x2000);
    D_801B94B8 = resource_alloc(sizeof(*D_801B94B8));
    bzero(D_801B94B8, sizeof(*D_801B94B8));
    func_001E9170();
    func_0004ef60();
    {
        Descriptor15TaskScene *owner = D_801B94B8;
        void *texture = resource_load_decompressed(0x1DD375A);
        cursor = D_801B93F0;
        owner->fieldD0 = texture;
    }
    scene = D_801B94B8;
    scene->records = resource_alloc(53 * 0x70);
    records = &scene->records;
    for (index = 0; *cursor != 0; index++) {
        u8 *source = func_000507e8((s16)func_00050620(&cursor));
        if (source != 0) {
            memcpy(source, *records + index * 0x70, 0x70);
        } else {
            bzero(*records + index * 0x70, 0x70);
        }
    }
    func_001E0B60();
    func_801AAAC0();
}
