#include "game/battle_scene.h"

extern void *func_001F0A9C(int);
extern int func_00201E08(int, int, int);
extern u32 func_00201E38(int, u32);
extern void *func_00001330(u32);

u8 *func_001F0C24(u32 key)
{
    /* Volatile access prevents KMC from hoisting the 0xC0 field offset into
     * the scan base. Read the found pointer before refreshing its counter.
     */
    volatile BattleSceneContext *scan = g_battle_scene_context;
    BattleSceneContext *slot;
    u32 i, selected, row, x;
    u8 *found;
    u8 *source, *output, *sourceRow, *destination;

    for (i = 0; i < 16; scan = (BattleSceneContext *)((u8 *)scan + 12)) {
        i++;
        if (scan->field_00C0 != 0 && scan->field_00C4 == key) {
            found = scan->field_00C0;
            scan->field_00C8 = 15;
            return found;
        }
    }
    /* Keep the same shift/add address expression at lookup and publication;
     * using a multiply changes KMC's address-operand order at lookup.
     */
    for (selected = 0; selected < 16; selected++) {
        if (((BattleSceneContext *)((u8 *)g_battle_scene_context +
                                    ((selected << 3) + (selected << 2))))->field_00C0 == 0) {
            source = func_001F0A9C(0x00391270);
            output = func_00001330(func_00201E08(0, 90, 15) + 8);
            output[0] = 0x36;
            output[1] = 0x34;
            output[2] = 2;
            *(u16 *)(output + 4) = 90;
            output[3] = 0;
            *(u16 *)(output + 6) = 15;
            for (row = 0; row < 15; row++) {
                /* Unsigned arithmetic retains the low 32-bit products for
                 * every key. The two helpers remain calls on every row.
                 */
                sourceRow = source + (func_00201E38(4, 90) * (row + key * 15) + 8);
                destination = output + (func_00201E38(0, 90) * row + 8);
                for (x = 0; x < 90; x += 4) {
                    *destination++ = ((*sourceRow >> 2) & 0x30) | ((*sourceRow >> 4) & 3);
                    *destination++ = ((*sourceRow << 2) & 0x30) | (*sourceRow & 3);
                    sourceRow++;
                }
            }
            slot = (BattleSceneContext *)((u8 *)g_battle_scene_context +
                                          ((selected << 3) + (selected << 2)));
            slot->field_00C0 = output;
            slot->field_00C4 = key;
            slot->field_00C8 = 15;
            return slot->field_00C0;
        }
    }
    return 0;
}
