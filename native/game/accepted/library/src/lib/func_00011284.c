#include "common/os_message_queue.h"
#include "game/nu_sc_client.h"

extern MessageQueue D_800E79C8, D_800C49E8;
extern void *D_800B17D0[4], *D_800B17E0[1];
extern NUScClient D_800E7970;

void func_00011284(void)
{
    osCreateMesgQueue(&D_800E79C8, D_800B17D0, 4);
    osCreateMesgQueue(&D_800C49E8, D_800B17E0, 1);
    func_00019454(&D_800E7970, &D_800E79C8, 3);
}
