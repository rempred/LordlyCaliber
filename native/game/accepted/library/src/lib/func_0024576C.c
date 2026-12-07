#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_state.h"

void func_0024576C(void)
{
    Loader244Path *path;
    if (D_801D7EE0.playback.path) {
        path = D_801D7EE0.playback.path;
        D_801D7EE0.x = sample(D_801D7EE0.playback.step, path->distance, path->x, path->cx, path->count);
        D_801D7EE0.y = sample(D_801D7EE0.playback.step, path->distance, path->y, path->cy, path->count);
        if (++D_801D7EE0.playback.step >= path->duration) {
            memset_00023780(&D_801D7EE0.playback, sizeof(D_801D7EE0.playback));
        }
    }
}
