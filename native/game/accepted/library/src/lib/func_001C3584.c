#include "game/ovl18_table_script.h"
#include "game/stage_map_camera.h"

extern void *D_8018F58C;
extern volatile s32 D_801F0DF8;

s32 func_001C3584(TableScript *script)
{
    float *position = script->operand.position;

    func_0010D484(position[0], position[1], position[2], D_8018F58C,
                  *(u16 *)(script->cursor.fetched + 2));
    D_801F0DF8 = 0;
    script->cursor.fetched += 4;
    return 0;
}
