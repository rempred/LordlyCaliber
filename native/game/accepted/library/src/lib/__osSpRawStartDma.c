extern int __osSpDeviceBusy(void);
extern unsigned int os_virtual_to_physical(void *address);

int __osSpRawStartDma(int direction, unsigned int spAddress,
                      void *dramAddress, unsigned int size)
{
    if (__osSpDeviceBusy())
        return -1;
    *(volatile unsigned int *)0xA4040000 = spAddress;
    *(volatile unsigned int *)0xA4040004 = os_virtual_to_physical(dramAddress);
    if (direction == 0)
        *(volatile unsigned int *)0xA404000C = size - 1;
    else
        *(volatile unsigned int *)0xA4040008 = size - 1;
    return 0;
}
