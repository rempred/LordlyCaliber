#include "game/mus_task_message.h"

extern NUScTask D_800C4B50;
extern MessageQueue D_800E8B14, D_800C49E8;
extern u8 D_800A9890, D_800A9891;
extern void (*D_800A9894)(s16 command, s32 value);

void func_00011378(MusTask *parts)
{
    if (D_800A9890 == 1) {
        D_800C4B50.list.data_ptr = parts->data;
        D_800C4B50.list.data_size = parts->size;
        D_800C4B50.list.ucode = parts->ucode;
        D_800C4B50.list.ucode_data = parts->ucode_data;
        osSendMesg(&D_800E8B14, &D_800C4B50, 1);
        osRecvMesg(&D_800C49E8, 0, 1);
    }
    if (D_800A9894 && D_800A9891 != 0) {
        D_800A9894(1, D_800A9891);
        D_800A9891++;
    }
}
