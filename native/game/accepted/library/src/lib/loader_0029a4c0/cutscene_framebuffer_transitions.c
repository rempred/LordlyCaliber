/*
 * Capture the framebuffer for a timed cutscene transition.
 * Modes 2 and 3 change the scene art and fade the captured image
 * in 60 strips of four rows each.
 */
#include "common/types.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_scene.h"
#include "game/loader_scene.h"
#include "game/resource_dispatcher_types.h"
#include "game/scenario_panel_rect.h"

typedef struct SceneTransition SceneTransition;

extern u8 *D_80197AF0;
extern CombatDrawCommand D_8022AA40[];
extern DispatchMatrix *D_801969B0;
extern u8 D_8018FC19;
extern void *D_80197774;
extern u8 D_8022A960;

void func_00019e10(void);
void *func_000255a0(void);
void guMtxIdent(void *matrix);
void func_0029AF24(void);
void func_002A2BC8(void);
void func_00205778(s32 a);
void func_00207A70(void);
void func_001FB32C(void);
void func_002A2DB0(void);
void func_0029B60C(void);
void *resource_alloc(u32 bytes);
void bzero(void *dst, s32 size);
void *resource_free(void *p);

void func_002A4680(void);

void *func_002a3f20(void)
{
    u8 *source;
    u8 *destination;
    func_00019e10();
    if (D_80197AF0) {
        memcpy_aligned(D_80197AF0, func_000255a0(), 0x12C00);
        source = func_000255a0();
        source += 0x12C00;
        destination = D_80197AF0;
        destination += 0x12C00;
        memcpy_aligned(destination, source, 0x12C00);
    }
    return D_80197AF0;
}

s32 func_002a3fa0(void)
{
    SceneTransition *transition = g_cutscene_scene_manager->field_1CA4;

    if (transition == 0 || transition->mode < 2) {
        return 0;
    }
    switch (transition->mode) {
    case 2:
    case 3:
        if (++transition->elapsed == transition->duration) {
            func_002A4680();
        }
        break;
    case 4:
        if (transition->elapsed != transition->duration) {
            transition->elapsed++;
        }
        break;
    }
    return 1;
}

#define PAIR COMBAT_DRAW_PAIR

s32 func_002a4044(void)
{
    SceneTransition *found = g_cutscene_scene_manager->field_1CA4;
    SceneTransition *transition;
    s16 strip;

    if (!found) {
        return 0;
    }
    transition = found;
    if (transition->mode < 2) {
        return 0;
    }

    PAIR(0xDE000000, (u32)D_8022AA40);
    {
        s32 mode = transition->mode;
        if (mode >= 4) {
            goto sync;
        }
        if (mode >= 2) {
            guMtxIdent(D_801969B0);
            PAIR(0xDA380002, (u32)D_801969B0++);
            PAIR(0xE7000000, 0);
            PAIR(0xE3000C00, 0);
            PAIR(0xE200001C, 0x00504240);
            PAIR(0xFCFFFFFF, 0xFFFCF67B);
            {
                s32 alpha = transition->elapsed * 255 / transition->duration;
                PAIR(0xFA000000, ~alpha & 255);
            }
            for (strip = 0; strip < 60; strip++) {
                PAIR(0xFD100000, (u32)(transition->image + strip * 0xA00));
                PAIR(0xF5100000, 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF3000000, 0x074FF01A);
                PAIR(0xE7000000, 0);
                PAIR(0xF510A000, 0);
                PAIR(0xF2000000, 0x4FC00C);
                PANEL_RECT(0, strip * 4, 320, (strip + 1) * 4, 0, 0);
            }
            PAIR(0xD8380002, 0x40);
        }
    }
sync:
    PAIR(0xE7000000, 0);
    return 1;
}

#undef PAIR

void func_002A4410(void) {
    func_0029AF24();
    func_002A2BC8();
}

void func_002A4434(void) {
    u8 i;
    func_00205778(1);
    func_00207A70();
    if (D_8018FC19 == 2) {
        D_80197774 = 0;
        func_001FB32C();
    } else {
        for (i = 0; i < 20; i++) {
            func_002AF884((u8 *)g_cutscene_scene_manager->field_1C04[i]);
            g_cutscene_scene_manager->field_1C04[i] = 0;
        }
        func_002B0D30(D_8022A960, 0);
    }
    func_002A2DB0();
    func_0029B60C();
}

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

static __inline__ void clear_scene(void) {
    u8 i;
    func_00205778(1);
    func_00207A70();
    if (D_8018FC19 == 2) {
        D_80197774 = 0;
        func_001FB32C();
    } else {
        for (i = 0; i < 20; i++) {
            func_002AF884((u8 *)g_cutscene_scene_manager->field_1C04[i]);
            g_cutscene_scene_manager->field_1C04[i] = 0;
        }
        func_002B0D30(D_8022A960, 0);
    }
    func_002A2DB0();
    func_0029B60C();
}

void func_002A44EC(u8 mode, u16 duration)
{
    SceneTransition *transition = resource_alloc(sizeof(*transition));
    g_cutscene_scene_manager->field_1CA4 = transition;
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

void func_002A4680(void)
{
    SceneTransition *transition = g_cutscene_scene_manager->field_1CA4;

    if (transition != 0) {
        resource_free(transition->data);
        resource_free(transition);
        g_cutscene_scene_manager->field_1CA4 = 0;
    }
}
