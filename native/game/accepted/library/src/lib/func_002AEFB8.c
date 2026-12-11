#include "game/loader_scene.h"
#include "game/resource_dispatcher.h"
#include "game/dispatch_view.h"
#include "game/cutscene_panels.h"
typedef struct { short words[8]; } Vertex;
typedef struct {
    void *pad00[2]; DispatchMatrix *matrices; void *pad0C; Vertex *vertices;
} FrameBuffers;
extern FrameBuffers *g_active_frame_buffers;
extern u16 gCardMatrixCount, D_800E79E0;
extern Vertex *D_80197178;
extern u8 D_800A81F0, D_8022A996, D_801CEAA8, D_801CEAA9, D_801CEAAA, D_801CEAAB;

extern u8 D_8022A997;
extern s8 D_801CFC70;
extern void func_8007337C(void), func_0025FCB4(void);
extern void func_002AEB48(void);
extern s16 func_0029D634(void);
extern void func_001F8BDC(u8 value);
extern void func_0029B660(void), func_002A2AD0(void);
#include "game/boot_memory_copy.h"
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



void func_002AEFB8(void)
{
    s32 layer;
    s32 count;
    D_8022A996 = D_800A81F0;
    begin_buffers();
    func_0029D2B4();
    if (D_801CFC70 >= 0) {
        func_8007337C();
        func_0025FCB4();
    }
    func_002AFA68();
    func_002AEB48();
    count = func_0029D634();
    dispatch_emit_view(&D_8022A720);
    for (layer = 0; layer < D_8022A997; layer++) func_002B04FC(layer, count);
    func_001F8BDC(D_801CEAA8);
    func_001F8BDC(D_801CEAA9);
    func_001F8BDC(D_801CEAAA);
    func_001F8BDC(D_801CEAAB);
    cutscene_edges_update();
    if (*(void **)((u8 *)g_cutscene_scene_manager + 0x1C54)) {
        memcpy_aligned(D_801969B0, ((void **)((u8 *)g_cutscene_scene_manager + 0x1C54))[D_8022A997], 64);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    func_0029B660();
    func_002a4044();
    g_panel_list->fieldD2 = 0;
    finish_buffers();
    panel_list_draw();
    begin_buffers();
    g_panel_list->fieldD2 = 1;
    func_002A2AD0();
    finish_buffers();
}
