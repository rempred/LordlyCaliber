#ifndef OB64_GAME_TEXTURE_LOAD_CALLS_H
#define OB64_GAME_TEXTURE_LOAD_CALLS_H

#include "common/types.h"

u8 *func_000E4BE0(u32 resource, s32 group, s32 index);
void func_000e495c(int requested);
void func_000E4C54(unsigned int resource, int group, int image);
void func_000E4D24(u32 resource, s32 group, s32 index);
void func_000E4DC8(unsigned int resource, int group, int image);
unsigned int func_000E4FE4(unsigned int resource, int group, int image,
                           unsigned short strip, unsigned short strip_height);

#endif
