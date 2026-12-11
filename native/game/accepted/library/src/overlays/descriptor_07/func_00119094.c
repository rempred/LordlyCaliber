struct RuntimeUnit;
#include "common/types.h"
#include "game/sound_channel_services.h"
extern SoundChannel D_800EB1F0;
void D_801B2D2C(void *unit);
void func_00118D0C(struct RuntimeUnit *);
void map_unit_defeat_and_cleanup(struct RuntimeUnit *);
void func_00118D0C(struct RuntimeUnit *);
void func_00119094(struct RuntimeUnit *a, struct RuntimeUnit *b) {
    D_801B2D2C(a);
    *(u32 *)a &= ~0x10;
    func_00118D0C(a);
    map_unit_defeat_and_cleanup(a);
    D_801B2D2C(b);
    *(u32 *)b &= ~0x10;
    D_800EA604(&D_800EB1F0, 0x289);
    func_00118D0C(b);
    map_unit_defeat_and_cleanup(b);
}
