extern void os_writeback_dcache(void *address, int size);
extern void os_inval_dcache(void *address, int size);
extern unsigned int os_virtual_to_physical(void *address);

int osi_raw_start_dma(int direction, void *address)
{
    if (*(volatile unsigned int *)0xA4800018 & 3)
        return -1;
    if (direction == 1)
        os_writeback_dcache(address, 0x40);
    *(volatile unsigned int *)0xA4800000 = os_virtual_to_physical(address);
    if (direction == 0)
        *(volatile unsigned int *)0xA4800004 = 0x1FC007C0;
    else
        *(volatile unsigned int *)0xA4800010 = 0x1FC007C0;
    if (direction == 0)
        os_inval_dcache(address, 0x40);
    return 0;
}
