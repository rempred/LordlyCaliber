#include "game/descriptor_15_image_state.h"
#include "game/boot_mode_message_fields.h"
#include "game/descriptor_15_animation.h"

void func_001D01F0(void *set);
void bzero(void *destination, s32 bytes);
void *resource_alloc(u32 size);

extern s32 D_801BA6F0, D_801BA6EC;
extern u8 D_801BA6E0, D_801BA6E1, D_801BA70C;
void func_001CF960(void);
void func_001CF4B4(void);
void func_001D8850(void);
void func_001D94A8(void);
void *func_001CEAD0(s32 archive);
void guMtxIdentF(float matrix[4][4]);

void func_001D9EF0(void)
{
    Descriptor15Animation *animation;
    Descriptor15Resources *resources;
    u32 bytes;

    func_001CF960();
    func_001CF4B4();
    bzero(D_801B8488, 0x70800);
    D_801B848C->eye[0] = 0.0f;
    D_801B848C->eye[1] = 0.0f;
    D_801B848C->eye[2] = 500.0f;
    func_001D8850();
    func_001D94A8();
    D_801B8490 = resource_alloc(sizeof(Descriptor15Animation));
    bzero(D_801B8490, sizeof(Descriptor15Animation));
    animation = D_801B8490;
    resources = &animation->resources;
    resources->set = func_001CEAD0(0x32B48A);
    func_001D01F0(resources->set);
    bytes = resources->set->n * sizeof(Descriptor15Transform) + resources->set->n * sizeof(Descriptor15Slot *);
    if (bytes & 63) {
        bytes = (bytes & ~63u) + 64;
    }
    resources->allocation = (u8 *)0x80025C00;
    bzero(resources->allocation, bytes);
    resources->transforms = (Descriptor15Transform *)resources->allocation;
    resources->slots = (Descriptor15Slot **)(resources->allocation + resources->set->n * sizeof(Descriptor15Transform));
    func_001D0348(resources->set, (void **)resources->slots);
    func_001D9D8C(resources->set, resources->transforms, resources->slots);
    guMtxIdentF(animation->root.matrix);
    resources->frame = 0;
    animation->root.scale = 1.0f;
    D_801BA6F0 = 0;
    D_801BA6EC = 0;
    D_801BA6E1 = 0;
    D_801BA70C = 0;
    D_801BA6E0 = 0;
    D_801B848C->field1114 = 0;
    D_801B848C->field1116 = 0;
    D_801B848C->field1118 = 2.0f;
    func_00003564(0, 2, 1, 0x10, 1, 1, 0x1000);
}
