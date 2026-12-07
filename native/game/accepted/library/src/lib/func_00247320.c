#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_slots.h"
#include "game/loader_2447a0_cache.h"
#include "game/loader_2447a0_pose.h"
#include "game/combat_draw_commands.h"

typedef struct { s32 x, y; } Loader244Point;
extern float D_801D7EF4[2];
extern u8 D_801D74D8[];
extern void func_00246E34(u8 *image, float x, float y);
extern void func_00247154(u8 *pose, s16 x, s16 y);

void func_00247320(void)
{
    u32 index;

    for (index = 0; index < 20; index++) {
        Loader244Slot *slot = lookup_slot(index);
        if (!slot) continue;
        switch (slot->type) {
        case 3:
            break;
        case 1:
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801D74D8);
            if (slot->count) {
                s32 i;
                for (i = 0; i < slot->count; i++) {
                    u8 *image = get_image(slot->field14);
                    Loader244Point *positions = slot->positions;
                    func_00246E34(image, D_801D7EF4[0] + positions[i].x, D_801D7EF4[1] + positions[i].y);
                }
            } else {
                func_00246E34(get_image(slot->field14), D_801D7EF4[0] + slot->x,
                                D_801D7EF4[1] + slot->y);
            }
            break;
        case 2:
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801D74D8);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3000A01, 0x00100000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            if (slot->count) {
                s32 i;
                for (i = 0; i < slot->count; i++) {
                    Loader244Point *positions = slot->positions;
                    func_00247154((u8 *)&slot->field14,
                                D_801D7EF4[0] + positions[i].x + ((Loader244Pose *)&slot->field14)->x,
                                D_801D7EF4[1] + positions[i].y + ((Loader244Pose *)&slot->field14)->y);
                }
            } else {
                func_00247154((u8 *)&slot->field14,
                                D_801D7EF4[0] + slot->x + ((Loader244Pose *)&slot->field14)->x,
                                D_801D7EF4[1] + slot->y + ((Loader244Pose *)&slot->field14)->y);
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3000A01, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
}
