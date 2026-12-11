#include "game/cutscene_panels.h"
#include "game/resource_arena.h"

extern u32 resource_read_header_size(u32 key);
extern void *resource_dma_read(void *buffer, u32 key);
extern u32 func_8007A7E0(const u8 *source);
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *buffer);
extern u32 boot_lzss_decompress(u8 *destination, const u8 *source);
extern s32 func_0028a814(s16 index);
#include "game/boot_memory_copy.h"

void *func_00294940(s32 entry, u16 *count, PanelSlot *slot) {
    u8 row_indices[256];
    u32 *archive = resource_alloc_tree_scan(resource_read_header_size(0x018855FE));
    s32 offset;
    s32 length;
    u8 *compressed;
    u8 *text;
    s16 rows = 1;
    s16 line = 1;

    resource_dma_read(archive, 0x018855FE);
    offset = archive[entry];
    length = resource_read_header_size(offset);
    resource_free(archive);
    compressed = resource_alloc_tree_scan(length);
    resource_dma_read(compressed, offset);
    length = func_8007A7E0(compressed);
    text = resource_alloc(length);
    boot_lzss_decompress(text, compressed);
    resource_free(compressed);
    slot->field04 = resource_alloc(0x1F40);
    ((u8 **)slot->field04)[0] = text;
    row_indices[0] = 0;
    for (offset = 0; offset < length; offset++) {
        u8 *p = text + offset;
        if (p[0] == 13 && p[1] == 10 && p[2] == 13 && p[3] == 10) {
            p[0] = 0;
            row_indices[rows] = line;
            break;
        }
        if (p[0] == 13 && p[1] == 10) {
            p[0] = 0;
            if ((u8)func_0028a814(line - 1) == 0 && entry != 1) {
                ((u8 **)slot->field04)[rows] = 0;
            } else {
                ((u8 **)slot->field04)[rows] = text + (offset + 2);
                row_indices[rows] = line;
                rows++;
            }
            line++;
        }
    }
    *count = rows;
    slot->field10 = resource_alloc(rows + 2);
    memcpy_aligned(slot->field10, row_indices, rows);
    return text;
}
