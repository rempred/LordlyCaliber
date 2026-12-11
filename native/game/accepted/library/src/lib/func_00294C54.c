#include "game/cutscene_panels.h"

extern void *cutscene_load_archive_entry(s32 id, s32 entry);
extern void *resource_alloc(u32 size);
extern void *resource_free(void *pointer);
extern void bzero(void *dst, s32 size);
#include "game/boot_memory_copy.h"

void *func_00294C54(s32 entry, s32 paragraph, u16 *count, PanelSlot *slot) {
    s16 line_count;
    s32 start;
    s32 section;
    u8 *message = cutscene_load_archive_entry(0x018855FE, entry);
    u8 *text;
    s32 offset;

    line_count = 1;
    start = 0;
    section = 0;
    slot->field04 = resource_alloc(0x1F40);
    text = resource_alloc(0x500);
    bzero(text, 0x500);
    ((u8 **)slot->field04)[0] = text;
    for (offset = 0; offset < 0x0FFFFFFF; offset++) {
        if (message[offset] == '\r' && message[offset + 1] == '\n' &&
            message[offset + 2] == '\r' && message[offset + 3] == '\n') {
            section++;
            if (paragraph == section) {
                start = offset + 4;
            } else if (paragraph + 1 == section) {
                memcpy_aligned(text, message + start, offset - start);
                break;
            }
            offset += 3;
        } else if (message[offset] == '\r' && message[offset + 1] == '\n') {
            if (paragraph == section) {
                message[offset] = 0x81;
                message[offset + 1] = 0x97;
                ((u8 **)slot->field04)[line_count] = text + ((long long)offset - (long long)(start - 2));
                line_count++;
            }
            offset++;
        }
    }
    *count = line_count;
    resource_free(message);
    return text;
}
