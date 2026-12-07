#include "game/boot_command_stream.h"

typedef unsigned char u8;
typedef signed int s32;
typedef struct {
    u8 bytes[0xA8];
} SceneSlot;
extern u8 D_801AD5A0[];
extern SceneSlot D_800E82CA[];
s32 func_00007714(unsigned int resource);

void func_000497bc(void)
{
    s32 slot_index = func_00007714((unsigned int)D_801AD5A0);

    if (slot_index >= 0) {
        D_800E82CA[slot_index].bytes[0] |= 2;
    }
    D_80079618(-0x11);
}
