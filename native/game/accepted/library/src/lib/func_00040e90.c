#include "game/character_record.h"
#include "common/bcopy.h"

extern u8 D_80196A28[];
extern u8 D_801936AA, D_801936AB;
extern void *D_80186FC4[];
extern u8 character_find_protagonist_index(void);
extern s32 event_flag_test(s16 index);

void func_00040e90(u8 *destination)
{
    s16 index = 1;
    u8 count;

    g_player_character_records[character_find_protagonist_index()].record.name[16] = 0;
    bcopy(g_player_character_records[character_find_protagonist_index()].record.name, destination + 8, 17);
    bcopy(D_80196A28, destination + 4, 4);
    destination[2] = D_801936AA;
    destination[1] = D_801936AB;
    count = 0;
    for (; index < 5; index++) {
        if (!event_flag_test(index))
            break;
        count++;
    }
    destination[0] = count;
}

static void *func_00040F70(u8 index)
{
    return D_80186FC4[index];
}
