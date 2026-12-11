#include "game/descriptor_15_texture.h"
#include "game/descriptor_15_sprite.h"

void *resource_load_decompressed(u32 key);
void *resource_free(void *pointer);

void *func_001E3A38(s32 id, s32 *part_index, u32 selector, u8 *attribute)
{
    u32 index;
    for (index = 0; index < 10; index++) {
        Descriptor15Sprite *model = &((Descriptor15Sprite *)D_801BA6F8)[index];
        if (model->id == id && model->selector == selector) {
            s32 part = *part_index;
            if (!model->parts[part]) {
                Descriptor10ResourceHeader *image = resource_load_decompressed(model->chunks[part + 4]);
                u16 magic = *(u16 *)image;
                if (magic == 0x5554) {
                    u16 *palette = model->palettes + 256 * model->palette_indices[part];
                    u8 *output = &model->attributes[part];
                    u32 page = selector < image->field_02 ? selector : 0;
                    model->parts[part] = func_001D10A4(image, page, palette, output);
                    resource_free(image);
                } else if (magic == 0x3634) {
                    model->parts[part] = image;
                }
            }
            if (attribute) *attribute = model->attributes[part];
            model->timers[part] = 15;
            return model->parts[part];
        }
    }
    return 0;
}
