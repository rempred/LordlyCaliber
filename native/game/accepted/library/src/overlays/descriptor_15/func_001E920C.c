#include "game/descriptor_15_image_slots.h"
#include "game/descriptor_15_image_resources.h"
#include "game/descriptor_15_draw_entry.h"
#include "game/descriptor_15_scene_record.h"
#include "game/descriptor_15_panel.h"
#include "game/dispatch_view.h"
#include "game/battle_image_strip.h"
#include "common/bcopy.h"

extern s16 D_801B9520[], D_801B9530[][2];
extern u8 D_801BA604, D_801BA70D;
extern float D_801B954C, D_801B9550, D_801B9554, D_801B9558, D_801B955C, D_801B9560;
extern float D_801B956C, D_801B9570, D_801B9574;
extern const double D_801BA4D0, D_801BA4D8;
extern u8 *D_801BA6FC, *D_801BA704;
extern CombatDrawCommand *D_801BA700;
extern Vtx1F8 *D_801BA6E8;
extern DispatchMatrix *D_801BA708;

void *resource_alloc(u32 size);
void *resource_free(void *allocation);
float __builtin_sqrtf(float value);
float func_0002d3e0(float horizontal, float depth);
void *func_001E3440(s32 index);
void func_001EA0B8(void);
void func_001EA134(void);
void func_001D140C(void);
void func_001D143C(void);
void func_001E4C74(Descriptor15DrawQueue *);
void func_001E8DD8(Descriptor15Panel *, s32, s32, s32, s32);
void func_001E87F4(Descriptor15DrawQueue *);
void func_001E7E74(void);
void func_001E809C(void);
void func_001E88F4(void);
void func_001E8A7C(Descriptor15DrawQueue *);
void func_001E8264(void);
void func_001E53CC(void);
void func_00019c04(void *start, u32 length, u32 ucode, u32 flags);
void func_00019e10(void);

static inline void reset_layer(Descriptor15ImageLayer *layer, float depth)
{
    layer->translation[0] = layer->translation[1] = 0.0f;
    layer->translation[2] = depth;
    layer->rotation[0] = layer->rotation[1] = layer->rotation[2] = 0.0f;
    layer->scale[0] = layer->scale[1] = layer->scale[2] = 1.0f;
    layer->field28[0] = layer->field28[1] = layer->field28[2] = layer->field28[3] = 255;
    *(s32 *)(layer->field28 + 4) = 1;
}

void func_001E920C(s32 index)
{
    Descriptor15DrawQueue *queue;
    CombatDrawCommand *start;
    SizeCE *image;
    Descriptor10ResourceHeader *background;
    void *pixels;
    float dx, dy, dz, distance, angle;
    double pi;
    u32 i;
    s32 selector;
    if (index >= 5) {
        D_801BA5E0[index] = D_801BA5E0[index - 5];
    }
    queue = resource_alloc(0x5D84);
    bzero(queue, 0x5D84);
    selector = D_801B9520[index];
    if (selector & 0x8000) {
        D_801BA604 = 0;
    } else {
        D_801BA604 = 1;
    }
    D_801BA70D = selector;
    background = func_001E3440((u8)selector);
    func_001EA0B8();
    func_001D140C();
    bzero(&D_801BA608, sizeof(D_801BA608));
    reset_layer(&D_801BA608.layers[0], -5.0f);
    reset_layer(&D_801BA608.layers[1], -905.0f);
    bzero(D_801BA608.field80, 0x1A);
    dy = D_801B9550 - D_801B955C;
    dx = D_801B954C - D_801B9558;
    D_801BA608.layers[0].image = background;
    D_801B9574 = 0.0f;
    dz = D_801B9554 - D_801B9560;
    distance = __builtin_sqrtf(dy * dy + dx * dx);
    angle = func_0002d3e0(distance, dz) * 180.0f;
    pi = D_801BA4D0;
    D_801B956C = (double)angle / pi + D_801BA4D8;
    D_801B9570 = (double)(func_0002d3e0(dx, dz) * 180.0f) / pi;
    func_001E4C74(queue);
    for (i = 0; i < D_801BA608.count; i++) {
        func_001E8DD8((Descriptor15Panel *)((u8 *)&D_801BA608.objects[i] + 0x10), 256, 0, 0, 0);
    }
    for (i = 0; i < D_801BA674; i++) {
        BattleRosterRecord *record = (BattleRosterRecord *)(i * sizeof(*record) + (u32)D_801BA670);
        func_001E8DD8((Descriptor15Panel *)((u8 *)record->primary_children[0] + 0x38), record->primary_class_id.word, 0, 0, 0);
    }
    func_001E87F4(queue);
    D_801BA608.layers[0].translation[0] = D_801B9530[index][0];
    D_801BA608.layers[0].translation[1] = D_801B9530[index][1];
    D_801BA608.layers[1].translation[0] = D_801B9530[index][0];
    D_801BA608.layers[1].translation[1] = D_801B9530[index][1];
    func_001E7E74();
    func_001E5518(&D_801BA608.layers[0]);
    func_001E809C();
    func_001E88F4();
    func_001E8A7C(queue);
    func_001E5518(&D_801BA608.layers[1]);
    func_001E8264();
    if (D_801B9520[index] == (s16)0x8004) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        COMBAT_DRAW_PAIR(0xFA000000, 0x90);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    pixels = D_801BA5E0[index] + 1;
    start = D_801BA700;
    COMBAT_DRAW_PAIR(0xE9000000, 0);
    COMBAT_DRAW_PAIR(0xDF000000, 0);
    func_00019c04(start, (g_display_list_cursor - start) * sizeof(*start), 0, 0);
    func_00019e10();
    memcpy(D_801BA6FC, pixels, 0x25800);
    resource_free(D_801BA700);
    resource_free(D_801BA6E8);
    resource_free(D_801BA708);
    resource_free(D_801BA704);
    image = D_801BA5E0[index];
    image->unk0[0] = '6';
    image->unk0[1] = '4';
    image->unk0[3] = 2;
    image->w = 320;
    image->unk0[2] = 0;
    image->h = 240;
    func_001E53CC();
    func_001D143C();
    func_001EA134();
    resource_free(queue);
}
