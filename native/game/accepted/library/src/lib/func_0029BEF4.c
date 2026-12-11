#include "game/loader_scene.h"
#include "common/types.h"
#include "game/cutscene_scene.h"
#include "game/battle_scene.h"
extern u8 D_802394F0[12], D_802394FC[12], D_8018FC19, D_800E9C12, D_801CFC70;
extern float D_801D0710, D_801D0720, D_801D072C, D_801D0704, D_801D0730, D_801D083C, D_801D0700;
extern float D_8022A778, D_8022A78C, D_8022A790, D_8022A794, D_8022A798, D_8022A79C, D_8022A7A0;
void *func_0002CD70(void *destination, int value, unsigned int count);
void func_0025FC94(s32 code, u8 *first, u8 *second, u8 *third);

void func_0029BEF4(s32 command, void *indices)
{
    u8 units[4];
    u32 slot;
    u8 saved_flag;
    s32 index;
    u8 *view = 0;
    func_0002CD70(D_802394F0, -1, 12);
    func_0002CD70(D_802394FC, -1, 12);
    func_0002CD70(units, -1, 4);
    if (D_8018FC19 == 0)
        view = ((u8 **)&g_cutscene_scene_manager->field_1C54)[(u8)g_cutscene_scene_manager->layer_1CB0];
    for (slot = 0; slot < 28; slot++) {
        struct BodyActor *actor = g_cutscene_scene_manager->actors[slot];
        if (!actor) {
            continue;
        }
        for (index = 0; index < 4; index++) {
            BattleRosterRecord *unit;
            if (slot != ((s32 *)indices)[index]) {
                continue;
            }
            if (actor->unitIndex == 0xFF) {
                units[index] = slot;
                actor->unitIndex = slot;
            } else {
                units[index] = actor->unitIndex;
            }
            unit = &g_battle_scene_context->roster[actor->unitIndex];
            unit->primary_class_id.word = 0x101;
            *(s32 *)&unit->world_x = actor->x;
            *(s32 *)unit->world_y_bytes = actor->y;
            {
                float z = actor->z;
                u8 mode = D_8018FC19;
                *(s32 *)&unit->world_z = z;
                if (mode == 0) {
                    *(s32 *)&unit->world_x += *(float *)(view + 0x40);
                    *(s32 *)&unit->world_z += *(float *)(view + 0x44);
                }
            }
            unit->element = func_0025FD00((s16)command);
            break;
        }
    }
    if (D_8018FC19 == 0) {
        D_801D0710 = D_8022A778;
        D_801D0720 = D_8022A78C;
        D_801D072C = D_8022A790;
        D_801D0704 = D_8022A794;
        D_801D0730 = D_8022A798;
        D_801D083C = D_8022A79C;
        D_801D0700 = D_8022A7A0;
    }
    {
        u8 *flag;
        D_802394F0[0] = units[0];
        D_802394F0[1] = units[1];
        D_802394FC[0] = units[2];
        D_802394FC[1] = units[3];
        flag = &D_800E9C12;
        saved_flag = *flag;
        *flag = 1;
        func_0025FC94((s16)command, D_802394F0, D_802394FC, 0);
        D_801CFC70 = 1;
        *flag = saved_flag;
    }
}
