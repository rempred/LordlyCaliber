#include "common/os_message_queue.h"
#include "common/os_pi_handle.h"
#include "game/boot_dma_platform.h"

/* The PI link routine and the cart initializer use distinct handle layouts. */
#define OSPiHandle_s PiLinkHandle_s
#define OSPiHandle PiLinkHandle
#include "common/pi_handle.h"
#undef OSPiHandle
#undef OSPiHandle_s

typedef void *OSMesg;

extern MessageQueue D_800BE030;

static PiLinkHandle D_800BE110;

OSMesg D_800BE048[50];
OSPiHandle *D_800E7A20;

extern PiLinkHandle *D_800E79AC;

void func_0001bcc0(int priority, MessageQueue *queue, void **messages, int count);
void os_inval_dcache(void *address, s32 size);
void bzero(void *p, s32 n);

void func_0001a340(void) {
    func_0001bcc0(150, &D_800BE030, D_800BE048, 50);
    D_800E7A20 = func_0001c130();
}

void func_0001a380(u32 rom_address, u8 *destination, u32 remaining)
{
    DmaIoMessage io;
    MessageQueue queue;
    void *message;
    u32 chunk;

    func_00023970(&queue, &message, 1);
    io.priority = 0;
    io.return_queue = &queue;
    os_inval_dcache(destination, remaining);
    while (remaining != 0) {
        chunk = remaining;
        if (chunk > 0x200) {
            chunk = 0x200;
        }
        io.device_address = rom_address;
        io.dram_address = destination;
        io.size = chunk;
        func_0001c040(D_800E7A20, &io, 0);
        /* Keeping the chunk live through the start call reproduces the original
         * allocation. The compiler schedules these updates before that call. */
        rom_address += chunk;
        destination += chunk;
        remaining -= chunk;
        func_00023AE0(&queue, &message, 1);
    }
}

void func_0001a440(void) {
    if (D_800BE110.baseAddress == 0xA8000000) {
        return;
    }
    D_800BE110.type = 3;
    D_800BE110.baseAddress = 0xA8000000;
    D_800BE110.latency = 5;
    D_800BE110.pulse = 0xC;
    D_800BE110.pageSize = 0xD;
    D_800BE110.relDuration = 2;
    D_800BE110.domain = 1;
    D_800BE110.speed = 0;
    bzero(&D_800BE110.transferInfo, sizeof(D_800BE110.transferInfo));
    func_0001c0e0(&D_800BE110);
    D_800E79AC = &D_800BE110;
}
