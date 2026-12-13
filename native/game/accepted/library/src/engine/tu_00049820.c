#include "common/bcopy.h"
#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/boot_mode_message_fields.h"
#include "game/ovl04_window_records.h"

extern u8 D_8018F380[];
extern u8 D_801A07D0[];

s32 D_80190F20;
s32 D_801951A4;

extern u8 *D_801977CC;
extern void *D_800C4BB8;
extern u16 g_state_slot_status;
extern u8 D_800E82CA[][sizeof(Scene)];

int func_0000735C(unsigned short, void *, short, short, unsigned short, unsigned short, unsigned short);
void *resource_alloc_mode1_wrapper(unsigned int size);
void func_00019fc0(void);
s32 func_00007714(unsigned int resource);

void *func_00049820(void)
{
    return D_8018F380;
}

void func_0004982c(void)
{
    func_00003564(0, 1, 1, 0x80, 1, 0x80, 0x2000);
    D_801977CC = resource_alloc_mode1_wrapper(0x25800);
    D_80190F20 = func_0000735C(0xC000, D_801A07D0, 0, 0, 0x13F, 0xEF, 0xF000);
    g_state_slot_records[D_80190F20].unk88 = D_801951A4;
    g_state_slot_records[D_80190F20].unk8B |= 1;
}

void func_00049918(void)
{
    func_00019fc0();
    if (g_state_slot_records[D_80190F20].unk8B & 2) {
        bcopy(D_800C4BB8, D_801977CC, 0x25800);
        g_state_slot_records[D_80190F20].flags2 |= 2;
        g_state_slot_status = 0xFFFE;
    }
}

static void func_000499C4(void)
{
}

void func_000499cc(void)
{
    s32 slot_index = func_00007714((unsigned int)D_801A07D0);

    if (slot_index >= 0) {
        D_800E82CA[slot_index][0] |= 2;
    }
    D_80079618(-0x11);
}
