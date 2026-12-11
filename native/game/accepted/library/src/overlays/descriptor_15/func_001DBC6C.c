#include "common/types.h"
#include "common/bcopy.h"
#include "game/boot_mode_message_fields.h"

extern u8 D_80187030;
extern s32 D_801B863C[];
extern void *D_801BA550;
extern u8 *D_801BA554;
extern s32 *D_801BA558;
extern s32 *D_801BA55C;
extern s32 D_801BA6EC, D_801BA6F0;
extern u8 D_801BA6E1;

void func_001CF960(void);
void func_001CF3EC(void);
void func_0004ef60(void);
void func_00051cc0(void);
void func_00050604(void);
void *resource_alloc(u32 bytes);
void bzero(void *buffer, s32 bytes);

void func_001DBC6C(void)
{
    s32 *state;
    u32 limit;
    u8 full_list;
    s32 copied;
    u32 index;
    s32 *entry;
    u32 byte_offset;

    func_001CF960();
    func_001CF3EC();
    func_0004ef60();
    func_00051cc0();
    func_00050604();
    D_801BA550 = resource_alloc(28);
    bzero(D_801BA550, 28);
    D_801BA558 = 0;
    D_801BA554 = resource_alloc(8);
    bzero(D_801BA554, 8);

    state = D_801BA550;
    full_list = D_80187030;
    state[0] = -1;
    state[3] = 0;
    state[4] = 61;
    limit = 61;
    if (full_list == 0) {
        limit = 59;
    }
    state[4] = limit;
    state[5] = 8;
    D_801BA55C = resource_alloc(state[4] * sizeof(s32));

    copied = 0;
    index = 0;
    entry = D_801B863C;
    byte_offset = 0;
    for (; index < 61; entry++, index++, byte_offset += sizeof(*entry)) {
        s32 *destination;

        if (!D_80187030) {
            s32 id = *(s32 *)((u8 *)D_801B863C + byte_offset);
            if (id == 13 || id == 14) {
                continue;
            }
        }
        destination = D_801BA55C + copied;
        memcpy(entry, destination, sizeof(*entry));
        copied++;
    }

    D_801BA6EC = 0;
    D_801BA6F0 = 0;
    D_801BA6E1 = 0;
    func_00003564(0, 1, 1, 0x20, 1, 0x40, 0x1000);
}

static void func_001DBE0C(void)
{
}
