#ifndef OB64_GAME_BOOT_MODE_MESSAGE_FIELDS_H
#define OB64_GAME_BOOT_MODE_MESSAGE_FIELDS_H

#include "common/types.h"

/* Boot entry at 0x80073164. */
void func_00003564(u8 relative, s16 lookat_count, s16 hilite_count, s16 matrix_count,
                   s16 slot3_count, s16 slot4_count, s16 command_count);

#endif
