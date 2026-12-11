#include "common/mus_dma.h"
#include "common/os_pi_handle.h"
#include "game/boot_dma_platform.h"

typedef struct DmaBuffer {
    struct DmaBuffer *prev, *next;
    s32 frames;
    u32 startAddr;
    u8 *ptr;
} DmaBuffer;

extern DmaBuffer *D_800B1860, *D_800B1864;
extern DmaIoMessage *D_800B186C;
extern u32 D_800B1874;
extern s32 D_800B1878;
extern MessageQueue D_800B1880;
extern OSPiHandle *D_800B1898;
extern s32 D_800C4B48;
extern u32 D_800E7A14;

DmaBuffer *func_0001587c(u32 address, s32 length)
{
    DmaBuffer *buffer, *current, *prev;
    u32 limit;
    DmaIoMessage *io;
    OSPiHandle *handle;
    if ((address & 0xFF000000) == 0xFF000000) {
        handle = (OSPiHandle *)D_800C4B48;
        address &= 0xFFFFFF;
        address += 0x140000;
    } else {
        if (D_800E7A14 & 1) {
            return 0;
        }
        handle = D_800B1898;
    }
    prev = 0;
    limit = address + length;
    for (current = D_800B1860; current != 0; current = current->next) {
        if (address < current->startAddr) {
            break;
        }
        if (limit <= current->startAddr + D_800B1874) {
            current->frames = 2;
            return current;
        }
        prev = current;
    }
    buffer = D_800B1864;
    if (buffer == 0) {
        return D_800B1860;
    }
    D_800B1864 = buffer->next;
    if (prev) {
        buffer->next = prev->next;
        if (buffer->next) {
            buffer->next->prev = buffer;
        }
        buffer->prev = prev;
        prev->next = buffer;
    } else {
        buffer->prev = 0;
        buffer->next = D_800B1860;
        if (D_800B1860) {
            D_800B1860->prev = buffer;
        }
        D_800B1860 = buffer;
    }
    buffer->startAddr = address & ~1U;
    buffer->frames = 2;
    io = &D_800B186C[D_800B1878++];
    io->priority = 0;
    io->return_queue = &D_800B1880;
    io->dram_address = buffer->ptr;
    io->device_address = buffer->startAddr;
    io->size = D_800B1874;
    func_0001c040(handle, io, 0);
    return buffer;
}
