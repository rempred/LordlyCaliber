#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"
#include "game/combat_draw_commands.h"

extern u8 *g_cutscene_scene_manager;
extern DispatchMatrix *D_801969B0;
extern float D_801D06FC;
extern u8 D_8022AB18[];
extern void guScale(void *, float, float, float);
extern void memcpy_aligned(void *, const void *, int);
extern void func_002ADF9C(u8 *actor);
#define ACTOR(index) (((DispatchActor **)(g_cutscene_scene_manager + 0x18))[index])
typedef struct { u8 kind, pad01; u16 elapsed, duration; } ActorFade;
extern int func_002AA608(u8 *);
extern void func_00205760(int), func_00205778(int);

#define ACTOR_FADE (*(ActorFade **)(g_cutscene_scene_manager + 0x1CA4))

void func_002ADAF4(void)
{
    DispatchCounter *counter = *(DispatchCounter **)(g_cutscene_scene_manager + 0x1CAC);
    DispatchActor *actor;
    ActorFade *fade;
    int index, alpha;
    u8 saved_alpha;

    if (counter == 0) return;
    alpha = counter->elapsed < counter->duration ? counter->elapsed * 255 / counter->duration : 255;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD9C0F9FA, 0);
    COMBAT_DRAW_PAIR(0xFA000000, alpha & 255);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    COMBAT_DRAW_PAIR(0xE200001C, 0x005041C8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_002A8F24();
    for (index = 0; index < 28; index++) {
        actor = ACTOR(index);
        if (actor == 0 || (u8)func_002AA608((u8 *)actor) != 1) continue;
        guScale(D_801969B0, D_801D06FC, D_801D06FC, D_801D06FC);
        COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AB18);
        memcpy_aligned(D_801969B0, &actor->transforms[2], sizeof(DispatchMatrix));
        COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
        func_002ADF9C((u8 *)actor);
        if (ACTOR_FADE && ACTOR_FADE->kind == 4) {
            func_00205760(1);
            actor->draw(actor, 255, 0);
            func_00205778(1);
        }
        saved_alpha = actor->alpha;
        fade = ACTOR_FADE;
        actor->alpha = 255;
        if (fade && fade->kind == 4) {
            actor->alpha = 255 - (u8)(fade->elapsed * 255 / fade->duration);
        }
        actor->draw(actor, 255, 1);
        actor->alpha = saved_alpha;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
        break;
    }
}
