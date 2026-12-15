#include "common/mus_dma.h"
#include "common/os_message_queue.h"
#include "common/os_pi_handle.h"
#include "common/types.h"
#include "game/boot_dma_platform.h"

typedef struct DmaBuffer {
    struct DmaBuffer *prev;
    struct DmaBuffer *next;
    s32 frames;
    u32 startAddr;
    u8 *ptr;
} DmaBuffer;

static DmaBuffer *D_800B1860;
static DmaBuffer *D_800B1864;
static DmaBuffer *D_800B1868;
static DmaIoMessage *D_800B186C;
static void **D_800B1870;
static u32 D_800B1874;
static s32 D_800B1878;
static MessageQueue D_800B1880;
static OSPiHandle *D_800B1898;

extern s32 D_800C4B48;
extern u32 D_800E7A14;

void *func_00015edc(s32 size);
void func_00015f30(void *dest, u8 value, u32 length);
u32 os_virtual_to_physical(void *addr);

static DmaBuffer *func_0001587c(u32 address, s32 length);

ALDMANew func_000155c0(s32 count, s32 length)
{
    s32 i;
    DmaBuffer *buffer;
    D_800B1898 = func_0001c130();
    D_800B186C = func_00015edc(count * 2 * sizeof(DmaIoMessage));
    D_800B1870 = func_00015edc(count * 2 * sizeof(*D_800B1870));
    D_800B1868 = func_00015edc(count * sizeof(DmaBuffer));
    func_00015f30(D_800B1868, 0, count * sizeof(DmaBuffer));
    for (i = 0; i < count - 1; i++) {
        buffer = (DmaBuffer *)(i * sizeof(DmaBuffer) + (u32)D_800B1868);
        buffer->next = buffer + 1;
        buffer[1].prev = buffer;
        D_800B1868[i].ptr = func_00015edc(length);
        D_800B1868[i].startAddr = -1;
    }
    D_800B1868[i].ptr = func_00015edc(length);
    D_800B1868[i].startAddr = -1;
    D_800B1874 = length;
    D_800B1878 = 0;
    D_800B1860 = 0;
    D_800B1864 = D_800B1868;
    func_00023970(&D_800B1880, D_800B1870, count * 2);
    return func_00015804;
}

void func_00015734(void)
{
    void *msg;
    DmaBuffer *active, *next;
    while (D_800B1878 != 0) {
        osRecvMesg(&D_800B1880, &msg, 0);
        D_800B1878--;
    }
    active = D_800B1860;
    while (active != 0) {
        if (--active->frames == 0) {
            next = active->next;
            if (next != 0) {
                next->prev = active->prev;
            }
            if (active->prev != 0) {
                active->prev->next = active->next;
            } else {
                D_800B1860 = active->next;
            }
            active->prev = 0;
            active->next = D_800B1864;
            D_800B1864 = active;
            active = next;
        } else {
            active = active->next;
        }
    }
}

ALDMAproc func_00015804(void *state)
{
    return func_00015810;
}

s32 func_00015810(s32 address, s32 length, void *state)
{
    /* Callback arguments carry the address bits; calculations are unsigned. */
    u32 addr = address;
    DmaBuffer *active = func_0001587c(addr, length);
    if (active == 0) {
        return os_virtual_to_physical((void *)addr);
    }
    if ((addr & 0xFF000000) == 0xFF000000) {
        addr &= 0xFFFFFF;
        addr += 0x140000;
    }
    return os_virtual_to_physical(active->ptr + addr - active->startAddr);
}

static DmaBuffer *func_0001587c(u32 address, s32 length)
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
