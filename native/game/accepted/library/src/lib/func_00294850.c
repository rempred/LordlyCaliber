#include "common/types.h"

extern void *cutscene_load_archive_entry(s32 id, s32 mode);
extern void bzero(void *dst, s32 bytes);
#include "game/boot_memory_copy.h"
extern void *resource_free(void *ptr);

void func_00294850(u8 *dst, u16 paragraph, u8 mode) {
    s16 wanted;
    u8 *message;
    s32 start;
    s32 count;
    s32 offset;

    wanted = paragraph & 255;
    message = cutscene_load_archive_entry(0x018855FE, mode);
    count = 0;
    start = 0;
    for (offset = 0; offset < 0x0FFFFFFF; offset++) {
        if (message[offset] == '\r' && message[offset + 1] == '\n' &&
            message[offset + 2] == '\r' && message[offset + 3] == '\n') {
            count++;
            if ((u16)wanted == count) {
                s32 length = offset - start;
                bzero(dst, length + 2);
                memcpy_aligned(dst, message + start, length);
                break;
            }
            start = offset + 4;
        }
    }
    resource_free(message);
}
