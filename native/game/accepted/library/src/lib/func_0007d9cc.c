#include "game/cold_boot_loader_79730.h"
#include "game/sound_channel_services.h"

extern u8 D_80196A86[], D_80196A93[];
extern SoundChannel D_800EB240;
void memset_00023780(void *dest, s32 size);
extern int __builtin_abs(int);

static inline void store_pair(u8 number, u8 value) {
    s32 i = number - 1;
    s32 shift;
    u8 old = D_80196A86[i / 4];
    shift = (i & 3) * 2;
    old &= ~(3 << shift);
    D_80196A86[i / 4] = old | (value << shift);
}

static inline void store_bit(u8 number, u8 value)
{
    s32 cleared;
    s32 i = number - 1;
    cleared = D_80196A93[i / 8] & (~(1 << (i & 7)));
    D_80196A93[i / 8] = cleared | (value << ((number - 1) & 7));
}

s8 func_0007d9cc(void)
{
    u8 **stream = &D_80193A8C;
    u8 *cursor = *stream;
    Loader79730Path *path = &D_80197AF8->path;
    s8 first = *cursor;
    s8 result;
    result = 0;
    if ((u8)first == 0xFF) {
        *stream = 0;
        memset_00023780(path, 4);
        result = -1;
    } else {
        s8 mode;
        s8 endpoint;
        cursor++;
        mode = *cursor++;
        endpoint = (s8)first;
        if (mode < 3) {
            func_0003fb94(&D_800EB240, 0x2DB);
            store_pair(endpoint, mode);
        }
        if (mode == 5 || mode == 6) {
            if (mode == 6) func_0003fb94(&D_800EB240, 0x2E3);
            store_bit(endpoint, mode != 5);
        }
        if (*cursor == 0xFF) cursor++;
        else {
            if ((path->pair = func_0007dc08(endpoint, *cursor)) != 0) {
                path->reverse = path->pair < 0;
                path->active = 0;
                path->step = path->reverse ? 6 : 0;
                path->pair = __builtin_abs(path->pair);
                path->visible = mode != 0 && mode != 4 && cursor[1] != 0;
                result++;
            }
        }
        D_80193A8C = cursor;
    }
    return result;
}
