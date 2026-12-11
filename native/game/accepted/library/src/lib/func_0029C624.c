#include "game/cutscene_scene.h"
#include "game/loader_scene.h"

typedef struct {
    s16 phase[4];
} PhaseTable;

typedef struct {
    s16 start, distance, rate, elapsed, direction;
} PhaseChange;

extern PhaseTable D_80239190;
void *resource_alloc(u32 bytes);

void func_0029C624(s32 slot, s32 first, s32 last, s32 direction, s32 duration)
{
    PhaseChange *change;
    s32 step;
    PhaseTable phases;
    s32 distance;
    s32 rounded_frames;
    u16 initial;

    phases = D_80239190;
    step = -direction;
    if (g_cutscene_scene_manager->field_0168[slot] == 0) {
        g_cutscene_scene_manager->field_0168[slot] = resource_alloc(sizeof(*change));
    }
    change = g_cutscene_scene_manager->field_0168[slot];
    if (step == 1) {
        distance = phases.phase[last] - phases.phase[first];
    } else {
        distance = phases.phase[first] - phases.phase[last];
    }
    if (distance < 0) {
        distance += 12;
    }
    rounded_frames = duration - duration % 3;
    change->distance = distance;
    change->direction = step;
    initial = phases.phase[first];
    change->elapsed = 0;
    change->start = initial;
    change->rate = rounded_frames / distance;
}
