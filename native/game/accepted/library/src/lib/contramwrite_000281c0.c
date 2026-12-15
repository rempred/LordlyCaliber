#include "common/bcopy.h"
#include "common/os_message_queue.h"

typedef struct {
    unsigned char dummy, txBytes, rxBytes, command;
    unsigned char addressHigh, addressLow;
    unsigned char data[32];
    unsigned char crc, terminal;
} PakWritePacket;
typedef struct { unsigned int words[15]; unsigned int status; } PifRam;
extern PifRam __osPfsPifRam;
extern unsigned char __osContLastCmd;
extern int __osPfsLastChannel;
extern void func_00024bc4(void), func_00024c30(void);
extern int osi_raw_start_dma(int direction, void *buffer);
extern unsigned char func_0002acd0(unsigned short address);
extern unsigned char func_0002ad3c(unsigned char *data);
extern int func_000272c0(void *queue, int channel);

int func_000281c0(void *queue, int channel, unsigned short address,
                  unsigned char *data, int force)
{
    int retry = 2;
    int error;
    unsigned char *cursor;
    unsigned char crc;
    int i;
    if (force != 1 && address < 7 && address != 0)
        return 0;
    func_00024bc4();
    do {
        cursor = (unsigned char *)&__osPfsPifRam;
        if (__osContLastCmd != 3 || __osPfsLastChannel != channel) {
            __osContLastCmd = 3;
            __osPfsLastChannel = channel;
            for (i = 0; i < channel; i++)
                *cursor++ = 0;
            __osPfsPifRam.status = 1;
            ((PakWritePacket *)cursor)->dummy = 0xFF;
            ((PakWritePacket *)cursor)->txBytes = 35;
            ((PakWritePacket *)cursor)->rxBytes = 1;
            ((PakWritePacket *)cursor)->command = 3;
            ((PakWritePacket *)cursor)->crc = 0xFF;
            ((PakWritePacket *)cursor)->terminal = 0xFE;
        } else {
            cursor += channel;
        }
        ((PakWritePacket *)cursor)->addressHigh = address >> 3;
        ((PakWritePacket *)cursor)->addressLow = (address << 5) | func_0002acd0(address);
        bcopy(data, ((PakWritePacket *)cursor)->data, 32);
        osi_raw_start_dma(1, &__osPfsPifRam);
        crc = func_0002ad3c(data);
        osRecvMesg(queue, 0, 1);
        osi_raw_start_dma(0, &__osPfsPifRam);
        osRecvMesg(queue, 0, 1);
        error = (((PakWritePacket *)cursor)->rxBytes & 0xC0) >> 4;
        if (error == 0) {
            if (crc != ((PakWritePacket *)cursor)->crc) {
                error = func_000272c0(queue, channel);
                if (error != 0)
                    break;
                error = 4;
            }
        } else {
            error = 1;
        }
    } while (error == 4 && retry-- >= 0);
    func_00024c30();
    return error;
}
