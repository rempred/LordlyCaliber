#include "common/types.h"

void *cutscene_load_archive_entry(s32 key, s32 mode);
void *resource_free(void *pointer);
void bzero(void *dst, s32 size);
#include "game/boot_memory_copy.h"

void func_002A46D0(u8 *destination, s32 selected)
{
    u8 *text;
    u16 ordinal = selected & 0xff;
    s32 section, start, pos;
    text = cutscene_load_archive_entry(0x018855FE, 0);
    section = 0;
    start = 0;
    for (pos = 0; pos < 0x0FFFFFFF; pos++) {
        if (text[pos] == 13 && text[pos + 1] == 10 && text[pos + 2] == 13 && text[pos + 3] == 10) {
            section++;
            if (ordinal == section) {
                s32 length = pos - start;
                bzero(destination, length + 2);
                memcpy_aligned(destination, text + start, length);
                break;
            }
            start = pos + 4;
        }
    }
    resource_free(text);
}
