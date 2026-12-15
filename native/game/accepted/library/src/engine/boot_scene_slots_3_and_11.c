/*
 * Supply the scene records and full-screen slots for boot states 3 and 11.
 * State 3 chooses a record by mode and copies D_8018F481 into the slot.
 */
#include "common/types.h"
#include "game/boot_scene_record.h"
#include "game/boot_command_stream.h"
#include "game/boot_mode_message_fields.h"

typedef struct {
    u8 flags;
    u8 pad_01[0x85];
    u8 field_86;
    u8 pad_87[0x21];
} SceneSlot;

extern u8 D_801936E0;
static BootSceneRecord D_8018F330;
static BootSceneRecord D_8018F344;
extern u8 D_8019EE50[];
extern SceneSlot D_800E82CA[];
extern u8 D_8018F481;
static BootSceneRecord D_8018F360;
extern u8 D_801AD5A0[];

int func_0000735C(unsigned short, void *, short, short, short, short, unsigned short);
void func_0004f1bc(void);
void func_0004ef60(void);
void func_00042714(void);
s32 func_00007714(unsigned int p);

void *func_000495e0(void)
{
    BootSceneRecord *scene = &D_8018F330;
    if (D_801936E0) {
        scene = &D_8018F344;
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
    boot_command_stream_resource_node_dispatch(-0x11);
}

void *func_00049730(void)
{
    return &D_8018F360;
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
    boot_command_stream_resource_node_dispatch(-0x11);
}

static BootSceneRecord D_8018F330 = {
    func_00049604, func_000496ac,
    (BootSceneDraw)func_000496b4, func_000496d0, 0x38C
};

static BootSceneRecord D_8018F344 = {
    func_00049604, func_000496ac,
    (BootSceneDraw)func_000496b4, func_000496d0, 0x4038C
};

static u32 sSlot3Padding[2] = { 0 };

static BootSceneRecord D_8018F360 = {
    func_0004973c, func_000497ac,
    (BootSceneDraw)func_000497b4, func_000497bc, 0x4C
};
static u32 sSlot11Padding[3] = { 0 };
