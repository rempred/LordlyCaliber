#include "game/resource_dispatcher.h"
#include "common/types.h"

typedef struct { u16 count, field02; u16 (*triplets04)[3]; s16 (*triplets08)[3]; float (*planes)[4]; } Mesh;
extern void *resource_alloc(u32 bytes);
extern void *resource_alloc_tree_scan(u32 bytes);
extern void *resource_free(void *pointer);
extern u32 resource_read_header_size(u32 key);
extern void *resource_dma_read(void *buffer, u32 key);
extern u32 func_0000ABE0(const u8 *buffer);
extern u32 boot_lzss_decompress(u8 *output, const u8 *input);
extern u8 *g_cutscene_scene_manager;

void func_002B19D8(s32 slot)
{
    s32 *coordinates = resource_alloc_tree_scan(resource_read_header_size(0x01890AFE));
    u8 *packed;
    u32 *header;
    Mesh *mesh;
    u32 index = 0;

    resource_dma_read(coordinates, 0x01890AFE);
    packed = resource_alloc_tree_scan(resource_read_header_size(coordinates[slot]));
    resource_dma_read(packed, coordinates[slot]);
    resource_free(coordinates);
    header = resource_alloc_tree_scan(func_0000ABE0(packed));
    boot_lzss_decompress((u8 *)header, packed);
    resource_free(packed);
    *(Mesh **)(g_cutscene_scene_manager + 0x10) = resource_alloc(sizeof(*mesh));
    mesh = *(Mesh **)(g_cutscene_scene_manager + 0x10);
    mesh->count = header[3];
    mesh->triplets08 = resource_alloc(header[2] * 6);
    coordinates = (s32 *)(header + 4);

    for (; index < header[2]; index++) {
        mesh->triplets08[index][2] = *coordinates++;
        mesh->triplets08[index][1] = *coordinates++;
        mesh->triplets08[index][0] = *coordinates++;
    }
    mesh->triplets04 = resource_alloc(header[3] * 6);
    packed = (u8 *)header + (header[2] * 12 + 16);
    for (index = 0; index < header[3]; index++) {
        mesh->triplets04[index][0] = *packed++ - 1;
        mesh->triplets04[index][1] = *packed++ - 1;
        mesh->triplets04[index][2] = *packed++ - 1;
    }
    mesh->planes = resource_alloc(header[3] * 16);
    for (index = 0; index < header[3]; index++) {
        s16 *triplet = (s16 *)(index * 6 + (u32)mesh->triplets08);
        func_002B17FC(mesh->triplets04[triplet[0]], mesh->triplets04[triplet[1]],
                      mesh->triplets04[triplet[2]], mesh->planes[index]);
    }
    resource_free(header);
}
