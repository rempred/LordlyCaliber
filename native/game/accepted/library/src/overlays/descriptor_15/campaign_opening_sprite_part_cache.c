/*
 * Look up a sprite part for the opening scene and refresh its timer.
 * Decode missing pages with the part's palette and cache the result.
 */
#include "game/descriptor_15_sprite.h"
#include "game/descriptor_15_texture.h"

void *func_0002e348(u32 key);
void *resource_free(void *pointer);

void *func_001D5C60(s32 first, s32 second, s32 *part, s32 fourth,
                    u32 variant, s32 sixth, u8 *attribute)
{
    u32 page = 0;
    u32 selector = 0;
    u32 i;
    s32 id = 0x25;
    for (i = 0; i < 10; i++) {
        Descriptor15Sprite *sprite = &((Descriptor15Sprite *)D_801BA6F8)[i];
        s32 index;
        Descriptor10ResourceHeader *source;
        void *image;
        u8 mode;
        s32 image_part;

        if (sprite->id != id) continue;
        index = *part;
        image_part = index;
        mode = sprite->source[index];
        if (mode >= 2) continue;
        switch (mode) {
        case 0:
            selector = sprite->selector;
            page = variant;
            break;
        case 1:
            selector = sprite->field10;
            page = 0;
            break;
        }
        if (selector != page) continue;
        if (attribute != 0) *attribute = sprite->attributes[image_part];
        if (sprite->parts[index] != 0) {
            sprite->timers[index] = 15;
            return sprite->parts[index];
        }
        source = func_0002e348(sprite->chunks[image_part + 4]);
        {
            u16 *palette = sprite->palettes + sprite->palette_indices[image_part] * 256;
            u32 selected = page < source->field_02 ? page : 0;
            u8 *value = &sprite->attributes[image_part];
            image = campaign_decode_sprite_page_and_alpha(source, selected, palette, value);
        }
        sprite->parts[index] = image;
        sprite->timers[index] = 15;
        resource_free(source);
        return image;
    }
    return 0;
}
