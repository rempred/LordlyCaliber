#include "common/bcopy.h"
#include "common/os_message_queue.h"

typedef struct {
    unsigned char dummy, txBytes, rxBytes, command;
    unsigned char addressHigh, addressLow;
    unsigned char data[32];
    unsigned char crc, terminal;
} PakReadPacket;
typedef struct { unsigned int words[15]; unsigned int status; } PifRam;
extern PifRam __osPfsPifRam;
extern unsigned char __osContLastCmd;
extern int __osPfsLastChannel;
extern void func_00024bc4(void), func_00024c30(void);
extern int osi_raw_start_dma(int, void *);
extern unsigned char func_0002acd0(unsigned short);
extern unsigned char func_0002ad3c(unsigned char *);
extern int func_000272c0(void *, int);

int func_00027fd0(void *queue, int channel, unsigned short address,
                  unsigned char *data)
{
    int retry = 2;
    int error;
    unsigned char *cursor;
    int i;
    func_00024bc4();
    do {
        cursor = (unsigned char *)&__osPfsPifRam;
        if (__osContLastCmd != 2 || __osPfsLastChannel != channel) {
            __osContLastCmd = 2;
            __osPfsLastChannel = channel;
            for (i = 0; i < channel; i++)
                *cursor++ = 0;
            __osPfsPifRam.status = 1;
            ((PakReadPacket *)cursor)->dummy = 0xFF;
            ((PakReadPacket *)cursor)->txBytes = 3;
            ((PakReadPacket *)cursor)->rxBytes = 33;
            ((PakReadPacket *)cursor)->command = 2;
            ((PakReadPacket *)cursor)->crc = 0xFF;
            ((PakReadPacket *)cursor)->terminal = 0xFE;
        } else {
            cursor += channel;
        }
        ((PakReadPacket *)cursor)->addressHigh = address >> 3;
        ((PakReadPacket *)cursor)->addressLow = (address << 5) | func_0002acd0(address);
        osi_raw_start_dma(1, &__osPfsPifRam);
        osRecvMesg(queue, 0, 1);
        osi_raw_start_dma(0, &__osPfsPifRam);
        osRecvMesg(queue, 0, 1);
        error = (((PakReadPacket *)cursor)->rxBytes & 0xC0) >> 4;
        if (error == 0) {
            if (func_0002ad3c(((PakReadPacket *)cursor)->data) != ((PakReadPacket *)cursor)->crc) {
                error = func_000272c0(queue, channel);
                if (error != 0)
                    break;
                error = 4;
            } else {
                bcopy(((PakReadPacket *)cursor)->data, data, 32);
            }
        } else {
            error = 1;
        }
    } while (error == 4 && retry-- >= 0);
    func_00024c30();
    return error;
}
