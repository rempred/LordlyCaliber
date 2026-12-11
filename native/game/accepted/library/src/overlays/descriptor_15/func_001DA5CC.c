#include "game/descriptor_15_frame.h"
#include "game/descriptor_15_image_state.h"
#include "game/descriptor_15_animation.h"
#include "common/reflect_light.h"

typedef struct {
    ReflectLight (*lights)[2];
    Hilite *hilites;
    DispatchMatrix *matrices;
    u8 pad0C[4];
    Loader244Vertex *vertices;
} Descriptor15DrawBuffers;

extern Descriptor15DrawBuffers *g_active_frame_buffers;
extern ReflectLight *D_801BA6F4;
extern u16 D_800C4C48;
extern u8 D_801BA6E0, D_801BA6E1, D_801BA70C;
extern s32 D_801BA6EC;
extern CombatDrawCommand D_801B8498[], D_801B84E0[], D_801B8598[], D_80186610[];
void func_001CF8F0(void);
void func_001CFA18(void);
void func_001D8ACC(void);
void func_001D8D30(void);
void func_001D8E98(void);
void func_001D9000(void);
void func_001D91CC(void);

static inline void emit_fade(s32 opacity, s32 full)
{
    if (opacity != full) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B84E0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFF & (full - opacity));
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80186610);
    }
}

static inline void draw_slots(Descriptor15Animation *animation)
{
    u32 i;

    for (i = 0; i < animation->resources.set->n; i++) {
        Descriptor15Slot *slot = animation->resources.slots[i];
        if (slot != 0) {
            slot->draw(slot);
        }
    }
}

static inline void begin_frame(u32 vertex_index)
{
    Descriptor15DrawBuffers *frame = g_active_frame_buffers;
    Loader244Vertex *vertices;
    ReflectLight *lights;
    u32 light_offset;
    vertices = frame->vertices;
    D_801969B0 = frame->matrices + gCardMatrixCount;
    light_offset = D_800C4C48 * sizeof(*frame->lights);
    lights = frame->lights[0];
    D_80197178 = vertices + vertex_index;
    D_801BA6F4 = (ReflectLight *)((u8 *)lights + light_offset);
}

void func_001DA5CC(void)
{
    Descriptor15DrawBuffers *frame;

    begin_frame(D_800E79E0);
    func_001CF8F0();
    if (D_801BA6E1) {
        func_001CFA18();
        if (D_801B848C->field1116) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8498);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80186610);
            func_001D8ACC();
        }
        if (D_801BA6EC < 14) emit_fade(D_801B848C->field1116, 255);
        if (D_801B848C->field110C == 0) func_001D9000();
        else func_001D91CC();
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8598);
        if (D_801B848C->field110C == 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x40000);
            COMBAT_DRAW_PAIR(0xD7000002, 0x07C007C0);
            COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF87C);
        }
        draw_slots(D_801B8490);
        COMBAT_DRAW_PAIR(0xD7000000, 0);
        if (D_801BA6EC >= 14) emit_fade(D_801B848C->field1114, 255);
    } else if (D_801BA70C) {
        func_001CFA18();
        func_001D8D30();
        if ((D_801BA6EC == 6) | (D_801BA6EC == 9)) emit_fade(D_801B848C->field1114, 255);
    } else if (D_801BA6E0) {
        func_001CFA18();
        func_001D8E98();
        if ((D_801BA6EC == 1) | (D_801BA6EC == 4)) emit_fade(D_801B848C->field1114, 255);
    }
    frame = g_active_frame_buffers;
    gCardMatrixCount += D_801969B0 - (frame->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (frame->vertices + D_800E79E0);
    D_800C4C48 += ((u8 *)D_801BA6F4 - ((u8 *)frame->lights[0] + D_800C4C48 * sizeof(*frame->lights))) >> 5;
}
