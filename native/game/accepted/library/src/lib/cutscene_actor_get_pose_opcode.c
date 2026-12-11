#include "game/cutscene_scene.h"

int func_80233968(int bank, int state, int cursor, int variant,
                  u8 *value0, u8 *value1, u8 *value2);

/* The dispatcher consumes a word result. Narrow here, where retail does so. */
int cutscene_actor_get_pose_opcode(int slot)
{
    char *actor = (char *)g_cutscene_scene_manager->actors[slot];
    u8 value0;
    u8 value1;
    u8 value2;

    return (u8)func_80233968(*(int *)(actor + 0xE8),
                         *(s16 *)(actor + 0x134),
                         *(int *)(actor + 0xF0),
                         *(u8 *)(actor + 0x146),
                         &value0, &value1, &value2);
}
