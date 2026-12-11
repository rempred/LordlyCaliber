#include "game/cutscene_scene.h"

typedef float f32;
void cutscene_camera_update_transform(void) {
    s32 pad;
    u8 *o = (u8 *)g_cutscene_scene_manager->transform;
    if (o != ((void *)0) && (*(s16 *)((u8 *)(o) + (0x48))) != 0) {
        (*(s16 *)((u8 *)(o) + (0x48)))--;
        (*(f32 *)((u8 *)(o) + (0x30))) += (*(f32 *)((u8 *)(o) + (0xC)));
        (*(f32 *)((u8 *)(o) + (0x34))) += (*(f32 *)((u8 *)(o) + (0x10)));
        (*(f32 *)((u8 *)(o) + (0x24))) += (*(f32 *)((u8 *)(o) + (0x0)));
        (*(f32 *)((u8 *)(o) + (0x28))) += (*(f32 *)((u8 *)(o) + (0x4)));
    }
}
