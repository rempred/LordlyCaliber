extern int read_vi_current_field(void);
extern unsigned int os_virtual_to_physical(void *address);

int func_0002aa30(void *buffer, unsigned long long size)
{
    if (read_vi_current_field())
        return -1;
    *(volatile unsigned int *)0xA410000C = 1;
    do {
    } while (*(volatile unsigned int *)0xA410000C & 1);
    *(volatile unsigned int *)0xA4100000 = os_virtual_to_physical(buffer);
    *(volatile unsigned int *)0xA4100004 = os_virtual_to_physical(buffer) + size;
    return 0;
}
