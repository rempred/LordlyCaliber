#include "game/loader_scene.h"
#include "common/types.h"

extern u8 *D_80197AF0;
void func_00019e10(void);
void *func_000255a0(void);
void memcpy_aligned(void *dst, const void *src, s32 count);

static __inline__ void *copy_framebuffer(void)
{
    u8 *source;
    u8 *destination;
    func_00019e10();
    if (D_80197AF0) {
        memcpy_aligned(D_80197AF0, func_000255a0(), 0x12C00);
        source = func_000255a0();
        source += 0x12C00;
        destination = (u8 *)D_80197AF0;
        destination += 0x12C00;
        memcpy_aligned(destination, source, 0x12C00);
    }
    return D_80197AF0;
}

extern u8 *g_cutscene_scene_manager;
void *resource_alloc(u32 bytes);
void bzero(void *dst, s32 size);
void func_0029AF24(void);
void func_002A2BC8(void);
extern u8 D_8018FC19;
extern void *D_80197774;
extern u8 D_8022A960;
void func_00205778(s32 a);
void func_00207A70(void);
void func_001FB32C(void);
void func_002A2DB0(void);
void func_0029B60C(void);
static __inline__ void clear_scene(void) {
    u8 i;
    func_00205778(1);
    func_00207A70();
    if (D_8018FC19 == 2) {
        D_80197774 = 0;
        func_001FB32C();
    } else {
        for (i = 0; i < 20; i++) {
            func_002AF884(((u8 **)((u8 *)g_cutscene_scene_manager + 0x1C04))[i]);
            ((s32 *)((u8 *)g_cutscene_scene_manager + 0x1C04))[i] = 0;
        }
        func_002B0D30(D_8022A960, 0);
    }
    func_002A2DB0();
    func_0029B60C();
}

typedef struct SceneTransition SceneTransition;
void func_002A44EC(u8 mode, u16 duration)
{
    SceneTransition *transition = resource_alloc(sizeof(*transition));
    *(SceneTransition **)(g_cutscene_scene_manager + 0x1CA4) = transition;
    bzero(transition, sizeof(*transition));
    transition->mode = mode;
    transition->image = copy_framebuffer();
    transition->elapsed = 0;
    transition->duration = duration;
    transition->data = 0;
    if (mode == 2) {
        func_0029AF24();
        func_002A2BC8();
    } else if (mode == 3) {
        clear_scene();
    }
}
