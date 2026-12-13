/*
 * Class sprite resources and palette blocks
 *
 * Each ClassSpriteInfo in g_class_sprite_table supplies two packed keys.
 * A zero variant byte takes the first key. Any nonzero byte takes the
 * second. Neither loader consults the flags byte.
 *
 * To change a palette within a resource, keep key & 0xFFF8 and replace
 * bits 0 to 2. For example, 0x002B selects table index 5 and block 3
 * at +0x960. Check both loaders before assigning key zero. They handle
 * it differently.
 */

#include "game/boot_command_stream.h"
#include "game/class_sprite.h"

typedef struct {
    u16 sprite[2];
    u8 flags;
} ClassSpriteInfo;

extern ClassSpriteInfo g_class_sprite_table[];

unsigned int D_8009DAF4(unsigned int handle);
void *D_8009DBB8(void *dst, unsigned int handle);
void *D_8009DD38(unsigned int handle);
void *func_00001330(unsigned int size);
void *func_000016C4(void *p);

/* === Sprite lookup by resource handle === */

/*
 * Return the chunk for class_id and variant, with its palette in out_pixels.
 * A zero size for the selected handle clears both outputs. Key zero still
 * looks up the first handle in this path.
 */
void *class_load_sprite(u8 class_id, u8 variant, u16 **out_pixels)
{
    u32 *handles = func_00001330(D_8009DAF4(0x1DFB6EA));
    u16 key;
    s32 resource_index;
    s32 palette_index;
    u8 *chunk;
    u32 *entry;
    if (variant == 0) {
        key = g_class_sprite_table[class_id].sprite[0];
        resource_index = key >> 3;
    } else {
        key = g_class_sprite_table[class_id].sprite[1];
        resource_index = key >> 3;
    }
    palette_index = key & 7;
    D_8009DBB8(handles, 0x1DFB6EA);
    /* The upper 13 bits index a table of four byte handles. */
    resource_index *= 4;
    /* KMC keeps the scaled resource_index first when both address operands are words. */
    entry = (u32 *)(resource_index + (u32)handles);
    if (D_8009DAF4(*entry) != 0) {
        chunk = D_8009DD38(*entry);
        /* Eight blocks of 80 halfwords start at byte offset 0x780. */
        *out_pixels = (u16 *)(chunk + (palette_index * 0xA0 + 0x780));
    } else {
        chunk = 0;
        *out_pixels = 0;
    }
    /* Only the temporary table is released. The palette points into chunk. */
    func_000016C4(handles);
    return chunk;
}

/* === Sprite lookup through the command stream === */

/*
 * Use the low bytes of identity and variant to select a key. Return the
 * texture base and point palette into it, or clear both results for key zero.
 */
void *func_00045bec(unsigned int identity, unsigned int variant, void **palette)
{
    u16 key;
    unsigned char *texture;
    unsigned int resource_index, palette_index;
    if ((unsigned char)variant == 0) {
        key = g_class_sprite_table[(unsigned char)identity].sprite[0];
    } else {
        key = g_class_sprite_table[(unsigned char)identity].sprite[1];
    }
    resource_index = key >> 3;
    palette_index = key & 7;
    if (key) {
        texture = boot_command_stream_dispatch(0x01DFB6EA, resource_index, -10);
        /* The offset is applied directly to the dispatch result. */
        *palette = texture + (palette_index * 0xA0 + 0x780);
    } else {
        texture = 0;
        *palette = 0;
    }
    return texture;
}
