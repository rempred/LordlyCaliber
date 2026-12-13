#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/boot_mode_message_fields.h"

typedef struct {
    u8 flags;
    u8 pad_01[0x85];
    u8 field_86;
    u8 pad_87[0x21];
} SceneSlot;

extern u8 D_801936E0;
extern u8 D_8018F330[];
extern u8 D_8018F344[];
extern u8 D_8019EE50[];
extern SceneSlot D_800E82CA[];
extern u8 D_8018F481;
extern u8 D_8018F360[];
extern u8 D_801AD5A0[];

int func_0000735C(unsigned short, void *, short, short, unsigned short, unsigned short, unsigned short);
void func_0004f1bc(void);
void func_0004ef60(void);
void func_00042714(void);
s32 func_00007714(unsigned int p);

void *func_000495e0(void)
{
    u8 *scene = D_8018F330;
    if (D_801936E0) {
        scene = D_8018F344;
    }
    return scene;
}

void func_00049604(void)
{
    func_0004f1bc();
    func_0004ef60();
    func_00003564(0, 2, 1, 0x200, 1, 0x80, 0x3700);
    D_800E82CA[func_0000735C(0xC000, D_8019EE50, 0, 0, 0x13F, 0xEF, 0xF000)].field_86 = D_8018F481;
}

void func_000496ac(void)
{
}

void func_000496b4(void)
{
    func_00042714();
}

void func_000496d0(void)
{
    s32 slot_index = func_00007714((unsigned int)D_8019EE50);
    if (slot_index >= 0) {
        D_800E82CA[slot_index].flags |= 2;
    }
    D_80079618(-0x11);
}

void *func_00049730(void)
{
    return D_8018F360;
}

void func_0004973c(void)
{
    func_00003564(0, 10, 10, 0x100, 10, 0x200, 0x2000);
    func_0000735C(0xC000, D_801AD5A0, 0, 0, 0x13F, 0xEF, 0xF000);
}

void func_000497ac(void)
{
}

void func_000497b4(void)
{
}

void func_000497bc(void)
{
    s32 slot_index = func_00007714((unsigned int)D_801AD5A0);

    if (slot_index >= 0) {
        D_800E82CA[slot_index].flags |= 2;
    }
    D_80079618(-0x11);
}
