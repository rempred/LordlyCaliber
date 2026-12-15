#include "game/boot_resource_dma.h"
#include "game/boot_dma_platform.h"

extern struct OSPiHandle_s *D_800E79AC;
void os_inval_dcache(void *addr, s32 size);
void os_writeback_dcache(void *addr, s32 size);

void func_0001a4f0(u32 rom_addr, void *buf_ptr, u32 size, s32 direction) {
    DmaIoMessage dmaIoMesgBuf;
    MessageQueue dmaMesgQ;
    void *dmaMesgBuf;
    func_00023970(&dmaMesgQ, &dmaMesgBuf, 1);
    dmaIoMesgBuf.priority = 0;
    dmaIoMesgBuf.return_queue = &dmaMesgQ;
    dmaIoMesgBuf.dram_address = buf_ptr;
    dmaIoMesgBuf.device_address = rom_addr;
    dmaIoMesgBuf.size = size;
    if (direction == 0) {
        os_inval_dcache(buf_ptr, size);
    } else {
        os_writeback_dcache(buf_ptr, size);
    }
    func_0001c040(D_800E79AC, &dmaIoMesgBuf, direction);
    osRecvMesg(&dmaMesgQ, &dmaMesgBuf, 1);
}
