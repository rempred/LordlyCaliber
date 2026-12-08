#include "game/boot_command_stream.h"

typedef unsigned short u16;
typedef struct { u16 entry[3]; } TextureEntry;
extern TextureEntry g_class_sprite_table[];

void *func_00045bec(unsigned int identity, unsigned int variant, void **palette)
{
    u16 key;
    unsigned char *texture;
    unsigned int resource_index, palette_index;
    if ((unsigned char)variant == 0) {
        key = g_class_sprite_table[(unsigned char)identity].entry[0];
    } else {
        key = g_class_sprite_table[(unsigned char)identity].entry[1];
    }
    resource_index = key >> 3;
    palette_index = key & 7;
    if (key) {
        texture = boot_command_stream_dispatch(0x01DFB6EA, resource_index, -10);
        *palette = texture + (palette_index * 0xA0 + 0x780);
    } else {
        texture = 0;
        *palette = 0;
    }
    return texture;
}
