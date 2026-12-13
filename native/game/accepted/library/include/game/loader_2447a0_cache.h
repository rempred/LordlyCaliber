#ifndef OB64_GAME_LOADER_2447A0_CACHE_H
#define OB64_GAME_LOADER_2447A0_CACHE_H
#include "common/types.h"
typedef struct { u8 *images[32]; s32 timers[32], keys[32]; } Loader244Cache;
extern Loader244Cache D_801D7D60;
extern void *battle_load_indexed_resource(s32 archive, s32 key);

static inline u8 *get_image(s32 key)
{
    s32 index;
    for (index = 0; index < 32; index++) {
        if (D_801D7D60.keys[index] == key) {
            D_801D7D60.timers[index] = 15;
            return D_801D7D60.images[index];
        }
    }
    for (index = 0; index < 32; index++) {
        if (D_801D7D60.keys[index] == 0) {
            D_801D7D60.keys[index] = key;
            D_801D7D60.timers[index] = 15;
            D_801D7D60.images[index] = battle_load_indexed_resource(0x377870, key);
            return D_801D7D60.images[index];
        }
    }
    return 0;
}
#endif
