#include "game/cutscene_scene.h"
#include "game/resource_arena.h"

extern void *D_8018FC14;
extern u8 D_8022A997;

unsigned int resource_read_header_size(unsigned int resource);
void *resource_dma_read(void *destination, unsigned int resource);
void *resource_free(void *pointer);
void *func_002B0BDC(s32 resource);

s16 func_002B0D30(s32 selector, s32 count_override)
{
    s32 *group_table;
    s32 packed_size;
    s32 *group;
    s16 member_index;

    group_table = resource_alloc_tree_scan(resource_read_header_size(0x016B3D18));
    resource_dma_read(group_table, 0x016B3D18);

    selector *= 4;
    selector += (s32)group_table;
    packed_size = (s32)resource_read_header_size(*(s32 *)selector);
    group = resource_alloc_tree_scan(packed_size);
    packed_size /= 4;
    resource_dma_read(group, *(s32 *)selector);
    resource_free(group_table);

    if (count_override != 0) {
        packed_size = count_override;
    }

    member_index = 0;
    if (packed_size > 0) {
        do {
            void *preloaded;
            CutsceneSceneManager *slot_scene;

            preloaded = D_8018FC14;
            if ((preloaded != 0) & (member_index == 0)) {
                slot_scene = (CutsceneSceneManager *)((member_index * 4) +
                                                      (s32)g_cutscene_scene_manager);
                D_8018FC14 = 0;
                slot_scene->field_1C04[0] = preloaded;
            } else {
                g_cutscene_scene_manager->field_1C04[member_index] =
                    func_002B0BDC(group[member_index]);
            }
            member_index++;
            D_8022A997++;
        } while (member_index < packed_size);
    }

    resource_free(group);
    return (s16)packed_size;
}
