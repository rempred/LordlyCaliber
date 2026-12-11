#include "game/battle_scene.h"
#include "game/loader_scene.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
typedef struct { short words[8]; } Vertex;
typedef struct {
    void *pad00[2]; DispatchMatrix *matrices; void *pad0C; Vertex *vertices;
} FrameBuffers;
typedef struct { u8 *img; } ImgRef1F8;
extern FrameBuffers *g_active_frame_buffers;
extern u16 gCardMatrixCount, D_800E79E0;
extern DispatchMatrix *D_801969B0;
extern Vertex *D_80197178;
extern u8 D_800A81F0, D_8022A996, D_801CEAA8, D_801CEAA9, D_801CEAAA, D_801CEAAB;
extern u16 D_80220E70[15];
extern ImgRef1F8 D_801D0770, D_801D07A0;
extern int func_001F8DC4(void), func_001F8DD0(void);
extern void func_001FC3BC(u8 *), func_001FEA1C(ImgRef1F8 *), func_001FED0C(ImgRef1F8 *);
extern void func_001F8BDC(u8);
extern void func_0029A930(s16, u8), func_0029B660(void), func_002A2AD0(void);
extern void guScale(void *, float, float, float);
#include "game/boot_memory_copy.h"
extern void guTranslate(void *, float, float, float);
extern void func_00028740(void *, void *, void *);

static inline void emit_transform(void)
{
    DispatchMatrix scale, translation;
    DispatchTransform *transform = *(DispatchTransform **)((u8 *)g_cutscene_scene_manager + 0x19F0);
    guScale(&scale, transform->scale_x, transform->scale_y, 1.0f);
    guTranslate(&translation, transform->offset_x, transform->offset_y, -100.0f);
    func_00028740(&scale, &translation, &scale);
    memcpy_aligned(D_801969B0, &scale, sizeof(scale));
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}

static inline void begin_buffers(void)
{
    D_801969B0 = g_active_frame_buffers->matrices + gCardMatrixCount;
    D_80197178 = g_active_frame_buffers->vertices + D_800E79E0;
}

static inline void finish_buffers(void)
{
    gCardMatrixCount += D_801969B0 - (g_active_frame_buffers->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (g_active_frame_buffers->vertices + D_800E79E0);
}

void func_002AC14C(void)
{
    D_8022A996 = D_800A81F0;
    begin_buffers();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (func_001F8DC4()) {
        func_001FC3BC((u8 *)&D_801D0770);
        emit_transform();
        COMBAT_DRAW_PAIR(0xFA000000, ((u32)(u8)D_80220E70[0] << 24) | ((u8)D_80220E70[1] << 16) |
                                     ((u8)D_80220E70[2] << 8) | 255);
        func_001FEA1C(&D_801D0770);
        emit_transform();
        func_0029A930(0, 0);
    }
    func_001F8BDC(D_801CEAA8);
    func_002AA62C();
    func_001F8BDC(D_801CEAA9);
    if (func_001F8DD0()) {
        func_001FC3BC((u8 *)&D_801D07A0);
        emit_transform();
        COMBAT_DRAW_PAIR(0xFA000000, ((u32)(u8)D_80220E70[0] << 24) | ((u8)D_80220E70[1] << 16) |
                                     ((u8)D_80220E70[2] << 8) | 255);
        func_001FED0C(&D_801D07A0);
        emit_transform();
        func_0029A930(1, 0);
        guTranslate(D_801969B0, 0.0f, 0.0f, -100.0f);
        COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
        func_0029B660();
    }
    func_001F8BDC(D_801CEAAA);
    g_panel_list->fieldD2 = 0;
    finish_buffers();
    panel_list_draw();
    begin_buffers();
    g_panel_list->fieldD2 = 1;
    func_001F8BDC(D_801CEAAB);
    func_002ADAF4();
    func_002a4044();
    if (g_battle_scene_context != 0) ++g_battle_scene_context->field_6080;
    func_002A2AD0();
    finish_buffers();
}
