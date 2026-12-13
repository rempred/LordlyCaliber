#include "common/os_message_queue.h"
#include "common/os_thread.h"
#include "common/types.h"
#include "game/nu_sc_client.h"
#include "game/nu_si_message.h"

typedef unsigned long long u64;

static void *D_800BE1A0[8];
static Thread D_800BE1C0;

MessageQueue D_800C4C28;

extern void (*D_800AA090)(u32);
extern void (*D_800AA094)(void);
extern volatile u32 D_800E79A4;
extern u64 D_800C2370[];

void func_0001b3e0(void *unused)
{
    NUScClient gfxClient;
    void *message;
    osCreateMesgQueue(&D_800C4C28, D_800BE1A0, 8);
    func_00019454(&gfxClient, &D_800C4C28, 3);
    while (1) {
        func_00023AE0(&D_800C4C28, &message, 1);
        switch (*(NUScMsg *)message) {
        case 1:
            if (D_800AA090 != 0) {
                D_800AA090(D_800E79A4);
            }
            break;
        case 2:
            if (D_800AA094 != 0) {
                D_800AA094();
            }
            break;
        default:
            break;
        }
    }
}

void func_0001b4b0(void)
{
    osCreateThread(&D_800BE1C0, 4, func_0001b3e0, 0, D_800C2370, 0x32);
    osStartThread(&D_800BE1C0);
}
