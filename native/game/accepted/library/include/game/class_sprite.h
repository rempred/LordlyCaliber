#ifndef OB64_GAME_CLASS_SPRITE_H
#define OB64_GAME_CLASS_SPRITE_H

#include "common/types.h"

/* Returns the decoded resource base. The output selects a block of 80
 * halfwords inside that resource. A missing entry clears both results. */
void *class_load_sprite(u8 class_id, u8 variant, u16 **out_pixels);

#endif
