#include "game/loader_scene.h"
#include "game/cutscene_scene.h"
#include "game/combat_draw_commands.h"
typedef struct { u8 from[3], to[3]; s16 draw, duration, elapsed; } ColorChange;
void func_0029BBD8(u8 *actor)
{
    s16 color[3];
    s16 component, output;
    ColorChange *found, *change;
    s32 slot = *(s32 *)(actor + 0xE4);
    CombatDrawCommand *command = g_display_list_cursor;
    CutsceneSceneManager *scene = g_cutscene_scene_manager;
    command->first = 0xE7000000;
    command->second = 0;
    found = (ColorChange *)scene->field_0248[slot];
    g_display_list_cursor = command + 1;
    if (found) {
        change = found;
        if (change->elapsed >= change->duration) {
            change->elapsed = change->duration;
            for (component = 0; component < 3; component++)
                color[component] = change->to[component];
        } else {
            change->elapsed++;
            for (component = 0; component < 3; component++) {
                color[component] = change->to[component] - change->from[component];
                color[component] = change->from[component] + (s32)((float)change->elapsed /
                                   change->duration * color[component]);
            }
        }
        if (change->draw) {
            COMBAT_DRAW_PAIR(0xFC62FEC3, 0x200D723D);
            COMBAT_DRAW_PAIR(0xFB000000, ((u32)(u8)color[0] << 24) | ((u8)color[1] << 16)
                          | ((u8)color[2] << 8) | 1);
        }
        for (output = 0; output < 3; output++)
            (actor + output)[0x142] = color[output];
    }
}
