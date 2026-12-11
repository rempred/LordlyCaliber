#include "game/boot_mode_message_fields.h"
#include "game/descriptor_15_slot_state.h"
#include "game/descriptor_15_image_scene.h"

extern s32 D_801B80C4[3];
extern s16 D_801B80D0[4];
extern s32 D_801BA530, D_801BA534, D_801BA538, D_801BA53C, D_801BA540;
extern u8 D_801BA544, D_801BA545, D_801BA6E1;
extern s32 D_801BA6EC, D_801BA6F0;

void *func_001CEAD0(s32 archive);
void func_001CF960(void);
void bzero(void *destination, s32 bytes);
void *boot_resource_probe_dispatch_result_build(s32 id);

static inline void load_slot(Descriptor15SceneSlot *slot, s32 archive, s32 index)
{
    if (index == -1) slot->data = func_001CEAD0(archive);
    else slot->data = func_001CED40(archive, index);
}

static inline s32 count_available(const s32 *ids)
{
    s32 i = 0;
    s32 available = 0;
    for (; i < 3; i++) {
        void *resource = boot_resource_probe_dispatch_result_build(ids[i]);
        if (resource != 0) {
            resource_free(resource);
            available++;
        }
    }
    return available;
}

static inline void init_selection(Descriptor15SlotState *state)
{
    state->row.mode = (count_available(D_801B80C4) != 0 ? 3 : 0) | 2;
    state->row.x = 110;
    state->row.y = state->row.mode == 2 ? 140 : 154;
}

void func_001D17E0(void)
{
    s32 i;
    Descriptor15SlotState *state;

    func_001CF960();
    D_801B80C0 = resource_alloc(17 * sizeof(Descriptor15SceneSlot));
    bzero(D_801B80C0, 17 * sizeof(Descriptor15SceneSlot));
    for (i = 0; i < 4; i++) load_slot(&D_801B80C0[i], 0x32E9FE, i);
    for (i = 0; i < 3; i++) load_slot(&D_801B80C0[i + 4], 0x35AAF4, i);
    for (i = 0; i < 2; i++) load_slot(&D_801B80C0[i + 7], 0x35B51A, i);
    load_slot(&D_801B80C0[9], 0x35B51A, 0);
    load_slot(&D_801B80C0[10], 0x35C16E, -1);
    load_slot(&D_801B80C0[11], 0x362C1C, -1);
    load_slot(&D_801B80C0[12], 0x3699A2, -1);
    load_slot(&D_801B80C0[16], 0x01A904C2, -1);
    load_slot(&D_801B80C0[13], 0x369B14, -1);
    load_slot(&D_801B80C0[14], 0x369DA2, -1);
    load_slot(&D_801B80C0[15], 0x369FE8, -1);
    for (i = 0; i < 4; i++) {
        D_801B80C0[i].state.row.x = 0;
        D_801B80C0[i].state.row.y = D_801B80D0[i];
    }
    for (i = 0; i < 2; i++) {
        state = &D_801B80C0[i + 7].state;
        state->motion.x = 0;
        state->motion.y = i == 0 ? 16 : 176;
        state->motion.rate = i == 0 ? 0.5f : 1.0f;
        state->motion.field0C = 0;
        state->motion.field10 = 0;
    }
    {
        Descriptor15SceneSlot *slots = D_801B80C0;
        state = &slots[9].state;
        state->motion.x = 0;
        state->motion.y = 64;
        state->motion.rate = 0.75f;
        state->motion.field0C = 0;
        state->motion.field10 = 0;
        slots[13].state.bytes[0] = 0;
        slots[13].state.row.y = 0;
    }
    D_801B80C0[14].state.bytes[0] = 0;
    init_selection(&D_801B80C0[15].state);
    D_801BA530 = 255;
    D_801BA538 = 0;
    D_801BA534 = 0;
    D_801BA53C = 0;
    D_801BA540 = 0;
    D_801BA544 = 0;
    D_801BA545 = 0;
    D_801BA6EC = 0;
    D_801BA6E1 = 0;
    D_801BA6F0 = 0;
    func_00003564(0, 1, 1, 1, 1, 1, 0x2000);
}
