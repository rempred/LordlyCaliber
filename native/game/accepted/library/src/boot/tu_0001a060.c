#include "common/controller_status.h"
#include "common/event_message.h"
#include "common/os_message_queue.h"
#include "common/os_thread.h"
#include "common/types.h"
#include "game/nu_sc_client.h"
#include "game/nu_si_message.h"

typedef void *OSMesg;

extern MessageQueue D_800E9B88;
static OSMesg D_800BBE60[8];
static Thread D_800BBE80;
extern MessageQueue D_800BE030;
MessageQueue D_800E7988;
extern NUCallBackList *D_800A9EA0;

s32 func_00020870(MessageQueue *mq, u8 *bitpattern, ControllerStatus *status);
void func_00024f40(Thread *thread);

void func_0001a19c(void *unused);

u8 func_0001a060(void)
{
    u8 pattern;
    ControllerStatus status[4];
    osCreateMesgQueue(&D_800E9B88, D_800BBE60, 8);
    osSetEventMesg(5, &D_800E9B88, 0);
    func_00020870(&D_800E9B88, &pattern, status);
    osCreateThread(&D_800BBE80, 5, func_0001a19c, 0, &D_800BE030, 0x73);
    osStartThread(&D_800BBE80);
    return pattern;
}

s32 func_0001a0f8(NUScMsg mesg, void *dataPtr)
{
    MessageQueue rtnMesgQ;
    NUSiCommonMesg siCommonMesg;
    OSMesg rtnMesgBuf;
    siCommonMesg.mesg = mesg;
    siCommonMesg.dataPtr = dataPtr;
    siCommonMesg.rtnMesgQ = &rtnMesgQ;
    osCreateMesgQueue(&rtnMesgQ, &rtnMesgBuf, 1);
    func_00023C10(&D_800E7988, (OSMesg)&siCommonMesg, 1);
    func_00023AE0(&rtnMesgQ, 0, 1);
    return siCommonMesg.error;
}

void func_0001a15c(void)
{
    func_0001a0f8(0x7F00, 0);
}

void func_0001a17c(void)
{
    osStartThread(&D_800BBE80);
}

void func_0001a19c(void *unused)
{
    NUScClient siClient;
    OSMesg mesgBuf[8];
    OSMesg siMesg;
    NUCallBackList **siCallBackListPtr;
    s32 handled;
    u16 majorNo;
    u16 minorNo;
    osCreateMesgQueue(&D_800E7988, mesgBuf, 8);
    func_00019454(&siClient, &D_800E7988, 1);
    while (1) {
        func_00023AE0(&D_800E7988, &siMesg, 1);
        siCallBackListPtr = &D_800A9EA0;
        switch (((NUSiCommonMesg *)siMesg)->mesg) {
        case 1:
            if (*siCallBackListPtr == 0) {
                continue;
            }
            while (*siCallBackListPtr) {
                if ((*siCallBackListPtr)->func[0]) {
                    handled = (*(*siCallBackListPtr)->func[0])(siMesg);
                }
                if (handled) {
                    break;
                }
                siCallBackListPtr = &(*siCallBackListPtr)->next;
            }
            break;
        case 0x7F00:
            func_00023C10(((NUSiCommonMesg *)siMesg)->rtnMesgQ, 0, 1);
            func_000194e4(&siClient, 0);
            func_00024f40(0);
            func_000194e4(&siClient, 1);
            break;
        default:
            majorNo = ((NUSiCommonMesg *)siMesg)->mesg & 0xFF00;
            minorNo = ((NUSiCommonMesg *)siMesg)->mesg & 0x00FF;
            while (*siCallBackListPtr) {
                if ((*siCallBackListPtr)->majorNo == majorNo) {
                    if ((*siCallBackListPtr)->funcNum > minorNo) {
                        ((NUSiCommonMesg *)siMesg)->error = (*(*siCallBackListPtr)->func[minorNo])(siMesg);
                    }
                    if (((NUSiCommonMesg *)siMesg)->rtnMesgQ != 0) {
                        func_00023C10(((NUSiCommonMesg *)siMesg)->rtnMesgQ, 0, 1);
                    }
                    break;
                }
                siCallBackListPtr = &(*siCallBackListPtr)->next;
            }
            break;
        }
    }
}
